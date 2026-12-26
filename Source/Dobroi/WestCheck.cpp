#include "DobroiPost.h"
#if !UE_BUILD_SHIPPING
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

// Local automated playthrough. The host walks via CharacterMovement. In the
// group tests the peers join and vote via RPC and are staged on marked pads.
void ADobroiPost::CheckWest(float Delta)
{
    const float T=Now();
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* P=PC ? Cast<ADobroiPlayer>(PC->GetPawn()) : nullptr;
    auto* View=GetWorld()->GetGameViewport();
    auto Test=[this](bool OK,const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK %s G2 %s"),OK ? TEXT("OK") : TEXT("FAIL"),Name);
        WestError|=!OK;
    };
    auto End=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK FINISH chapter n=%d hero=%d step=%d time=%.2f result=%s"),
            WestParty,P ? P->Seat : -1,WestStep,T-WestStart,WestError ? TEXT("FAIL") : TEXT("OK"));
        WestParty=0;
        FPlatformMisc::RequestExit(false);
    };
    if ((WestStep<3 && T>42) || T>180) { Test(false,TEXT("timeout")); End(); return; }
    if (!PC || !P || !P->IsLocallyControlled() || !View || !View->Viewport) return;
    int Index=0;
    FParse::Value(FCommandLine::Get(),TEXT("QAIndex="),Index);
    int Want=(WestHero+Index)%4;
    int Mask=0;
    FParse::Value(FCommandLine::Get(),TEXT("G2Mask="),Mask);
    if (Mask>0 && Mask<16)
    {
        int K=0;
        for (int I=0;I<4;++I) if (Mask&(1<<I))
            if (K++==Index) Want=I;
    }
    const bool Reconnect=FParse::Param(FCommandLine::Get(),TEXT("G2Return"));
    const bool Returning=FParse::Param(FCommandLine::Get(),TEXT("QAAgain"));
    if (Returning && WestStep==0)
    {
        if (!West.Roster || P->Seat<0 || Waiting) return;
        WestStart=T;
        Test(P->Seat==Want && West.Sealed && (West.Entered&(1<<Want))!=0 && P->Charge==West.Capacity(),
            TEXT("original guest returned to same hero with active pass and light"));
        WestStep=7;
    }
    // Clients leave after acknowledging the final restore. The host must
    // finish the run at that point, even though the game awaits their return.
    if (Waiting && HasAuthority() && West.Roster && WestStep<49 && !Mask) return;
    auto InjectKey=[&](FKey K,bool Down)
    {
        PC->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),K,
            Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
    };
    if (WestUp.IsValid()) { InjectKey(WestUp,false); WestUp=FKey(); }
    if (T<WestDue) return;
    auto Next=[&](float Wait=.2f)
    {
        UE_LOG(LogTemp,Display,TEXT("G2 step %d t=%.2f %s"),WestStep,T,*P->GetActorLocation().ToCompactString());
        ++WestStep;
        WestDue=T+Wait;
    };
    auto Press=[&](FKey K,float Wait=.28f)
    { InjectKey(K,true); WestUp=K; Next(Wait); };
    auto Snap=[&](const TCHAR* Name)
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString(Name)),false,false);
    };
    auto Move=[&](double X,double Y,float Yaw=0,float Pitch=0)
    {
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(),FRotator(Pitch,Yaw,0),Delta,8.f));
        const FVector2D V=FVector2D(X,Y)-FVector2D(P->GetActorLocation());
        if (V.Size()<15) { P->GetCharacterMovement()->StopMovementImmediately(); Next(.17f); }
        else P->AddMovementInput(FVector(V.X,V.Y,0).GetSafeNormal(),FMath::Min(1.,V.Size()/62.));
    };
    TArray<ADobroiPlayer*> Peers;
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It) if (*It!=P) Peers.Add(*It);
    if (WestStep==0)
    {
        if (1+Peers.Num()!=WestParty || !PC->PlayerInput || !P->FindComponentByClass<UInputComponent>()) return;
        if (WestStart==0) { WestStart=T; WestDue=T+1.2f; return; }
        const FKey Select[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
        Press(Select[Want],.6f);
        return;
    }
    if (WestStep==1)
    {
        if (P->Seat!=Want)
        {
            UE_LOG(LogTemp,Display,TEXT("G2 lobby index=%d want=%d actual=%d"),Index,Want,P->Seat);
            WestDue=T+.6f;
            return;
        }
        for (auto* Other:Peers) if (Other->Seat<0) return;
        Test(Registry.Num()==137 && Chance[0]==30 && Chance[1]==35 && Chance[2]==30 && Chance[3]==25,TEXT("137 approved IDs, probabilities parsed"));
        Test(!West.Roster && !State.bSix && P->Seat==Want,TEXT("lobby hero selection"));
        Snap(TEXT("Lobby.png"));
        Press(EKeys::Enter,.45f);
        return;
    }
    if (WestStep==2)
    {
        if (HasAuthority() && WestParty>1)
        {
            if (!Group(true)) return;
            if (Mask && Peers.Num())
            {
                const EPostAction Keys[]={EPostAction::BarrelOne,EPostAction::BarrelTwo,EPostAction::Three,EPostAction::Four};
                WestAction(P,Keys[Peers[0]->Seat],Lease);
                Test(P->Seat==Want && Group(true)==Mask,TEXT("duplicate hero refused"));
            }
            Press(EKeys::SpaceBar);
        }
        else Next();
        return;
    }
    if (WestStep==3)
    {
        if (!West.Roster) return;
        if (Mask) Test(West.Roster==Mask && P->Seat==Want,TEXT("requested roster fixed on peer"));
        Test(Locked(P) && (West.Roster&(1<<Want))!=0,TEXT("KS-01 input lock and roster"));
        const bool LongTake=WestParty==1 && FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
        if (LongTake && IntroEnd-T>22) { WestStep=4; WestDue=IntroEnd-22; return; }
        Next();
        return;
    }
    if (WestStep==4)
    {
        Snap(TEXT("Invitation.png"));
        Press(EKeys::SpaceBar,.4f);
        return;
    }
    if (Mask)
    {
        if (Mask!=15)
        {
            if (T-WestStart>(HasAuthority() ? 4.5f : 3.5f)) End();
            return;
        }
        // Isolated fixture for boundary draws and recipient routing, never
        // entered during regular play or the timed chapter route.
        if (T<IntroEnd || !West.Rang || T-RingAt<5.2) return;
        if (HasAuthority())
        {
            if (WestStep==5)
            {
                Test(!TryDetail(0,P,1) && !Events.Tried,TEXT("no draw during first 90 seconds"));
                Events.Quiet=0;
                const auto Initial=Events;
                for (int I=0;I<4;I++)
                {
                    Test(!TryDetail(I,P,Chance[I]+1) && !TryDetail(I,P,1),TEXT("failed draw cannot be repeated"));
                    Events=Initial;
                    Test(TryDetail(I,P,Chance[I]) && P->Detail==I+1 && !TryDetail((I+1)%4,P,1),
                        TEXT("probability boundary, visible to initiator, chapter cap"));
                    EndDetail();
                    Events=Initial;
                }
                TryDetail(1,P,1);
                for (auto* Other:Peers) Other->NotifyPlayer(TEXT("QA_PRIVATE"));
                Next(1.f);
            }
            else if (WestStep==6)
            {
                EndDetail();
                Events=FChapterEvents();
                Events.Quiet=0;
                TryDetail(2,P,1);
                for (auto* Other:Peers) Other->NotifyPlayer(TEXT("QA_SHARED"));
                Next(1.3f);
            }
            else End();
        }
        else if (WestStep==5 && P->Message==TEXT("QA_PRIVATE"))
        {
            Test(!P->Detail,TEXT("other hero's personal event not delivered"));
            Next(.1f);
        }
        else if (WestStep==6 && P->Message==TEXT("QA_SHARED"))
        {
            Test(P->Detail==3,TEXT("shared page effect delivered"));
            End();
        }
        return;
    }
    if (!HasAuthority())
    {
        if (WestStep==5 && West.Rang && T-RingAt>5.05 && P->GetActorLocation().X>-223)
            Press(EKeys::E);
        if (WestStep==6 && West.Sealed)
        {
            Test(West.Pass==West.Roster && West.Entered==West.Roster,TEXT("client gate registered"));
            if (Reconnect && Index==1)
            {
                UE_LOG(LogTemp,Display,TEXT("G2 QA returning guest leaves"));
                End();
                return;
            }
            Next();
        }
        if (WestStep==7 && State.bComplete && Notice==TEXT("QA_WEST_DONE"))
        {
            Test(State.bOpen && P->Seat==Want && !(P->Notes&1),TEXT("client restored original hero and private notes"));
            End();
        }
        return;
    }
    if (T<IntroEnd) return;
    auto Stage=[&](int Zone)
    {
        for (auto* Other:Peers) PlaceWest(Other,Zone);
    };
    using E=EPostAction;
    switch (WestStep)
    {
    case 5:
        if (WestParty>1)
        {
            // Present the same window to each remote player, in turn, without moving the host.
            for (auto* Other:Peers)
                if (Other->Seat>=0 && !(West.Pass&(1<<Other->Seat)))
                {
                    Other->SetActorLocation(FVector(-144,2790,91),false,nullptr,ETeleportType::TeleportPhysics);
                    return;
                }
                else if (Other->GetActorLocation().X<0) Other->SetActorLocation(FVector(225,3060+Other->Seat*87,91));
        }
        if (T-RingAt<5.3f || !West.Rang) return;
        Snap(TEXT("Window.png"));
        if (Want==0) Next();
        else { WestStep=8; WestDue=T+.4f; }
        break;
    case 6: Move(-151,3530,0); break;
    case 7: Press(EKeys::E); break;
    case 8: Move(-158,2940,0); break;
    case 9:
        Test((Want==0)==West.Knocked,TEXT("wall reply optional"));
        Press(EKeys::E); break;
    case 10:
        Test(West.Pass==West.Roster,TEXT("each guest presented a pass"));
        for (auto* Other:Peers) Other->SetActorLocation(FVector(1100,2490+Other->Seat*110,91));
        Move(-130,3192); break;
    case 11: Move(722,3192); break;
    case 12:
        Test(!Events.Tried && !Events.Played,TEXT("quiet interval prevents early events"));
        Test(West.Sealed && West.Entered==West.Roster,TEXT("physical gate and first foyer entry"));
        Press(EKeys::F,.35f); break;
    case 13:
        Test(P->LightOn,TEXT("chest light input"));
        Press(EKeys::F); break;
    case 14:
        for (auto* Other:Peers)
            if (Other->GetActorLocation().X>800) Other->SetActorLocation(FVector(730,2590+Other->Seat*110,91));
        Move(1420,3155,0); break;
    case 15: Snap(TEXT("Foyer.png")); Next(); break;
    case 16: Move(2230,3155,-25); break;
    case 17:
        if (WestParty>1) Stage(1);
        Move(2574,2966,-90,-19); break;
    case 18: Snap(TEXT("Editorial.png")); Press(EKeys::E); break;
    case 19:
        Test(West.Cell==P->Seat,TEXT("single battery pickup"));
        if (Want==3) WestStep=25;
        else Next();
        break;
    case 20: Move(2520,3699,90); break;
    case 21: Press(EKeys::E); break;
    case 22: Press(EKeys::E); break;
    case 23:
        Test(West.Paper==2 && (P->Notes&1),TEXT("newspaper flipped and read"));
        Press(EKeys::J,.45f); break;
    case 24: Snap(TEXT("Journal.png")); Press(EKeys::J); break;
    case 25: Move(2670,3140,0); break;
    case 26: Move(3220,3140,0); break;
    case 27:
        if (West.Glass) { Next(.5f); break; }
        if (T-FoyerAt<24.1) return;
        Move(3954,3162,-19); break;
    case 28:
        Test(West.Glass && Focus==P->Seat && T<ReadyAt,TEXT("KS-03 camera assigned to one hero"));
        Snap(TEXT("Glass.png"));
        Next(.45f); break;
    case 29:
        if (T-GlassAt<8.2) return;
        Move(3940,3530,135); break;
    case 30: Move(3550,3530,-90); break;
    case 31: Press(EKeys::Six); break;
    case 32:
        Test(!State.bSix && !Operator,TEXT("early console locked"));
        Next(FMath::Max(.1f,ReadyAt-T+.2f)); break;
    case 33:
        Test(Events.Fired.Contains(TEXT("КС-01")) && Events.Fired.Contains(TEXT("КС-02")) && Events.Fired.Contains(TEXT("КС-03")) &&
            !Events.Fired.Contains(TEXT("КС-04")) && !Events.Fired.Contains(TEXT("ПР-01")),TEXT("only actual story triggers recorded"));
        Test(West.Glass && (Want!=3 || West.Paper==0),TEXT("clue never required"));
        Press(EKeys::F5,.6f); break;
    case 34:
        if (IsWriting()) return;
        Test(bLastWriteOK,TEXT("chapter save verified"));
        Press(EKeys::F9); break;
    case 35:
        if (FMath::Abs(P->GetActorLocation().X-3550)<=16) Test(P->GetActorLocation().Y>3400 && West.Glass && West.Cell==Want &&
            (Want==3 ? !P->Notes : (P->Notes&1)!=0),TEXT("restored scene, hero and item"));
        if (FMath::Abs(P->GetActorLocation().X-3550)>16)
        {
            P->AddMovementInput(FVector(-1,0,0),.8f);
            WestDue=T;
            return;
        }
        Press(EKeys::Six); break;
    case 36:
        Test(Operator==P && State.bSix,TEXT("camera six activated"));
        for (int I=0;I<11;++I) P->Send(E::Right);
        for (int I=0;I<9;++I) P->Send(E::ZoomOut);
        Next(); break;
    case 37: Press(EKeys::SpaceBar); break;
    case 38:
        Test(State.bLatched && State.Mask()==7,TEXT("three marks and latch"));
        Press(EKeys::G); break;
    case 39:
        Test(State.bLayer && !State.bArchive,TEXT("overlay before KS-04"));
        Snap(TEXT("Post.png"));
        Press(EKeys::F); break;
    case 40: Move(4010,3530,-15); break;
    case 41: Move(4010,2710,-90); break;
    case 42: Move(3550,2710,-150); break;
    case 43: Move(3550,2535,-90); break;
    case 44:
        Test(State.bArchive,TEXT("KS-04 separate approach"));
        Press(EKeys::E,.9f); break;
    case 45:
        if (!State.bOpen) { Test(false,TEXT("physical door opens")); End(); return; }
        Move(3550,2210,-90); break;
    case 46:
        Test(State.bOpen,TEXT("physical door opens"));
        if (WestParty>1) Test(!State.bComplete,TEXT("chapter waits for last guest"));
        Stage(4); Next(.65f); break;
    case 47:
        if (IsWriting()) return;
        Test(State.bComplete && bLastWriteOK,TEXT("transition checkpoint"));
        Snap(TEXT("Transition.png"));
        Press(EKeys::F9,.45f); break;
    case 48:
        Test(Events.Fired.Contains(TEXT("КС-04")) && Events.Fired.Contains(TEXT("ПР-01")) &&
            Events.Fired.Contains(TEXT("ОК-04")),TEXT("event history restored after crossing"));
        Test(P->GetActorLocation().Y<2320 && State.bComplete && State.bOpen,TEXT("chapter reload beyond threshold"));
        Announce(TEXT("QA_WEST_DONE"));
        Next(1.3f); break;
    default: End();
    }
}
#endif
