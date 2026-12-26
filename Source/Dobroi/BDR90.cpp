#include "BDR90.h"
#include "DobroiPlayer.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"

ABDR90::ABDR90()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    bReplicates=true;
    bAlwaysRelevant=true;
    SetReplicateMovement(false);
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Gallery"));
    Drop=FVector(3550,3460,6);
}

void ABDR90::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABDR90,Holder);
    DOREPLIFETIME(ABDR90,Gun);
    DOREPLIFETIME(ABDR90,Lease);
    DOREPLIFETIME(ABDR90,Drop);
    DOREPLIFETIME(ABDR90,Hits);
}

void ABDR90::BeginPlay()
{
    Super::BeginPlay();
    BuildGallery();
    BuildGun();
#if !UE_BUILD_SHIPPING
    FString BindAddress;
    const TCHAR* Args=FCommandLine::Get();
    if (FParse::Param(Args,TEXT("unattended")) && FParse::Value(Args,TEXT("multihome="),BindAddress)
        && BindAddress==TEXT("127.0.0.1"))
        FParse::Value(Args,TEXT("RangeTest="),Party);
#endif
    UE_LOG(LogTemp,Display,TEXT("BDR90 ready"));
}

bool ABDR90::CanPick(ADobroiPlayer* P) const
{
    if (Holder || !P || FVector::Dist(P->GetActorLocation(),Drop)>215.) return false;
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(P);
    return !GetWorld()->LineTraceTestByChannel(P->GetActorLocation(),Drop,ECC_Visibility,Q);
}

void ABDR90::Release(ADobroiPlayer* P)
{
    if (!HasAuthority() || !P || Holder!=P) return;
    FVector At=P->GetActorLocation()+P->GetActorForwardVector()*48;
    Drop=FVector(FMath::Clamp(At.X,2980.,4120.),FMath::Clamp(At.Y,3360.,3700.),5);
    Holder=nullptr;
    Gun.Open=Gun.Aiming=false;
    ++Lease;
    ForceNetUpdate();
}

void ABDR90::Act(ADobroiPlayer* P,EPostAction A,int32 Ticket,FRotator Look)
{
    if (!HasAuthority() || !P || Ticket!=Lease) return;
    using E=EPostAction;
    const float Now=GetWorld()->GetTimeSeconds();
    if (A==E::Right && CanPick(P))
    {
        Holder=P;
        ++Lease;
        NextAction=Now+.28f;
        ForceNetUpdate();
        return;
    }
    if (Holder!=P) return;
    if (A==E::Layer) { Release(P); return; }
    if (A==E::Lower) { Gun.Aiming=false; ForceNetUpdate(); return; }
    if (Now<NextAction) return;
    P->NotifyPlayer(TEXT(""));
    if (A==E::NewSeries && Flying.IsEmpty())
    {
        Gun=FDoubleBarrel();
        Hits=0;
        ++Lease;
        Clean();
        NextAction=Now+.3f;
    }
    else if (A==E::Knock)
    {
        Gun.Open=!Gun.Open;
        Gun.Aiming=false;
        NextAction=Now+.38f;
    }
    else if (A==E::BarrelOne || A==E::BarrelTwo)
        Gun.Selected=A==E::BarrelTwo;
    else if (Gun.Open)
    {
        if (A==E::ZoomIn || A==E::ZoomOut) Gun.Kind^=1;
        if (A==E::Aim && Gun.Slot()!=INDEX_NONE)
        {
            Gun.Slot()=INDEX_NONE;
            NextAction=Now+.18f;
        }
        if (A==E::Fire)
        {
            if (Gun.Slot()!=INDEX_NONE) { P->NotifyPlayer(TEXT("Сначала выньте патрон правой кнопкой мыши")); return; }
            for (int32 ID=Gun.Kind;ID<6;ID+=2)
                if (Gun.Available(ID)) { Gun.Slot()=ID; break; }
            if (Gun.Slot()==INDEX_NONE) P->NotifyPlayer(TEXT("Таких патронов в запасе нет"));
            else NextAction=Now+.18f;
        }
    }
    else if (A==E::Aim) Gun.Aiming=true;
    else if (A==E::Fire)
    {
        if (Gun.Slot()==INDEX_NONE)
        {
            P->NotifyPlayer(Gun.Spent==63 ? TEXT("Патроны закончились   /   Backspace   новая серия") :
                TEXT("Ствол пуст   /   1 или 2   сменить ствол     R   открыть"));
            return;
        }
        Shoot(P,Look);
    }
    ForceNetUpdate();
}

void ABDR90::Shoot(ADobroiPlayer* P,FRotator Look)
{
    // The camera only identifies the point of aim. All hits come from swept projectiles.
    const FVector Eye=P->GetActorLocation()+FVector(0,0,68);
    Look.Roll=0;
    Look.Pitch=FMath::Clamp(Look.Pitch,-89.,89.);
    const FVector End=Eye+Look.Vector()*3500.;
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(P);
    FHitResult Pick;
    const bool ADS=Gun.Aiming;
    const FVector Muzzle=Eye+Look.RotateVector(FVector(94,(ADS ? 0. : 4.)+(Gun.Selected ? 1.55 : -1.55),ADS ? -2.4 : -6.));
    if (GetWorld()->SweepSingleByChannel(Pick,Eye,Muzzle,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(2.f),Query))
    {
        P->NotifyPlayer(TEXT("Перед стволом препятствие"));
        return;
    }
    const FVector Focus=GetWorld()->LineTraceSingleByChannel(Pick,Eye,End,ECC_Visibility,Query) ? Pick.ImpactPoint : End;
    if ((Focus-Eye).Size()<100.) { P->NotifyPlayer(TEXT("Слишком близко")); return; }
    const FVector Forward=(Focus-Muzzle).GetSafeNormal();
    const bool Buck=(Gun.Slot()%2)!=0;
    FRandomStream Scatter(119+Gun.Slot()*773+Lease);
    Gun.Spent|=1<<Gun.Slot();
    Gun.Slot()=INDEX_NONE;
    if ((Gun.Selected ? Gun.Left : Gun.Right)!=INDEX_NONE) Gun.Selected^=1;
    NextAction=GetWorld()->GetTimeSeconds()+.48f;
    const int32 Count=Buck ? 9 : 1;
    for (int32 I=0;I<Count;++I)
    {
        const FVector Dir=Buck ? Scatter.VRandCone(Forward,.048f) : Forward;
        const FVector V=Dir*(Buck ? 8500. : 11000.);
        Flying.Add({Muzzle,Muzzle,V,V,0.});
    }
    Launched+=Count;
    Blast(Muzzle,Forward);
}

void ABDR90::Fly(float Dt)
{
    const FVector Gravity(0,0,GetWorld()->GetGravityZ());
    FCollisionQueryParams Query;
    // No friendly fire in the training room.
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It) Query.AddIgnoredActor(*It);
    for (int32 I=Flying.Num()-1;I>=0;--I)
    {
        auto& S=Flying[I];
        const bool Buck=S.Initial.Size()<10000.;
        for (double Remaining=FMath::Min(Dt,.5f);Remaining>1.e-7;)
        {
            const double H=FMath::Min(Remaining,1./240.);
            Remaining-=H;
            const FVector To=S.Pos+S.Velocity*H+Gravity*(.5*H*H);
            FHitResult Hit;
            if (GetWorld()->SweepSingleByChannel(Hit,S.Pos,To,FQuat::Identity,ECC_Visibility,
                FCollisionShape::MakeSphere(Buck ? .42f : .78f),Query))
            {
                const int32 Plate=Plates.IndexOfByPredicate([&](const FPlate& Target){return Hit.GetComponent()==Target.Face;});
                if (Plate!=INDEX_NONE) ++Hits;
                WorstDrop=FMath::Max(WorstDrop,S.Origin.Z+S.Initial.Z*S.Age-S.Pos.Z);
                Impact(Hit.ImpactPoint,Hit.ImpactNormal,Plate,Buck);
                ++Stopped;
                Flying.RemoveAtSwap(I);
                break;
            }
            S.Pos=To;
            S.Velocity+=Gravity*H;
            S.Age+=H;
            if (S.Age>1.) { Flying.RemoveAtSwap(I); break; }
        }
    }
}

void ABDR90::Blast_Implementation(FVector_NetQuantize10 Start,FVector_NetQuantizeNormal Dir)
{
    Kick=1;
    Flare=.066f;
    Flash->SetWorldLocation(Start);
    FireGlow->SetWorldLocationAndRotation(Start+Dir*8,Dir.Rotation());
    Trace->SetWorldLocationAndRotation(Start+Dir*104,Dir.Rotation());
}

void ABDR90::Impact_Implementation(FVector_NetQuantize10 At,FVector_NetQuantizeNormal Normal,int32 Plate,bool Scatter)
{
    const bool OnPlate=Plates.IsValidIndex(Plate);
    if (OnPlate)
    {
        HitTime=GetWorld()->GetTimeSeconds();
        Plates[Plate].Speed+=Scatter ? 31.f : 184.f;
    }
    const double Width=Scatter ? 3.1 : 5.6;
    auto* Mark=Part(RootComponent,1,At+Normal*(OnPlate ? 1.2 : .4),FVector(Width,Width,.42),0x100e0d,
        FRotationMatrix::MakeFromZ(Normal).Rotator());
    if (OnPlate) Mark->AttachToComponent(Plates[Plate].Mount,FAttachmentTransformRules::KeepWorldTransform);
    Marks.Add(Mark);
}

void ABDR90::Clean_Implementation()
{
    for (auto* Dot:Marks) Dot->DestroyComponent();
    Marks.Reset();
    for (auto& T:Plates) T.Speed=T.Angle=0;
}

void ABDR90::Tick(float Dt)
{
    Super::Tick(Dt);
    if (HasAuthority())
    {
        if (!Assigned)
            for (TActorIterator<ADobroiPlayer> It(GetWorld());It;++It)
                if (It->Seat==0 && It->GetController()) { Holder=*It; Assigned=true; ++Lease; ForceNetUpdate(); break; }
        if (!Flying.IsEmpty()) Fly(Dt);
    }
    for (auto& T:Plates)
    {
        for (float Rem=FMath::Min(Dt,.25f); Rem>0;)
        {
            float H=FMath::Min(Rem,.008f);
            T.Speed+=(-39.f*T.Angle-3.15f*T.Speed)*H;
            T.Angle+=T.Speed*H;
            Rem-=H;
        }
        T.Mount->SetRelativeRotation(FRotator(0,0,T.Angle));
    }
    Animate(Dt);
#if !UE_BUILD_SHIPPING
    if (Party>0) CheckRange();
#endif
}
