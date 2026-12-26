#include "DobroiPost.h"
#include "DobroiPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ADobroiPost::ADobroiPost()
{
    PrimaryActorTick.bCanEverTick=true;
    bReplicates=true;
    bAlwaysRelevant=true;
    SetReplicateMovement(false);
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Post06"));
    Camera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera06"));
    Camera->SetupAttachment(RootComponent);
    Camera->bCaptureEveryFrame=false;
    Camera->bCaptureOnMovement=false;
    Camera->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Camera->SetRelativeLocation(FVector(3550,3360,Post06::CameraHeight));
}

void ADobroiPost::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADobroiPost,bWest);
    DOREPLIFETIME(ADobroiPost,West);
    DOREPLIFETIME(ADobroiPost,IntroEnd);
    DOREPLIFETIME(ADobroiPost,RingAt);
    DOREPLIFETIME(ADobroiPost,FoyerAt);
    DOREPLIFETIME(ADobroiPost,GlassAt);
    DOREPLIFETIME(ADobroiPost,Focus);
    DOREPLIFETIME(ADobroiPost,MemoryAt);
    DOREPLIFETIME(ADobroiPost,Votes);
    DOREPLIFETIME(ADobroiPost,Waiting);
    DOREPLIFETIME(ADobroiPost,State);
    DOREPLIFETIME(ADobroiPost,Operator);
    DOREPLIFETIME(ADobroiPost,ReadyAt);
    DOREPLIFETIME(ADobroiPost,Lease);
    DOREPLIFETIME(ADobroiPost,OpenAt);
    DOREPLIFETIME(ADobroiPost,ArchiveAt);
    DOREPLIFETIME(ADobroiPost,LayerAt);
}

float ADobroiPost::Now() const
{
    AGameStateBase* GS=GetWorld()->GetGameState();
    return GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

void ADobroiPost::BeginPlay()
{
    Super::BeginPlay();
    if (HasAuthority()) { ReadyAt=bWest ? 1.e8f : Now()+5; CampaignId=FGuid::NewGuid(); }
#if !UE_BUILD_SHIPPING
    const TCHAR* Args=FCommandLine::Get();
    FString BindAddress;
    if (FParse::Param(Args,TEXT("unattended")) && FParse::Value(Args,TEXT("multihome="),BindAddress) && BindAddress==TEXT("127.0.0.1"))
    {
        FParse::Value(Args,TEXT("G2Test="),WestParty);
        FParse::Value(Args,TEXT("Hero="),WestHero);
        FParse::Value(Args,TEXT("G1Test="),TestParty);
        FParse::Value(Args,TEXT("G1Handoff="),HandoffParty);
    }
    bWalk=GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("G1Walk")) &&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
#endif
    BuildRoom();
    if (bWest) { BuildWest(); PrepareDirector(); }
    SetupSound();
    Refresh();
    UE_LOG(LogTemp,Display,TEXT("G1 POST06 ready, authority=%d class=%s"),HasAuthority(),*GetClass()->GetName());
}

bool ADobroiPost::AtDesk(const APawn* Player) const
{
    const FVector P=Player->GetActorLocation();
    return P.Y>3350 && FVector::Dist2D(P,Post06::Desk)<220;
}

bool ADobroiPost::AtDoor(const APawn* Player) const
{
    const FVector To=Post06::Threshold-Player->GetActorLocation();
    if (FMath::Abs(To.X)>100 || To.SizeSquared2D()>165*165) return false;
    // Use yaw only. Looking down at the slit must not suppress the knock.
    return FVector::DotProduct(Player->GetBaseAimRotation().Vector().GetSafeNormal2D(),
        To.GetSafeNormal2D())>.58f;
}

bool ADobroiPost::Occupied() const
{
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
    {
        const FVector P=It->GetActorLocation()-Post06::Threshold;
        if (FMath::Abs(P.X)<140 && FMath::Abs(P.Y)<65 && FMath::Abs(P.Z)<210) return true;
    }
    return false;
}

bool ADobroiPost::NeedsRoute() const
{
    if (Occupied()) return true;
    // Only the post side can switch the layer back on.
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
        if (It->GetController() && It->GetActorLocation().Y<2400) return true;
    return false;
}

void ADobroiPost::SetOperator(ADobroiPlayer* Next)
{
    if (Next==Operator) return;
    Operator=Next;
    ++Lease;
    ForceNetUpdate();
}

void ADobroiPost::Chapter_Implementation()
{
    ChapterUntil=Now()+5;
    Announce_Implementation(TEXT("Крылов   /   Вы тоже это видели?"));
}

void ADobroiPost::LeaveWest(APawn* Player)
{
    if (bWest && Player && HasAuthority())
    {
        if (auto* P=Cast<ADobroiPlayer>(Player))
        {
            if (West.Roster && P->Seat>=0 && P->Seat<4)
            {
                PrivateNotes[P->Seat]=P->Notes;
                Charges[P->Seat]=P->Charge;
                SafeZone[P->Seat]=ZoneFor(P);
                Waiting=true;
            }
            else ResetVotes();
        }
    }
}

void ADobroiPost::Release(APawn* Player)
{
    if (Player && Operator==Player) SetOperator(nullptr);
    if (Player) Approaching.Remove(Player);
}

void ADobroiPost::Announce_Implementation(const FString& Line)
{
    Notice=Line;
    NoticeUntil=Now()+4;
}

void ADobroiPost::Act(ADobroiPlayer* Player,EPostAction Action)
{
    if (!HasAuthority() || !Player) return;
    using A=EPostAction;
    if (Action==A::Load || Action==A::Save)
    {
        if (!Player->IsLocallyControlled()) { Player->NotifyPlayer(TEXT("Только у ведущего")); return; }
        const bool bLoad=Action==A::Load;
        if (IsWriting()) { Player->NotifyPlayer(TEXT("Идёт запись точки")); return; }
        if (Occupied() || State.bPending) { Player->NotifyPlayer(TEXT("Сначала освободите проход")); return; }
        if (!Store(bLoad))
            Announce(bLoad ? TEXT("Нет подходящей точки для этого состава") : TEXT("Ошибка записи точки"));
        else if (bLoad) Announce(TEXT("Загружена последняя точка"));
        return;
    }
    if (Action==A::Use && Operator==Player) { Release(Player); return; }
    if (AtDoor(Player))
    {
        if (Action==A::Use && !State.bLayer)
        {
            if (State.Touches<2 && ++State.Touches==2)
                Announce(TEXT("Крылов   /   На экране у вас там что?"));
        }
        else if (Action==A::Use && State.bLayer && !State.bOpen)
        {
            if (!State.bArchive)
            {
                if (Approaching.Contains(Player)) return;
                Approaching.Add(Player);
                if (State.Approach()) ArchiveAt=Now();
            }
            State.bOpen=true;
            OpenAt=Now();
        }
        else if (Action==A::Knock && State.bArchive && !State.bOpen && State.bLayer &&
                 !State.bReplied && Now()-ArchiveAt>=23 && Now()-ArchiveAt<29)
            State.bReplied=true;
        Refresh();
        return;
    }
    if (!AtDesk(Player) || Now()<ReadyAt) return;
    if (Action==A::Use || Action==A::Six)
    {
        if (Operator && Operator!=Player) { Player->NotifyPlayer(TEXT("Пульт занят")); return; }
        SetOperator(Player);
        Player->GetCharacterMovement()->StopMovementImmediately();
        if (Action==A::Six) State.bSix=true;
    }
    if (Operator!=Player || !State.bSix) { ForceNetUpdate(); return; }
    if (Action==A::Latch)
    {
        State.Stop();
        if (State.Mask()!=7) Player->NotifyPlayer(TEXT("Контуры ещё двоятся"));
        else Player->NotifyPlayer(FString());
    }
    else if (Action==A::Layer)
    {
        const bool bBefore=State.bLayer;
        State.Toggle(NeedsRoute());
        if (!bBefore && State.bLayer) LayerAt=Now();
        if (!bBefore && !State.bLayer) Rebound();
        if (!State.bLayer && !bBefore)
            Player->NotifyPlayer(State.Mask()==7 ? TEXT("Кадр не закреплён") : TEXT("Клавиша вернулась"));
    }
    else State.Adjust(Action);
    Refresh();
}

void ADobroiPost::Tick(float Delta)
{
    Super::Tick(Delta);
    if (bWest) { WestTick(Delta); Direct(Delta); }
#if !UE_BUILD_SHIPPING
    if (bWest && WestParty) CheckWest(Delta);
#endif
    if (HasAuthority())
    {
        if (Operator && (!IsValid(Operator) || !Operator->GetController() || !AtDesk(Operator)))
            SetOperator(nullptr);
        if (State.bPending && !NeedsRoute()) { State.CheckThreshold(false); Refresh(); }
        bool bEvery=true;
        int32 Count=0;
        for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
        {
            if (!It->GetController()) continue;
            ++Count;
            if (It->GetActorLocation().Y>2320) bEvery=false;
            if (!AtDoor(*It)) { Approaching.Remove(*It); continue; }
            if (!Approaching.Contains(*It))
            {
                Approaching.Add(*It);
                if (State.Approach())
                {
                    ArchiveAt=Now();
                    UE_LOG(LogTemp,Display,TEXT("G1 KS-04 first approach"));
                    Refresh();
                }
            }
        }
        if ((!bWest || !Waiting) && Count && bEvery && State.bOpen && !State.bComplete)
        {
            State.bComplete=true;
            if (bWest) Mark(TEXT("ПР-01"));
            Refresh();
            Chapter();
            bQueueChapter=true;
        }
        if (bQueueChapter && (!bWest || Stable()) && !IsWriting() && !Occupied() && !State.bPending)
        {
            bQueueChapter=false;
            if (!Store(false,true)) Announce(TEXT("Не удалось записать точку"));
        }
    }
    UpdateScene(Delta);
#if !UE_BUILD_SHIPPING
    if (bWalk) Walk(Delta);
#endif
#if !UE_BUILD_SHIPPING
    if (TestParty>0 && Now()>=TestNext) CheckPrototype();
    if (HandoffParty>0 && Now()>=TestNext) CheckHandoff();
#endif
}

