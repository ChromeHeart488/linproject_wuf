#include "BDR90.h"
#if !UE_BUILD_SHIPPING
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ABDR90::CheckRange()
{
    const float Now=GetWorld()->GetTimeSeconds();
    auto Test=[this](bool Ok,const TCHAR* What)
    {
        Failed|=!Ok;
        UE_LOG(LogTemp,Display,TEXT("G1CHECK %s %s"),Ok ? TEXT("OK") : TEXT("FAIL"),What);
    };
    auto Finish=[this]()
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK FINISH range party=%d authority=%d step=%d fired=%d blocked=%d hits=%d drop=%.3f result=%s"),
            Party,HasAuthority(),Step,Launched,Stopped,Hits,WorstDrop,Failed ? TEXT("FAIL") : TEXT("OK"));
        Party=0;
        FPlatformMisc::RequestExit(false);
    };
    if (Now>58) { Test(false,TEXT("range timeout")); Finish(); return; }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Player=PC ? Cast<ADobroiPlayer>(PC->GetPawn()) : nullptr;
    auto* View=GetWorld()->GetGameViewport();
    if (!Player || !Player->IsLocallyControlled() || Player->Seat<0 || !View || !View->Viewport) return;
    auto Key=[&](FKey K,bool Down)
    {
        PC->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),K,
            Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
    };
    if (Up.IsValid()) { Key(Up,false); Up=FKey(); }
    if (Now<Due) return;
    auto Next=[&](float Time){ ++Step; Due=Now+Time; };
    auto Tap=[&](FKey K,float Time=.55f){ Key(K,true); Up=K; Next(Time); };
    auto Snap=[&](const TCHAR* Name)
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString(Name)),false,false);
    };
    if (!HasAuthority())
    {
        if (Player->Seat!=1)
        {
            // Cartridge consumption precedes flight. Observe ownership first,
            // then wait for both impact RPCs and the replicated score.
            if (Step==0 && Gun.Spent==3 && Holder && Holder->Seat==1)
            {
                Test(Gun.Left==-1 && Gun.Right==-1,TEXT("observer sees second shooter and spent cartridges"));
                Next(.08f);
            }
            if (Step==1 && Hits>=2 && Marks.Num()==10)
            {
                Test(Hits==10,TEXT("observer sees slug and all nine pellet hits"));
                Finish();
            }
            return;
        }
        switch (Step)
        {
        case 0:
            if (!Holder || Holder->Seat!=0) return;
            PC->SetControlRotation((FVector(3550,2850,156)-Player->GetActorLocation()-FVector(0,0,68)).Rotation());
            Tap(EKeys::LeftMouseButton); break;
        case 1:
            if (Holder || Lease<2) return;
            Test(Gun.Spent==1 && Gun.Right==1 && CanPick(Player),TEXT("shared drop and remaining cartridge"));
            Tap(EKeys::E); break;
        case 2:
            if (Holder!=Player) return;
            Tap(EKeys::LeftMouseButton); break;
        default:
            if (Gun.Spent!=3 || Marks.Num()<10 || Hits<2) return;
            Test(Hits==10 && Marks.Num()==10,TEXT("second shooter sees replicated impacts"));
            Finish(); break; // disconnect while carrying
        }
        return;
    }
    switch (Step)
    {
    case 0:
    {
        int32 Count=0;
        for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It) if (It->GetController()) ++Count;
        if (Count!=Party || Holder!=Player) return;
        PC->SetControlRotation(FRotator(0,-90,0));
        Next(1.75f); break;
    }
    case 1:
        Test(Gun.Left==0 && Gun.Right==1 && Gun.Count(0)==2 && Gun.Count(1)==2 && Launched==0,TEXT("one holder, mixed chambers, six rounds"));
        Snap(TEXT("Range.png")); Next(.28f); break;
    case 2: Key(EKeys::RightMouseButton,true); Next(.55f); break;
    case 3:
        Test(Aim>.95,TEXT("aim input"));
        Snap(TEXT("Sight.png")); Next(.25f); break;
    case 4: Tap(EKeys::LeftMouseButton,.16f); break;
    case 5:
        Test(Launched==1 && Stopped==1 && Hits==1 && WorstDrop>.5 && FMath::Abs(Plates[0].Angle)>1,TEXT("slug flight, gravity, swept hit and swing"));
        Key(EKeys::RightMouseButton,false); Next(.65f); break;
    case 6:
        if (Party>1) { Tap(EKeys::G); break; }
        Tap(EKeys::LeftMouseButton,.18f); break;
    case 7:
        if (Party>1)
        {
            if (Gun.Spent!=3 || Holder || Lease<4) return;
            Test(Stopped==10 && Launched==10 && Gun.Count(0)==2 && Gun.Count(1)==2 && Hits>=2,TEXT("client fired and disconnected without duplication"));
            if (!CanPick(Player)) { Test(false,TEXT("retrieve weapon")); Finish(); return; }
            Tap(EKeys::E);
            break;
        }
        Test(Stopped==10 && Launched==10 && Hits>=2 && Marks.Num()==10,TEXT("nine separate impacts"));
        Snap(TEXT("Hits.png")); Next(.6f); break;
    case 8:
        Test(Holder==Player && Gun.Spent==3,TEXT("empty chambers retained"));
        Tap(EKeys::LeftMouseButton); break;
    case 9:
        Test(Launched==10,TEXT("no automatic reload"));
        Tap(EKeys::R); break;
    case 10: Tap(EKeys::One,.25f); break;
    case 11: Tap(EKeys::LeftMouseButton,.35f); break;
    case 12:
        Test(Gun.Open && Gun.Left==2 && Gun.Count(0)==1 && Launched==10,TEXT("manual load with breech open"));
        Tap(EKeys::RightMouseButton,.35f); break;
    case 13:
        Test(Gun.Left==-1 && Gun.Count(0)==2,TEXT("extraction restores same shell"));
        Tap(EKeys::LeftMouseButton,.38f); break;
    case 14: Tap(EKeys::Two,.2f); break;
    case 15: Tap(EKeys::MouseScrollUp,.25f); break;
    case 16: Tap(EKeys::LeftMouseButton,.4f); break;
    case 17:
        Test(Gun.Open && Gun.Left==2 && Gun.Right==3 && Gun.Count(1)==1,TEXT("manual selection and mixed reload"));
        Snap(TEXT("Chambers.png")); Next(.5f); break;
    case 18: Tap(EKeys::R); break;
    case 19: Tap(EKeys::G); break;
    case 20:
        Test(!Holder && CanPick(Player),TEXT("drop within reach"));
        Tap(EKeys::E); break;
    case 21:
        Test(Holder==Player && Gun.Left==2 && Gun.Right==3,TEXT("pickup preserves chambers"));
        Next(.2f); break;
    case 22:
        // Turn away from the plates and check a wall hit does not count as a plate.
        PC->SetControlRotation(FRotator(0,90,0));
        Tap(EKeys::LeftMouseButton,.65f); break;
    case 23:
        Test(Launched==19 && Stopped==19 && Gun.Spent==11,TEXT("second buckshot stops at wall"));
        PC->SetControlRotation(FRotator(0,-90,0));
        Tap(EKeys::LeftMouseButton,.65f); break;
    case 24:
        Test(Launched==20 && Gun.Spent==15,TEXT("both second loads consumed"));
        Tap(EKeys::R); break;
    case 25: Tap(EKeys::Two,.22f); break;
    case 26: Tap(EKeys::LeftMouseButton,.33f); break;
    case 27: Tap(EKeys::One,.22f); break;
    case 28: Tap(EKeys::MouseScrollDown,.24f); break;
    case 29: Tap(EKeys::LeftMouseButton,.38f); break;
    case 30:
        Test(Gun.Left==4 && Gun.Right==5 && !Gun.Count(0) && !Gun.Count(1),TEXT("last two cartridges in chambers, none in reserve"));
        Tap(EKeys::R); break;
    case 31: Tap(EKeys::LeftMouseButton,.65f); break;
    case 32: Tap(EKeys::LeftMouseButton,.65f); break;
    case 33: Tap(EKeys::LeftMouseButton,.55f); break;
    case 34:
        Test(Gun.Spent==63 && Gun.Left==-1 && Gun.Right==-1 && Launched==30 && Stopped==30 && Marks.Num()==30,
             TEXT("all six used, no seventh shot, thirty projectile collisions"));
        Tap(EKeys::BackSpace); break;
    default:
        Test(!Gun.Open && Gun.Spent==0 && Gun.Count(0)==2 && Gun.Count(1)==2 && Marks.IsEmpty(),TEXT("new training series"));
        Finish();
    }
}
#endif
