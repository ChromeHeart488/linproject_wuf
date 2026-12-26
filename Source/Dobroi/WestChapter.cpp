#include "DobroiPost.h"
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace WestWing
{
    enum class ESite { None, Pass, Wall, Gate, Studio, Cell, Newspaper, Glass, Map, Binder };
    ESite Site(const FVector& X)
    {
        if (X.X<80 && X.Y>=2690 && X.Y<3090 && X.X>-222) return ESite::Pass;
        if (X.X<40 && X.X>-210 && FMath::Abs(X.Y-3535)<142) return ESite::Wall;
        if (X.X>=350 && X.X<650) return ESite::Gate;
        if (FVector::Dist2D(X,{2000,4190,0})<210) return ESite::Studio;
        if (FVector::Dist2D(X,{1590,3570,0})<197) return ESite::Map;
        if (X.Y<3910 && FVector::Dist2D(X,{2215,3800,0})<163) return ESite::Binder;
        if (X.X>1800 && X.Y<3910 && FVector::Dist2D(X,{2520,3850,0})<202) return ESite::Newspaper;
        if (X.X>1800 && FVector::Dist2D(X,{2580,2800,0})<178) return ESite::Cell;
        if (X.X>3900 && X.Y>3000 && X.Y<3330) return ESite::Glass;
        return ESite::None;
    }
    int Number(EPostAction A)
    {
        using E=EPostAction;
        return A==E::BarrelOne ? 0 : A==E::BarrelTwo ? 1 : A==E::Three ? 2 : A==E::Four ? 3 : A==E::Five ? 4 : -1;
    }
}

int32 ADobroiPost::Group(bool RequireReady) const
{
    int32 Bits=0;
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
    {
        if (!It->GetController()) continue;
        if (It->Guest<0 || It->Seat<0 || It->Seat>=4 || (RequireReady && !It->Ready) || (Bits&(1<<It->Seat))) return 0;
        Bits|=1<<It->Seat;
    }
    return Bits;
}

void ADobroiPost::ResetVotes()
{
    Votes=0;
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
    {
        It->Ready=false;
        It->ForceNetUpdate();
    }
}

void ADobroiPost::JoinWest(ADobroiPlayer* Player,int32 Guest)
{
    UE_LOG(LogTemp,Display,TEXT("G2 joined guest=%d campaignRoster=%d"),Guest,West.Roster);
    Player->Guest=Guest;
    if (!West.Roster)
    {
        Player->Seat=INDEX_NONE;
        ResetVotes();
        return;
    }
    const int32 Id=Profiles[Guest];
    if (Id<0 || Id>3) return;
    Player->Seat=Id;
    Player->Notes=PrivateNotes[Id];
    Player->Charge=Charges[Id];
    PlaceWest(Player,SafeZone[Id]);
    Player->ForceNetUpdate();
    Waiting=Group(false)!=West.Roster;
    ForceNetUpdate();
}

int32 ADobroiPost::ZoneFor(ADobroiPlayer* Player) const
{
    const FVector X=Player->GetActorLocation();
    if (X.Y<2400 && State.bOpen) return 4;
    if (X.X>3000 && West.Glass) return 3;
    if (X.X>1800 && X.Y<3910) return 2;
    if (West.Sealed || X.X>600) return 1;
    return 0;
}

void ADobroiPost::PlaceWest(ADobroiPlayer* Player,int32 Zone)
{
    int32 I=Player->Seat;
    FVector At(-180-150*I,2990,91);
    FRotator Look=FRotator::ZeroRotator;
    if (Zone==1) At=FVector(890,3000+100*I,91);
    if (Zone==2) At=FVector(2040+112*I,3140,91);
    if (Zone==3) { At=FVector(3550+I*132,3550,91); Look.Yaw=-90; }
    if (Zone==4) { At=FVector(3550+I*121,2200,91); Look.Yaw=90; }
    Player->GetCharacterMovement()->StopMovementImmediately();
    Player->SetActorLocationAndRotation(At,Look,false,nullptr,ETeleportType::TeleportPhysics);
    Player->GetController()->SetControlRotation(Look);
    Player->GetController()->ClientSetRotation(Look,true);
}

bool ADobroiPost::Locked(const ADobroiPlayer* Player) const
{
    return !West.Roster || Waiting || Now()<IntroEnd || (Focus==Player->Seat && Now()-GlassAt<8);
}

void ADobroiPost::StartWest(bool Load)
{
    const int32 Bits=Group(true);
    if (!Bits) { Announce(TEXT("Каждый участник должен выбрать героя и подтвердить готовность")); return; }
    Profiles.Init(-1,4);
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
        if (It->GetController()) Profiles[It->Guest]=It->Seat;
    if (Load)
    {
        if (!Store(true)) { Announce(TEXT("Для этих героев и мест нет подходящей записи")); return; }
        Announce(TEXT("Контрольная точка восстановлена"));
    }
    else
    {
        West.Roster=Bits;
        Mark(TEXT("КС-01"));
        InitialRoster=Bits;
        IntroEnd=Now()+40;
        for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
            if (It->GetController()) It->Charge=West.Capacity();
        UE_LOG(LogTemp,Display,TEXT("G2 KS-01 roster=%d level=%d"),Bits,West.Level);
    }
    ResetVotes();
    ForceNetUpdate();
}

bool ADobroiPost::Stable() const
{
    return West.Roster && !Waiting && Group(false)==West.Roster && Now()>=IntroEnd && Now()-FoyerAt>=24 &&
        Now()-GlassAt>=32 && Now()-MemoryAt>=12 && Now()-RingAt>=5 && !InArchive();
}

FString ADobroiPost::Context(const ADobroiPlayer* Player) const
{
    if (Player->Seat<0 || Locked(Player) || Operator==Player) return {};
    const bool Given=(West.Pass&(1<<Player->Seat))!=0;
    using namespace WestWing;
    switch (Site(Player->GetActorLocation()))
    {
    case ESite::Pass:
        if (!West.Rang || Now()-RingAt<5) return {};
        return Given ? TEXT("Пропуск принят    /    Вход справа") : TEXT("E    Предъявить свой пропуск");
    case ESite::Gate:
        if (!Given) return TEXT("Предъявите пропуск у окошка снаружи");
        break;
    case ESite::Wall:
        if (West.Rang && !West.Knocked && !West.Sealed && Now()-RingAt>=5) return TEXT("E    Коснуться стены");
        break;
    case ESite::Studio: return West.Studio ? TEXT("Заперто изнутри") : TEXT("E    Проверить ручку студии");
    case ESite::Map: return TEXT("СТУДИЯ    /    АППАРАТНАЯ № 6    →    ЧЕРЕЗ РЕДАКЦИЮ");
    case ESite::Cell: if (West.Cell==-1) return TEXT("E    Взять батарейку из ящика"); break;
    case ESite::Binder: return TEXT("E    Осмотреть подшивку");
    case ESite::Newspaper:
        return West.Paper==0 ? TEXT("E    Снять вырезку") : West.Paper==1 ? TEXT("E    Перевернуть") : TEXT("E    Прочитать оборот");
    case ESite::Glass: if (West.Glass && Now()>=ReadyAt) return TEXT("Крылов   /   Включите шестую камеру у окна"); break;
    default: break;
    }
    return {};
}

void ADobroiPost::WestAction(ADobroiPlayer* P,EPostAction A,int32 Ticket)
{
    using namespace WestWing;
    using E=EPostAction;
    if (!HasAuthority() || !P || P->Guest<0 || !P->GetController()) return;
    const bool Host=P->IsLocallyControlled();
    const int Choice=Number(A);
    if (!West.Roster)
        UE_LOG(LogTemp,Display,TEXT("G2 lobby guest=%d action=%d number=%d"),P->Guest,int(A),Choice);
    if (!West.Roster)
    {
        if (Choice>=0 && Choice<4 && Choice!=P->Seat)
        {
            for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
                if (It->Seat==Choice) { P->NotifyPlayer(TEXT("Герой уже выбран")); return; }
            P->Seat=Choice;
            P->NotifyPlayer(TEXT(""));
            ResetVotes();
        }
        else if (A==E::Difficulty && Host) { West.Level=(West.Level+1)%4; ResetVotes(); }
        else if (A==E::Confirm && P->Seat>=0)
        {
            if (GetNetMode()==NM_Standalone) { P->Ready=true; StartWest(false); }
            else { P->Ready=!P->Ready; P->ForceNetUpdate(); }
        }
        else if (Host && (A==E::Latch || A==E::Load))
        {
            if (GetNetMode()==NM_Standalone && P->Seat>=0) P->Ready=true;
            StartWest(A==E::Load);
        }
        ForceNetUpdate();
        return;
    }
    if (P->Seat<0 || Waiting || Ticket!=Lease) return;
    const int Id=1<<P->Seat;
    const float T=Now();
    if (T<IntroEnd)
    {
        if (A==E::Latch)
        {
            Votes|=Id;
            if (Votes==West.Roster) IntroEnd=T;
            ForceNetUpdate();
        }
        return;
    }
    if (Locked(P)) return;
    if (A==E::Save || A==E::Load)
    {
        if (!Stable()) { P->NotifyPlayer(TEXT("Дождитесь окончания сцены и сбора группы")); return; }
        Act(P,A);
        return;
    }
    if (Operator==P)
    {
        if (A<=E::Knock) Act(P,A);
        return;
    }
    if (Choice>=0)
    {
        static const TCHAR* Gestures[]={TEXT("Стой"),TEXT("Иди"),TEXT("Жди"),TEXT("Помоги"),TEXT("Готов")};
        for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
            if (It->GetDistanceTo(P)<850 && P->GetController()->LineOfSightTo(*It))
                It->NotifyPlayer(P->Hero()+TEXT("    /    ")+Gestures[Choice]);
        return;
    }
    if (A==E::Use)
    {
        if (P->Charge>0) P->LightOn=!P->LightOn;
        else P->NotifyPlayer(TEXT("Батарейка разряжена"));
        return;
    }
    if (A==E::ReplaceCell)
    {
        if (West.Cell==P->Seat && P->Charge<West.Capacity())
        {
            West.Cell=4;
            P->Charge=West.Capacity();
            P->CellSeconds=0;
            P->NotifyPlayer(TEXT("Батарейка заменена"));
        }
        return;
    }
    if (A==E::Right)
    {
        switch (Site(P->GetActorLocation()))
        {
        case ESite::Pass: if (West.Rang && T-RingAt>=5) West.Pass|=Id; break;
        case ESite::Wall:
            if (West.Rang && !West.Knocked && !West.Sealed && T-RingAt>=5)
            {
                West.Knocked=true;
                MemoryAt=T;
                for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
                    if (It->Seat==0) It->Notes|=2;
            }
            break;
        case ESite::Studio:
            if (!West.Studio) { West.Studio=true; P->NotifyPlayer(TEXT("[За дверью слышно дыхание]")); }
            break;
        case ESite::Binder:
            P->Notes|=8;
            ReviewOrigin[P->Seat]=P->GetActorLocation();
            ReadingUntil=T+3;
            P->NotifyPlayer(TEXT("Подшивка    /    Пятнадцать лет добрых снов"));
            break;
        case ESite::Newspaper:
            ReadingUntil=T+3;
            West.Paper=FMath::Min(2,West.Paper+1);
            if (West.Paper==1) P->NotifyPlayer(TEXT("«Одна большая дружная семья»    /    А где остальные?"));
            if (West.Paper==2)
            {
                P->Notes|=1;
                P->NotifyPlayer(TEXT("Оборот газетной вырезки    /    J    Перечитать"));
            }
            break;
        case ESite::Cell:
            if (West.Cell==-1) { West.Cell=P->Seat; P->NotifyPlayer(TEXT("Батарейка в кармане")); }
            break;
        default: break;
        }
        ForceNetUpdate();
        A=E::Use;
    }
    else if (A!=E::Six && A!=E::Knock) return;
    if (!West.Glass || T<ReadyAt)
    {
        if (AtDesk(P)) P->NotifyPlayer(West.Glass ? TEXT("Крылов ещё говорит") : TEXT("Подойдите к стеклу аппаратной"));
        return;
    }
    Act(P,A);
}

void ADobroiPost::WestTick(float Dt)
{
    const float T=Now();
    if (HasAuthority() && West.Roster)
    {
        Waiting=Group(false)!=West.Roster;
        bool AllInside=true;
        for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
        {
            if (!It->GetController() || It->Seat<0) continue;
            const int Id=1<<It->Seat;
            const FVector X=It->GetActorLocation();
            if (X.X<670) AllInside=false;
            if (Waiting || T<IntroEnd) continue;
            if (!West.Rang && X.X>-245) { West.Rang=true; RingAt=T; }
            if ((West.Pass&Id) && X.X>644 && !(West.Entered&Id))
            {
                if (!West.Entered)
                {
                    FoyerAt=T;
                    Mark(TEXT("КС-02"));
                    UE_LOG(LogTemp,Display,TEXT("G2 KS-02 foyer"));
                }
                West.Entered|=Id;
            }
            if (!(West.Entered&Id)) continue;
            if (It->Seat==1 && !(It->Notes&4) && FVector::Dist2D(X,{2520,3850,0})<285)
            {
                It->Notes|=4;
                It->NotifyPlayer(TEXT("Елена    /    Я ведь сама это написала…"));
            }
            if (!West.Glass && T-FoyerAt>=24 && WestWing::Site(X)==WestWing::ESite::Glass)
            {
                GlassAt=T;
                Mark(TEXT("КС-03"));
                ReadyAt=T+32;
                West.Glass=true;
                Focus=It->Seat;
                UE_LOG(LogTemp,Display,TEXT("G2 KS-03 glass hero=%d"),Focus);
            }
        }
        if (AllInside && West.Entered==West.Roster) West.Sealed=true;
    }
    for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
        if (It->Seat>=0)
            It->GetCapsuleComponent()->IgnoreComponentWhenMoving(Barrier,!West.Sealed && (West.Pass&(1<<It->Seat))!=0);
    BarOffset=FMath::FInterpConstantTo(BarOffset,West.Pass && !West.Sealed ? 252.f : 0.f,Dt,310);
    Bars->SetRelativeLocation(FVector(600,3175-BarOffset,0));
    for (int I=0;I<SparePasses.Num();++I) SparePasses[I]->SetVisibility(!(West.Roster&(1<<I)));
    Cutout->SetVisibility(!West.Paper,true);
    DryCell->SetVisibility(West.Cell<0,true);
    StudioLamp->SetVisibility(West.Entered && T-FoyerAt>=19);
    WetPrint->SetVisibility(West.Studio);
    Recording->SetVisibility(West.Sealed);
    Engineer->SetRelativeLocation(FVector(4138,3091+FMath::Clamp((T-GlassAt-23)*42,0.f,160.f)*(West.Glass ? 1 : 0),0));
    const float Beat=West.Glass ? T-GlassAt : 0.f;
    FaceProfile->SetRelativeRotation(FRotator(0,FMath::Lerp(42.f,-6.f,FMath::Clamp((Beat-.4f)/2.f,0.f,1.f)),0));
    Handset->SetRelativeLocation(FVector(0,0,168-43*FMath::Clamp((Beat-8)/2,0.f,1.f)));
    Engineer->SetVisibility(!West.Glass || Beat<28,true);
}
