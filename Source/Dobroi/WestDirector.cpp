#include "DobroiPost.h"
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/FileHelper.h"

void ADobroiPost::PrepareDirector()
{
    TArray<FString> Lines;
    FFileHelper::LoadFileToStringArray(Lines,*(FPaths::ProjectContentDir()/TEXT("G2/Events.tsv")));
    for (const auto& Row:Lines)
    {
        TArray<FString> Columns;
        Row.ParseIntoArray(Columns,TEXT("\t"),false);
        if (Columns.Num()!=5) continue;
        Registry.Add(FName(*Columns[0]));
        if (Columns[0].StartsWith(TEXT("ДС-")) && Columns[1]==TEXT("1"))
        {
            const int32 N=FCString::Atoi(*Columns[0].Right(2))-1;
            if (N<0 || N>=4) continue;
            Chance[N]=FCString::Atoi(*Columns[3]);
            EventDuration[N]=FCString::Atoi(*Columns[4]);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("G2 registry ids=%d"),Registry.Num());
    if (Registry.Num()!=137) UE_LOG(LogTemp,Error,TEXT("Invalid chapter event registry"));
}

void ADobroiPost::Mark(FName Id)
{
    if (!HasAuthority() || Events.Fired.Contains(Id)) return;
    if (!Registry.Contains(Id))
    {
        UE_LOG(LogTemp,Error,TEXT("Unknown G2 event %s"),*Id.ToString());
        return;
    }
    Events.Fired.Add(Id);
    UE_LOG(LogTemp,Display,TEXT("G2 event %s"),*Id.ToString());
}

void ADobroiPost::EndDetail()
{
    if (!DetailUntil) return;
    DetailUntil=0;
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
        if (It->GetController() && (Events.Viewer<0 || Events.Viewer==It->Seat)) It->ShowDetail(0,0);
}

bool ADobroiPost::TryDetail(int Index,ADobroiPlayer* Player,int Draw)
{
    if (!HasAuthority() || Index<0 || Index>3 || Events.Quiet>0 || Events.Played || (Events.Tried&(1<<Index))) return false;
    Events.Tried|=1<<Index;
    if (Draw>Chance[Index]) return false;
    Events.Played=Index+1;
    Events.Viewer=(Index==1 || Index==3) ? Player->Seat : -1;
    Mark(FName(*FString::Printf(TEXT("ДС-%02d"),Index+1)));
    const float T=Now();
    DetailUntil=T+EventDuration[Index];
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
        if (It->GetController() && (Events.Viewer<0 || Events.Viewer==It->Seat)) It->ShowDetail(Events.Played,T);
    return true;
}

void ADobroiPost::Direct(float Dt)
{
    if (!West.Roster) return;
    const float T=Now();
    if (HasAuthority())
    {
        if (West.Sealed) Mark(TEXT("ОК-01"));
        if (West.Studio) Mark(TEXT("ОК-02"));
        if (State.bLayer) Mark(TEXT("ОК-04"));
        if (State.bLatched && (West.Roster&(West.Roster-1))) Mark(TEXT("КО-01"));
        if (State.bArchive) Mark(TEXT("КС-04"));
        if (!Waiting) Events.Quiet=FMath::Max(0.f,Events.Quiet-Dt);
        if (T<IntroEnd || T-FoyerAt<24 || T-GlassAt<32 || InArchive()) Events.Quiet=FMath::Max(Events.Quiet,30.f);
        bool Block=Waiting || IsWriting() || Operator || West.Glass || State.bComplete || T<IntroEnd ||
            T<ReadingUntil || T-FoyerAt<24 || T-MemoryAt<12 || T-RingAt<5 || T<NoticeUntil;
        int32 Candidate=-1;
        ADobroiPlayer* Initiator=nullptr;
        bool Passed=true;
        for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
        {
            if (It->Seat<0 || !It->GetController()) continue;
            const int N=It->Seat;
            const FVector X=It->GetActorLocation();
            if (X.X<3000) Passed=false;
            Block|=It->Reading || (It->IsLocallyControlled() && It->Panel!=0);
            int Sites=0;
            const bool BehindCake=X.X>2080 && X.X<2370 && X.Y<2640;
            if (West.Entered && FVector::Dist2D(X,{762,2710,0})<169 && It->GetVelocity().Size2D()<8) Sites|=1;
            if (BehindCake && !(Events.Table&(1<<N))) Sites|=2;
            if (FVector::Dist2D(X,{2260,2810,0})<160) Events.Table|=1<<N;
            if (!ReviewOrigin[N].IsNearlyZero() && FVector::Dist2D(X,ReviewOrigin[N])>145)
            {
                ReviewOrigin[N]=FVector::ZeroVector;
                Sites|=4;
            }
            if (X.X>3030 && X.X<3400 && X.Y>3030 && X.Y<3310 && It->GetBaseAimRotation().Vector().X<-.79)
            {
                bool Empty=true;
                for (TActorIterator<ADobroiPlayer> Peer(GetWorld());Peer;++Peer)
                {
                    const double OtherX=Peer->GetActorLocation().X;
                    if (OtherX>1800 && OtherX<3000) Empty=false;
                }
                if (Empty) Sites|=8;
            }
            // A blocked edge expires immediately. No queued scare, even on the next frame.
            const int NewSites=Sites&~EnteredSite[N]&~Events.Tried;
            EnteredSite[N]=Sites;
            if (!Initiator && NewSites)
            {
                Candidate=FMath::CountTrailingZeros(uint32(NewSites));
                Initiator=*It;
            }
        }
        if (Passed && !West.Paper && !Waiting) Mark(TEXT("ОК-03"));
        if (DetailUntil && (Block || T>=DetailUntil)) EndDetail();
        if (Initiator && !Block && !Events.Played && Events.Quiet<=0)
            TryDetail(Candidate,Initiator,FMath::RandRange(1,100));
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* P=PC ? Cast<ADobroiPlayer>(PC->GetPawn()) : nullptr;
    const int K=P ? P->Detail : 0;
    const float Age=P ? T-P->DetailAt : 0;
    const bool Active=K>0 && K<=4 && Age>=0 && Age<EventDuration[K-1];
    const float Wave=Active ? FMath::Sin(UE_PI*Age/EventDuration[K-1]) : 0.f;
    for (int I=0;I<Water.Num();++I)
    {
        Water[I]->SetVisibility(Active && K==1);
        Water[I]->SetRelativeScale3D(FVector(.16,.10,.032)*(K==1 ? Wave : 0.f));
    }
    if (Shadows.Num()==4)
    {
        float Bend=0;
        if (Active && K==2 && P->GetActorLocation().Y<2640)
            Bend=Wave;
        Shadows[3]->SetRelativeLocation(FVector(2277,2771-18*Bend,109.8));
    }
    PageCorner->SetRelativeRotation(FRotator(K==3 ? Wave*38 : 0,0,0));
    Thumb->SetVisibility(Active && K==3 && Wave>.35f);
    for (int I=0;I<Palm.Num();++I)
    {
        Palm[I]->SetVisibility(Active && K==4);
        Palm[I]->SetRelativeLocation(FVector(2715+Wave*80+(I ? (I-3)*10 : 0),3884,174+(I ? 37 : 0)+Wave*11));
    }
}
