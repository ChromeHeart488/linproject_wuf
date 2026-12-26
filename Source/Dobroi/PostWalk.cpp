#include "DobroiPost.h"
#if !UE_BUILD_SHIPPING
#include "DobroiPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "ImageUtils.h"
#include "AudioMixerBlueprintLibrary.h"
#include "InputKeyEventArgs.h"

// Opt-in local Development run. Only the game's viewport and master bus are recorded.
void ADobroiPost::RecordFrame(int32 Width,int32 Height,const TArray<FColor>& Pixels)
{
    const FString Path=FPaths::ProjectSavedDir()/TEXT("G1Frames")/FString::Printf(TEXT("%06d.jpg"),FrameNumber++);
    if (!FImageUtils::SaveImageByExtension(*Path,FImageView(Pixels.GetData(),Width,Height),88))
        bWalkFailed=true;
}
void ADobroiPost::Walk(float Delta)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* P=PC ? Cast<ADobroiPlayer>(PC->GetPawn()) : nullptr;
    auto* View=GetWorld()->GetGameViewport();
    if (!P || !View || !View->Viewport || !PC->PlayerInput) return;
    const float T=Now(), Age=T-ArchiveAt;
    auto Check=[this](bool bOK,const TCHAR* Line)
    {
        UE_LOG(LogTemp,Display,TEXT("G1WALK %s %s"),bOK ? TEXT("OK") : TEXT("FAIL"),Line);
        bWalkFailed|=!bOK;
    };
    if (!bRecording && WalkStep==0)
    {
        WalkStart=T;
        NextCapture=T;
        NextAction=ReadyAt+.65f;
        bRecording=true;
        IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir()/TEXT("G1Frames")),true);
        UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&ADobroiPost::RecordFrame);
        UAudioMixerBlueprintLibrary::StartRecordingOutput(this,90.f);
        bool Clean=true;
        for (const auto& Bind : PC->PlayerInput->DebugExecBindings)
            if (Bind.Key==EKeys::F5 || Bind.Key==EKeys::F9) Clean=false;
        Check(Clean,TEXT("F5 and F9 have no engine debug bindings"));
    }
    if (bRecording && T>=NextCapture)
    {
        NextCapture=WalkStart+(FrameNumber+1)/15.f;
        FScreenshotRequest::RequestScreenshot(false);
    }
    auto Input=[&](const FKey& K,bool Down)
    {
        PC->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),K,
            Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
    };
    if (PendingRelease.IsValid()) { Input(PendingRelease,false); PendingRelease=FKey(); }
    if (T-WalkStart>94) { Check(false,TEXT("timeout")); FPlatformMisc::RequestExit(false); return; }
    auto Look=[&](float Yaw,float Pitch)
    {
        PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(),FRotator(Pitch,Yaw,0),Delta,5.f));
    };
    if (WalkStep==28 || WalkStep==29)
        Look(-90,Age>4 && Age<34 ? -41.f : -12.f);
    if (T<NextAction) return;
    auto Step=[&](float Wait)
    {
        UE_LOG(LogTemp,Display,TEXT("G1WALK %.2f step=%d pos=%s"),T-WalkStart,WalkStep,*P->GetActorLocation().ToCompactString());
        ++WalkStep; NextAction=T+Wait;
    };
    auto Press=[&](FKey K,float Wait)
    {
        Input(K,true); PendingRelease=K; Step(Wait);
    };
    auto Move=[&](FVector2D Dest,float Yaw,float Pitch)
    {
        Look(Yaw,Pitch);
        const FVector2D Offset=Dest-FVector2D(P->GetActorLocation());
        if (Offset.Size()<11)
        {
            P->GetCharacterMovement()->StopMovementImmediately();
            Step(.18f);
        }
        else P->AddMovementInput(FVector(Offset.X,Offset.Y,0).GetSafeNormal(),FMath::Min(1.,Offset.Size()/62.));
    };
    if (WalkStep==0) { Press(EKeys::Six,1.6f); return; }
    if (WalkStep<=11) { Press(EKeys::E,WalkStep==11 ? 1.1f : .21f); return; }
    if (WalkStep<=20) { Press(EKeys::MouseScrollDown,WalkStep==20 ? 1.4f : .21f); return; }
    switch (WalkStep)
    {
    case 21:
        Check(Operator==P && State.Mask()==7 && State.Angle==0 && State.Scale==0,TEXT("key and wheel input aligned all marks"));
        Press(EKeys::SpaceBar,1.3f); break;
    case 22:
        Check(State.bLatched && !State.bLayer,TEXT("space latched"));
        if (!bWalkSave)
        {
            bWalkSave=true;
            Input(EKeys::F5,true);
            PendingRelease=EKeys::F5;
            NextAction=T+1.3f;
            break;
        }
        if (IsWriting()) break;
        Check(bLastWriteOK && !LastSlot.IsEmpty(),TEXT("F5 manual save and verified readback"));
        Press(EKeys::G,2.6f); break;
    case 23:
        Check(State.bLayer && !State.bArchive,TEXT("overlay from console without archive"));
        Press(EKeys::F,1.1f); break;
    case 24: Move({4030,3540},-15,-7); break;
    case 25: Move({4030,2730},-92,-8); break;
    case 26: Move({3550,2730},-155,-10); break;
    case 27: Move({3550,2545},-90,-13); break;
    case 28:
        if (!State.bArchive || Age<25) break;
        Check(BeatCount==3 && InArchive(),TEXT("three knocks and response window"));
        if (FParse::Param(FCommandLine::Get(),TEXT("G1SilentChoice"))) Step(.7f);
        else Press(EKeys::R,.7f);
        break;
    case 29:
        if (Age<35.7f) break;
        if (FParse::Param(FCommandLine::Get(),TEXT("G1SilentChoice")))
            Check(!State.bReplied && !State.bOpen && !InArchive(),TEXT("declined response remains optional"));
        else Check(State.bReplied && !State.bOpen,TEXT("optional reply recorded"));
        Press(EKeys::F,1.15f); break;
    case 30: Move({3550,2215},-68,-8); break;
    case 31:
        Look(90,-9);
        if (FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw-90))>1.2) break;
        Check(State.bComplete && State.bOpen && bLastWriteOK,TEXT("chapter and verified checkpoint"));
        Step(2.5f); break;
    case 32: Move({3550,2720},90,-11); break;
    case 33: Move({4030,2720},20,-6); break;
    case 34: Move({4030,3540},92,-10); break;
    case 35: Move({3550,3540},164,-10); break;
    case 36:
        Look(-90,-9);
        if (FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw+90))>1.2) break;
        Check(AtDesk(P) && State.bArchive && State.bOpen,TEXT("round trip via clear opening"));
        Press(EKeys::F,2.4f); break;
    case 37:
        Check(State.bLatched && Operator==P && State.bLayer,TEXT("restored console after return"));
        Press(EKeys::F,1.1f); break;
    case 38: Press(EKeys::F9,3.5f); break;
    case 39:
        Check(P->GetActorLocation().Y<2320 && P->GetBaseAimRotation().Vector().Y>.9f && State.bComplete,
            TEXT("F9 restored safe viewpoint"));
        bRecording=false;
        UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
        UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("G1Mix"),TEXT(""));
        Step(2.f); break;
    default:
        UE_LOG(LogTemp,Display,TEXT("G1WALK FINISH frames=%d result=%s"),FrameNumber,bWalkFailed ? TEXT("FAIL") : TEXT("OK"));
        FPlatformMisc::RequestExit(false);
    }
}
#endif
