#include "DobroiPost.h"
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Crc.h"

uint32 UPostSave::Digest() const
{
    FString Data=ContentRevision+TEXT("|")+CampaignId.ToString()+TEXT("|")+CheckpointId.ToString();
    Data+=FString::Printf(TEXT("|%lld|%d|%d|%d|%u|%u|%u"),TimeUTC,Format,Party,Generation,
        uint32(InitialRoster),uint32(Roster),uint32(Beyond));
    FString Fields;
    FPostState::StaticStruct()->ExportText(Fields,&State,nullptr,nullptr,PPF_None,nullptr);
    if (Format==3)
    {
        FString Entry;
        FWestState::StaticStruct()->ExportText(Entry,&West,nullptr,nullptr,PPF_None,nullptr);
        Data+=Entry;
        FString Recorded;
        FChapterEvents::StaticStruct()->ExportText(Recorded,&Events,nullptr,nullptr,PPF_None,nullptr);
        Data+=Recorded;
        for (const auto* Array:{&Guests,&Notes,&Energy,&Zones})
        {
            Data+=TEXT("|");
            for (int32 Item:*Array) Data+=FString::Printf(TEXT("%d,"),Item);
        }
    }
    return FCrc::StrCrc32(*(Data+Fields));
}

bool UPostSave::ValidFor(uint8 Heroes,int32 Size) const
{
    if (Party!=Size || Generation<=0 || Generation==MAX_int32 || !State.IsValidState() || State.bPending) return false;
    if (Format==1) return !CampaignId.IsValid() && ContentRevision.IsEmpty() && Integrity==0 && Heroes==(1<<Size)-1;
    if (Format==3)
    {
        if (ContentRevision!=TEXT("G2.1") || InitialRoster!=Heroes || West.Roster!=Heroes ||
            Events.Tried<0 || Events.Tried>15 || Events.Played<0 || Events.Played>4 ||
            (Events.Played && !(Events.Tried&(1<<(Events.Played-1)))) ||
            Events.Viewer< -1 || Events.Viewer>3 || (Events.Viewer>=0 && !(Heroes&(1<<Events.Viewer))) ||
            !FMath::IsFinite(Events.Quiet) || Events.Quiet<0 || Events.Quiet>300 ||
            Guests.Num()!=4 || Notes.Num()!=4 || Energy.Num()!=4 || Zones.Num()!=4 ||
            West.Level<0 || West.Level>3 || West.Paper<0 || West.Paper>2 || West.Cell< -1 || West.Cell>4 ||
            (West.Cell>=0 && West.Cell<4 && !(Heroes&(1<<West.Cell))) ||
            (West.Pass&~Heroes) || (West.Entered&~West.Pass) || (West.Sealed && West.Entered!=Heroes) ||
            (State.bSix && !West.Glass) || (West.Glass && !West.Entered)) return false;
        int32 Seen=0;
        for (int32 I=0;I<4;I++)
        {
            if (Energy[I]<0 || Energy[I]>West.Capacity() || Notes[I]<0 || Notes[I]>15 ||
                Zones[I]<0 || Zones[I]>4 || Guests[I]<-1 || Guests[I]>3) return false;
            if (Guests[I]!=-1)
            {
                if (Seen&(1<<Guests[I])) return false;
                Seen|=1<<Guests[I];
            }
            if ((Heroes&(1<<I)) && ((Zones[I]==4)!=((Beyond&(1<<I))!=0) ||
                (Zones[I]==0 && West.Sealed) || (Zones[I]>0 && !(West.Pass&(1<<I))))) return false;
        }
        if (Seen!=Heroes) return false;
    }
    else if (Format!=2 || ContentRevision!=TEXT("G1.2")) return false;
    return CampaignId.IsValid() && Roster==Heroes &&
        (InitialRoster & Heroes)==Heroes && (Beyond & ~Roster)==0 && (!Beyond || State.bOpen) &&
        TimeUTC>0 && !CheckpointId.IsNone() && Digest()==Integrity;
}

bool ADobroiPost::Store(bool bLoad,bool bChapter)
{
    if (!HasAuthority() || IsWriting() || Occupied() || State.bPending || !State.IsValidState()) return false;
    if (bWest) EndDetail();
    TArray<ADobroiPlayer*> Players;
    uint8 Heroes=0,Across=0;
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
    {
        if (!It->GetController()) continue;
        if (It->Seat<0 || It->Seat>3 || (Heroes & (1<<It->Seat))) return false;
        Heroes|=1<<It->Seat;
        if (It->GetActorLocation().Y<2400) Across|=1<<It->Seat;
        Players.Add(*It);
    }
    if (!Heroes || (bWest && !bLoad && !Stable())) return false;
    const int32 Count=Players.Num();
    FString Prefix=FString::Printf(TEXT("Dobroi_G1_%d_"),Count);
    if (bWest)
    {
        Prefix=FString::Printf(TEXT("Dobroi_G2_%d_"),int(Heroes));
        for (int32 Seat:Profiles) Prefix+=FString::FromInt(Seat+1);
        Prefix+=TEXT("_");
    }
    else if (Heroes!=(1<<Count)-1) Prefix+=FString::Printf(TEXT("H%d_"),int(Heroes));
#if !UE_BUILD_SHIPPING
    if (TestParty || HandoffParty || WestParty) Prefix=FString::Printf(TEXT("QA_%d_"),FPlatformProcess::GetCurrentProcessId())+Prefix;
#endif
    if (GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("G1Walk"))) Prefix=TEXT("Walk_")+Prefix;
    UPostSave* Best=nullptr;
    int32 Next=0;
    for (int32 I=0; I<2; ++I)
    {
        const FString Slot=Prefix+FString::FromInt(I);
        if (!UGameplayStatics::DoesSaveGameExist(Slot,0)) continue;
        auto* Candidate=Cast<UPostSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if (Candidate && (bWest ? (Candidate->Format==3 && Candidate->Guests==Profiles) : Candidate->Format<=2)
            && Candidate->ValidFor(Heroes,Count) && (!Best || Candidate->Generation>Best->Generation))
        {
            Best=Candidate;
            Next=1-I;
        }
    }
    if (bLoad)
    {
        if (!Best) return false;
        SetOperator(nullptr);
        ++Lease;
        State=Best->State;
        const bool bLegacy=Best->Format==1;
        if (!bLegacy) CampaignId=Best->CampaignId;
        InitialRoster=bLegacy ? Heroes : Best->InitialRoster;
        const uint8 SavedSide=bLegacy ? (State.bComplete && State.bOpen ? Heroes : 0) : Best->Beyond;
        ArchiveAt=LayerAt=OpenAt=-100;
        ChapterUntil=0;
        ReadyAt=Now();
        if (bWest)
        {
            West=Best->West;
            Events=Best->Events;
            FMemory::Memzero(EnteredSite);
            for (auto& Point:ReviewOrigin) Point=FVector::ZeroVector;
            ReadyAt=West.Glass ? Now() : 1.e8f;
            IntroEnd=0;
            GlassAt=RingAt=FoyerAt=MemoryAt=-100;
            Votes=0;
            Focus=-1;
            Waiting=false;
        }
        Approaching.Reset();
        bQueueChapter=false;
        bSilentRestore=true;
        Refresh();
        bSilentRestore=false;
        for (ADobroiPlayer* P : Players)
        {
            if (bWest)
            {
                P->Notes=Best->Notes[P->Seat];
                P->Charge=Best->Energy[P->Seat];
                P->LightOn=false;
                P->CellSeconds=0;
                PlaceWest(P,Best->Zones[P->Seat]);
                P->NotifyPlayer(FString());
                P->ForceNetUpdate();
                continue;
            }
            const bool bBeyond=(SavedSide & (1<<P->Seat))!=0;
            // Four separate pads clear of the leaf, other capsules, the desk and the threshold.
            static constexpr int PostX[]={3550,3450,3650,3780};
            static constexpr int HallX[]={3550,3670,3790,3910};
            const FVector Start=bBeyond ? FVector(HallX[P->Seat],2200,91) : FVector(PostX[P->Seat],3540,91);
            const FRotator Look=bBeyond ? (FVector(3550,2580,91)-Start).Rotation() : FRotator(0,-90,0);
            P->GetCharacterMovement()->StopMovementImmediately();
            P->SetActorLocationAndRotation(Start,Look,false,nullptr,ETeleportType::TeleportPhysics);
            P->GetController()->SetControlRotation(Look);
            P->GetController()->ClientSetRotation(Look,true);
            P->NotifyPlayer(FString());
        }
        UE_LOG(LogTemp,Display,TEXT("G1 restore schema=%d revision=%d roster=%d side=%d"),Best->Format,Best->Generation,int(Heroes),int(SavedSide));
        return true;
    }

    if (Across && !State.bOpen) return false;
    UPostSave* Save=NewObject<UPostSave>();
    Save->Format=2;
    Save->ContentRevision=TEXT("G1.2");
    Save->CampaignId=CampaignId;
    Save->CheckpointId=bChapter ? TEXT("PR-01") : TEXT("Post06");
    Save->TimeUTC=FDateTime::UtcNow().GetTicks();
    InitialRoster|=Heroes;
    Save->InitialRoster=InitialRoster;
    Save->Roster=Heroes;
    Save->Beyond=Across;
    Save->Party=Count;
    Save->Generation=Best ? Best->Generation+1 : 1;
    Save->State=State;
    if (bWest)
    {
        Save->Format=3;
        Save->ContentRevision=TEXT("G2.1");
        Save->West=West;
        Save->Events=Events;
        Save->Guests=Profiles;
        Save->Notes.Init(0,4);
        Save->Energy.Init(0,4);
        Save->Zones.Init(0,4);
        for (auto* P:Players)
        {
            Save->Notes[P->Seat]=P->Notes;
            Save->Energy[P->Seat]=P->Charge;
            Save->Zones[P->Seat]=ZoneFor(P);
        }
        if (!bChapter && !West.Glass) Save->CheckpointId=TEXT("WestWing");
    }
    Save->Integrity=Save->Digest();
    PendingSave=Save;
    bPendingChapter=bChapter;
    bLastWriteOK=false;
    const FString Slot=Prefix+FString::FromInt(Next);
#if !UE_BUILD_SHIPPING
    if (TestParty && bSimulateWriteFailure)
    {
        SaveFinished(Slot,0,false);
        return true;
    }
#endif
    UGameplayStatics::AsyncSaveGameToSlot(Save,Slot,0,FAsyncSaveGameToSlotDelegate::CreateUObject(this,&ADobroiPost::SaveFinished));
    return true;
}

void ADobroiPost::SaveFinished(const FString& Slot,int32 User,bool bOK)
{
    if (!PendingSave) return;
    auto* Read=bOK ? Cast<UPostSave>(UGameplayStatics::LoadGameFromSlot(Slot,User)) : nullptr;
    bLastWriteOK=Read && Read->ValidFor(PendingSave->Roster,PendingSave->Party) &&
        Read->Integrity==PendingSave->Integrity && Read->Generation==PendingSave->Generation;
    if (bLastWriteOK) LastSlot=Slot;
    UE_LOG(LogTemp,Display,TEXT("G1 checkpoint slot=%s revision=%d verified=%d"),*Slot,PendingSave->Generation,bLastWriteOK);
    PendingSave=nullptr;
    Announce(!bLastWriteOK ? TEXT("Ошибка записи. Проверьте свободное место") :
        bPendingChapter ? TEXT("Крылов   /   Вы тоже это видели?     •     Точка сохранена") : TEXT("Точка сохранена"));
}
