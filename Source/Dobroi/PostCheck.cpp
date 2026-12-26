#include "DobroiPost.h"
#if !UE_BUILD_SHIPPING
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"
#include "TimerManager.h"
#include "Misc/App.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerInput.h"

// Opt-in local Development integration probe. Uses real actors, component collision,
// server actions, save slots isolated from play and real client replication.
// Positions are set directly, so this cannot certify manual navigation.
void ADobroiPost::CheckPrototype()
{
    using A=EPostAction;
    auto Check=[this](bool bOK,const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK %s %s"),bOK ? TEXT("OK") : TEXT("FAIL"),Name);
        if (!bOK) bTestError=true;
    };
    auto Finish=[this]()
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK FINISH party=%d authority=%d result=%s"),TestParty,
            HasAuthority(),bTestError ? TEXT("FAIL") : TEXT("OK"));
        TestParty=0;
        FPlatformMisc::RequestExit(false);
    };
    const float T=Now();
    TestNext=T+.1f;
    if (T>135) { Check(false,TEXT("timeout")); Finish(); return; }
    auto* Host=Cast<ADobroiPlayer>(GetWorld()->GetFirstPlayerController() ?
        GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr);
    if (!Host || !Host->IsLocallyControlled()) return;
    if (IsWriting()) return;
    auto Closed=[this]()
    {
        FCollisionQueryParams Params;
        for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It) Params.AddIgnoredActor(*It);
        return GetWorld()->LineTraceTestByChannel({3550,2540,106},{3550,2250,106},ECC_Visibility,Params);
    };
    if (!HasAuthority())
    {
        if (TestStep==0 && State.bLatched && !State.bLayer)
        {
            Check(Closed() && State.Mask()==7,TEXT("client shared marks and blocked wall"));
            ++TestStep;
        }
        if (TestStep==1 && State.bOpen && State.bArchive)
        {
            Check(!Closed(),TEXT("client single open passage"));
            ++TestStep;
        }
        if (TestStep==2 && State.bComplete && Lease>=10)
        {
            Check(State.bLayer && !Closed(),TEXT("client group checkpoint"));
            Finish();
        }
        return;
    }
    TArray<ADobroiPlayer*> Party;
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
        if (It->GetController()) Party.Add(*It);
    if (!TestStep && (Party.Num()!=TestParty || T<ReadyAt+(FApp::CanEverRender()?5.f:.5f))) return;
    auto Go=[](ADobroiPlayer* Pawn,FVector V)
    {
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        Pawn->SetActorLocation(V,false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Photo=[this](FString Name)
    {
        if (!FApp::CanEverRender()) return;
        FTimerHandle Handle;
        GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateLambda([Name]()
        {
            FScreenshotRequest::RequestScreenshot(Name,false,false);
        }),.85f,false);
    };
    TestNext=T+1.5f;
    switch (TestStep++)
    {
    case 0:
    {
        Photo(TEXT("G1-Tuning"));
        uint8 Roster=0;
        for (auto* P: Party) if (P->Seat>=0 && P->Seat<4) Roster|=1<<P->Seat;
        Check(Roster==(1<<TestParty)-1,TEXT("distinct player seats"));
        Check(AtDesk(Host) && Closed(),TEXT("spawn and solid wall"));
        Check(GetClass()->GetName()==TEXT("BP_Post06_C"),TEXT("Blueprint post active"));
        Check(!State.bArchive && !State.Mistakes,TEXT("inspection without penalty"));
        Go(Host,{3680,2470,91});
        Check(!AtDoor(Host),TEXT("side wall has no open prompt"));
        Go(Host,{3550,2520,91});
        Host->Send(A::Use);
        Host->Send(A::Use);
        Check(State.Touches==2 && !State.bArchive && !State.bLayer,TEXT("two wall touches without KS-04"));
        Go(Host,{3550,3540,91});
        Host->Send(A::Six);
        Check(State.bSix && Operator==Host,TEXT("operator selects 6"));
        Host->Request(A::Right,3,Lease);
        Check(State.Angle==-11,TEXT("duplicate request ignored"));
        if (TestParty>1)
        {
            for (auto* P : Party) if (P!=Host) { Act(P,A::Six); Act(P,A::Right); }
            Check(Operator==Host && State.Angle==-11,TEXT("second operator rejected"));
        }
        break;
    }
    case 1:
    {
        Photo(TEXT("G1-Aligned"));
        const int OldLease=Lease;
        Host->Send(A::Use);
        Host->Send(A::Use);
        Host->Request(A::Right,6,OldLease);
        Check(State.Angle==-11 && Operator==Host,TEXT("expired lease rejected"));
        Host->Send(A::Six);
        for (int I=0; I<3; ++I) Host->Send(A::Layer);
        Check(State.Mistakes==3 && !State.bHint && !State.bLayer,TEXT("three failures, hint held"));
        for (int I=0; I<11; ++I) Host->Send(A::Right);
        Check(State.bHint && State.Mask()==1,TEXT("handle hint and moon only"));
        for (int I=0; I<9; ++I) Host->Send(A::ZoomOut);
        Host->Send(A::Layer);
        Check(State.Mask()==7 && !State.bLayer && !State.bLatched,TEXT("all marks require latch"));
        Host->Send(A::Latch);
        Check(State.bLatched && Store(false),TEXT("save latched frame"));
        break;
    }
    case 2:
        Photo(TEXT("G1-Door"));
        Check(bLastWriteOK && !LastSlot.IsEmpty(),TEXT("asynchronous save read back"));
        Host->Send(A::Layer);
        Check(State.bLayer && !State.bArchive && Closed(),TEXT("layer without KS-04, door shut"));
        bSimulateWriteFailure=true;
        Check(Store(false) && !bLastWriteOK && Notice.Contains(TEXT("Ошибка")),TEXT("injected write failure produces no success"));
        bSimulateWriteFailure=false;
        Check(Store(true) && State.bLatched && !State.bLayer && Closed(),TEXT("load before layer"));
        Host->Send(A::Use);
        Host->Send(A::Layer);
        Host->Send(A::Use);
        Check(!Operator && State.bLayer,TEXT("unattended layer"));
        Go(Host,{3550,2520,91});
        break;
    case 3:
        Photo(TEXT("G1-Open"));
        Check(State.bArchive && !State.bOpen,TEXT("KS-04 on approach"));
        Host->Send(A::Use);
        Check(State.bOpen && !Closed() && !State.Approach(),TEXT("immediate open, no duplicate"));
        State.Toggle(false);
        Refresh();
        State.Toggle(false);
        Refresh();
        Check(State.bLayer && !InArchive() && State.bArchive && !State.Approach(),TEXT("rapid relayer cannot resume KS-04"));
        Host->Send(A::Use);
        Check(State.bOpen && Store(false),TEXT("save after opening"));
        Go(Host,{3550,2400,91});
        break;
    case 4:
        Check(bLastWriteOK && OpenBlock->GetCollisionEnabled()!=ECollisionEnabled::NoCollision,TEXT("open leaf keeps side collision"));
        Check(!State.Approach() && !InArchive(),TEXT("no second archive on late approach"));
        Check(Occupied() && !Store(false) && !Store(true),TEXT("occupied threshold blocks save and load"));
        State.Toggle(Occupied());
        Check(State.bPending && State.bOpen && !Closed(),TEXT("delayed shutoff"));
        Go(Host,{3550,2520,91});
        break;
    case 5:
        Check(!State.bLayer && Closed() && State.bLatched,TEXT("clear threshold closes, latch retained"));
        Check(Store(true) && State.bOpen && !Closed() && State.bArchive,TEXT("load restores open door"));
        if (Party.Num()!=TestParty) { Check(false,TEXT("lost client")); Finish(); return; }
        for (int32 I=0; I<Party.Num(); ++I) Go(Party[I],FVector(3530+I*88,2230,91));
        break;
    case 6:
        Check(State.bComplete && !Closed(),TEXT("group crossing and return available"));
        Go(Host,{3550,2520,91});
        break;
    case 7:
    {
        Check(State.bComplete && State.bArchive && !Closed(),TEXT("return keeps checkpoint"));
        Check(Store(true) && State.bComplete && Host->GetActorLocation().Y<2320 &&
            Host->GetActorLocation().X>3500,TEXT("safe chapter load position"));
        TestNext=T+.45f;
        break;
    }
    case 8:
    {
        Check(Host->GetBaseAimRotation().Vector().Y>0,TEXT("camera faces return route after viewport update"));
        auto* Broken=Cast<UPostSave>(UGameplayStatics::LoadGameFromSlot(LastSlot,0));
        if (Broken)
        {
            Broken->Integrity^=1;
            Check(UGameplayStatics::SaveGameToSlot(Broken,LastSlot,0) && Store(true) && State.bOpen && !State.bComplete,
                TEXT("corrupt newest QA generation falls back to last verified state"));
        }
        else Check(false,TEXT("missing QA snapshot"));
        if (TestParty==1)
        {
            // Restore a schema-1 slot in a separate QA namespace before walking back.
            UPostSave* Legacy=NewObject<UPostSave>();
            Legacy->Party=1;
            Legacy->State=State;
            Legacy->Generation=10;
            Check(UGameplayStatics::SaveGameToSlot(Legacy,LastSlot,0) && Store(true) && State.bOpen &&
                State.bArchive && State.bLatched,TEXT("schema 1 QA checkpoint read without repeating archive"));
            Go(Host,{3550,3540,91});
            Photo(TEXT("G1-Desk"));
            TestNext=T+1.25f;
            break;
        }
        Check(Store(false),TEXT("restart write after fallback"));
        TestNext=T+.6f;
        break;
    }
    case 9:
        if (TestParty==1) { TestStep=12; TestNext=T; break; }
        Check(Store(true) && State.bOpen,TEXT("reopen recovered generation"));
        for (auto* P : Party) Go(P,FVector(3550+P->Seat*105,2210,91));
        TestNext=T+.8f;
        break;
    case 10:
        Check(State.bComplete,TEXT("final replicated checkpoint"));
        Finish();
        break;
    default:
    {
        // A separate solo round trip with real movement and collisions, no
        // teleport between waypoints. This also checks the window bypass.
        static const FVector2D Path[]={{4010,3540},{4010,2710},{3550,2710},{3550,2220},
            {3550,2720},{4010,2720},{4010,3540},{3550,3540}};
        const int32 Index=TestStep-13;
        const FVector Here=Host->GetActorLocation();
        const FVector2D Offset=Path[Index]-FVector2D(Here);
        if (Offset.Size()>16)
        {
            --TestStep;
            Host->AddMovementInput(FVector(Offset.X,Offset.Y,0).GetSafeNormal());
        }
        else
        {
            Host->GetCharacterMovement()->StopMovementImmediately();
            Check(FMath::Abs(Here.Z-90)<8,TEXT("walk waypoint on floor"));
            if (Index==UE_ARRAY_COUNT(Path)-1)
            {
                Check(AtDesk(Host),TEXT("walk from desk via doorway and back"));
                Finish();
            }
        }
        TestNext=T;
        break;
    }
    }
}
#endif

#if !UE_BUILD_SHIPPING
// Independent clients send the same RPCs as a human operator. No simulated logout.
void ADobroiPost::CheckHandoff()
{
    using A=EPostAction;
    const float T=Now();
    TestNext=T+.05f;
    auto Check=[this](bool Pass,const TCHAR* What)
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK %s %s"),Pass ? TEXT("OK") : TEXT("FAIL"),What);
        bTestError|=!Pass;
    };
    auto Finish=[this]()
    {
        UE_LOG(LogTemp,Display,TEXT("G1CHECK FINISH party=%d authority=%d handoff result=%s"),
            HandoffParty,HasAuthority(),bTestError ? TEXT("FAIL") : TEXT("OK"));
        HandoffParty=0;
        FPlatformMisc::RequestExit(false);
    };
    if (T>100) { Check(false,TEXT("handoff timeout")); Finish(); return; }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Me=PC ? Cast<ADobroiPlayer>(PC->GetPawn()) : nullptr;
    if (!Me || !Me->IsLocallyControlled() || Me->Seat<0) return;
    if (!HasAuthority())
    {
        if (TestStep==0 && Lease==1 && AtDesk(Me))
        {
            Me->Send(A::Six);
            ++TestStep;
        }
        if (TestStep==1 && Lease==2)
        {
            Check(Me->Message.Contains(TEXT("занят")),TEXT("server rejected busy control"));
            Me->Send(A::Use);
            ++TestStep;
        }
        if (TestStep==2 && Lease==3 && Operator==Me)
        {
            Me->Send(A::Right);
            ++TestStep;
        }
        if (TestStep==3 && State.Angle==-10)
        {
            Check(Operator==Me,TEXT("client owns handle and adjusted angle"));
            Me->Send(A::Use);
            ++TestStep;
        }
        if (Lease==6 && Me->Seat==1 && State.bOpen && TestStep<5)
        {
            Me->Send(A::Use);
            TestStep=5;
        }
        if (Lease==7 && Operator==Me && TestStep==5)
        {
            Me->Send(A::Layer);
            TestStep=6;
        }
        if (TestStep==6 && State.bPending)
        {
            Check(State.bOpen && State.bLatched,TEXT("operator leaving while threshold occupied"));
            Finish();
        }
        else if (Lease>=9 && Me->Seat!=1)
        {
            Check(!State.bLayer && State.bLatched,TEXT("remaining peer kept aligned frame"));
            Finish();
        }
        return;
    }
    TArray<ADobroiPlayer*> Players;
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
        if (It->GetController()) Players.Add(*It);
    auto Place=[](ADobroiPlayer* P,FVector Pos)
    {
        P->GetCharacterMovement()->StopMovementImmediately();
        P->SetActorLocation(Pos,false,nullptr,ETeleportType::TeleportPhysics);
    };
    if (!TestStep && Players.Num()==HandoffParty && T>ReadyAt+1)
    {
        for (auto* P:Players)
        {
            if (P==Me) continue;
            Place(P,FVector(P->Seat==1 ? 3450 : P->Seat==2 ? 3650 : 3710, P->Seat==3 ? 3480 : 3540,91));
        }
        Me->Send(A::Six);
        Check(Operator==Me && Lease==1,TEXT("host owns console"));
        TestNext=T+2;
        ++TestStep;
    }
    else if (TestStep==1)
    {
        Check(Operator==Me && State.Angle==-11,TEXT("clients did not steal console"));
        Me->Send(A::Use);
        ++TestStep;
    }
    else if (TestStep==2 && Lease==4)
    {
        Check(!Operator && State.Angle==-10,TEXT("single winner transferred one increment"));
        Me->Send(A::Use);
        Check(Operator==Me,TEXT("host took over after client release"));
        for (int I=0;I<10;++I) Me->Send(A::Right);
        for (int I=0;I<9;++I) Me->Send(A::ZoomOut);
        Me->Send(A::Latch);
        Me->Send(A::Layer);
        Me->Send(A::Use);
        Place(Me,{3550,2520,91});
        Me->Send(A::Use);
        Place(Me,{3550,2400,91});
        Check(State.bOpen && Occupied(),TEXT("host in real doorway"));
        ++TestStep;
    }
    else if (TestStep==3 && Players.Num()==HandoffParty-1 && !Operator)
    {
        Check(Lease==8 && State.bPending && State.bOpen && Occupied(),TEXT("disconnected operator released without closing"));
        Place(Me,{3550,2250,91});
        ++TestStep;
        TestNext=T+.5f;
    }
    else if (TestStep==4)
    {
        Check(State.bOpen && State.bPending && NeedsRoute(),TEXT("straggler retains return path"));
        Place(Me,{3550,3540,91});
        TestNext=T+.45f;
        ++TestStep;
    }
    else if (TestStep==5)
    {
        Me->Send(A::Use);
        Check(Operator==Me && State.bLatched && !State.bLayer && !State.bPending,TEXT("operator recovered after disconnect"));
        TestNext=T+1;
        ++TestStep;
    }
    else if (TestStep==6) Finish();
}
#endif
