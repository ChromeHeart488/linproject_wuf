#include "DobroiPlayer.h"
#include "DobroiPost.h"
#include "BDR90.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ADobroiPlayer::ADobroiPlayer()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    GetCapsuleComponent()->InitCapsuleSize(34,88);
    GetCharacterMovement()->MaxWalkSpeed = 265;
    GetCharacterMovement()->MaxStepHeight = 28;
    auto* View = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    View->SetupAttachment(GetCapsuleComponent());
    View->SetRelativeLocation(FVector(0,0,68));
    View->bUsePawnControlRotation = true;
    View->FieldOfView = 82;
    Beam=CreateDefaultSubobject<USpotLightComponent>(TEXT("ChestLight"));
    Beam->SetupAttachment(GetCapsuleComponent());
    Beam->SetRelativeLocation(FVector(36,0,47));
    Beam->SetIntensity(5500);
    Beam->SetLightColor(FLinearColor(1,.92f,.73f));
    Beam->SetAttenuationRadius(1350);
    Beam->SetInnerConeAngle(10);
    Beam->SetOuterConeAngle(27);
    Beam->SetCastShadows(false);
    Beam->SetVisibility(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    for (int32 I=0; I<2; ++I)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(I ? TEXT("Head") : TEXT("Coat"));
        Part->SetupAttachment(GetCapsuleComponent());
        Part->SetStaticMesh(Sphere.Object);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetOwnerNoSee(true);
        Part->SetRelativeScale3D(I ? FVector(.28) : FVector(.44,.58,1.43));
        Part->SetRelativeLocation(FVector(0,0,I ? 67 : -15));
    }
}

void ADobroiPlayer::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority() || (Post() && Post()->bWest)) return;
    uint8 Used=0;
    for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
        if (*It!=this && It->Seat>=0 && It->Seat<4) Used |= 1<<It->Seat;
    for (int I=0; I<4; ++I) if (!(Used&(1<<I))) { Seat=I; break; }
}

FString ADobroiPlayer::Hero() const
{
    static const TCHAR* Names[]={TEXT("Виктор"),TEXT("Елена"),TEXT("Алексей"),TEXT("Ирина")};
    return Seat>=0 && Seat<4 ? Names[Seat] : TEXT("Игрок");
}

void ADobroiPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADobroiPlayer,Seat);
    DOREPLIFETIME(ADobroiPlayer,Ready);
    DOREPLIFETIME(ADobroiPlayer,LightOn);
    DOREPLIFETIME_CONDITION(ADobroiPlayer,Notes,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ADobroiPlayer,Charge,COND_OwnerOnly);
}

void ADobroiPlayer::CalcCamera(float DeltaTime,FMinimalViewInfo& Out)
{
    Super::CalcCamera(DeltaTime,Out);
    if (auto* R=Range())
    {
        if (R->Holder==this) Out.FOV-=R->Aim*20.f;
        return;
    }
    if (auto* W=Post(); W && W->bWest)
    {
        if (!W->West.Roster)
        {
            Out.Location=FVector(-474,3230,159);
            Out.Rotation=FRotator(-2,-33,0);
            return;
        }
        if (Seat==W->Focus && W->Now()-W->GlassAt<8)
        {
            Out.Location=FVector(3890,3058,171);
            Out.Rotation=(FVector(4130,3086,166)-Out.Location).Rotation();
            Out.FOV=37;
            return;
        }
    }
    const bool bUsing=Post() && Post()->Operator==this;
    Lean=FMath::FInterpConstantTo(Lean,bUsing ? 1.f : 0.f,DeltaTime,3.2f);
    if (Lean<=0) return;
    const float Ease=Lean*Lean*(3-2*Lean);
    Out.Location=FMath::Lerp(Out.Location,FVector(3551,3530,168),Ease);
    Out.Rotation=FMath::Lerp(Out.Rotation,FRotator(-11,-90,0),Ease);
    Out.FOV=FMath::Lerp(Out.FOV,74.f,Ease);
}

ADobroiPost* ADobroiPlayer::Post() const
{
    if (RangeActor.IsValid()) return nullptr;
    if (!Console.IsValid())
        for (TActorIterator<ADobroiPost> It(GetWorld()); It; ++It) { Console = *It; break; }
    return Console.Get();
}

ABDR90* ADobroiPlayer::Range() const
{
    if (Console.IsValid()) return nullptr;
    if (!RangeActor.IsValid())
        for (TActorIterator<ABDR90> It(GetWorld()); It; ++It) { RangeActor=*It; break; }
    return RangeActor.Get();
}

void ADobroiPlayer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis("Forward",this,&ADobroiPlayer::Forward);
    Input->BindAxis("Strafe",this,&ADobroiPlayer::Strafe);
    Input->BindAxis("Yaw",this,&ADobroiPlayer::Turn);
    Input->BindAxis("Pitch",this,&ADobroiPlayer::Look);
    Input->BindAction("Left",IE_Pressed,this,&ADobroiPlayer::HoldLeft);
    Input->BindAction("Right",IE_Pressed,this,&ADobroiPlayer::HoldRight);
    Input->BindAction("Left",IE_Released,this,&ADobroiPlayer::StopLeft);
    Input->BindAction("Right",IE_Released,this,&ADobroiPlayer::StopRight);
    auto Bind = [this, Input](FName Name,EPostAction Action,EInputEvent Event=IE_Pressed)
    {
        FInputActionBinding B(Name,Event);
        B.ActionDelegate.GetDelegateForManualSet().BindUObject(this,&ADobroiPlayer::Send,Action);
        Input->AddActionBinding(B);
    };
    Bind("Three",EPostAction::Three);
    Bind("Four",EPostAction::Four);
    Bind("Five",EPostAction::Five);
    Bind("Confirm",EPostAction::Confirm);
    Bind("Difficulty",EPostAction::Difficulty);
    Bind("Pockets",EPostAction::Pockets);
    Bind("Journal",EPostAction::Journal);
    Bind("ReplaceCell",EPostAction::ReplaceCell);
    Bind("Radio",EPostAction::Radio);
    Bind("Cancel",EPostAction::Cancel);
    Bind("Fire",EPostAction::Fire);
    Bind("Aim",EPostAction::Aim);
    Bind("Aim",EPostAction::Lower,IE_Released);
    Bind("BarrelOne",EPostAction::BarrelOne);
    Bind("BarrelTwo",EPostAction::BarrelTwo);
    Bind("NewSeries",EPostAction::NewSeries);
    Bind("Use",EPostAction::Use);
    Bind("SelectSix",EPostAction::Six);
    Bind("In",EPostAction::ZoomIn);
    Bind("Out",EPostAction::ZoomOut);
    Bind("Latch",EPostAction::Latch);
    Bind("Layer",EPostAction::Layer);
    Bind("Knock",EPostAction::Knock);
    Bind("SavePoint",EPostAction::Save);
    Bind("LoadPoint",EPostAction::Load);
}

bool ADobroiPlayer::Frozen() const
{
    return Post() && Post()->bWest && Post()->Locked(this);
}
void ADobroiPlayer::Forward(float V)
{
    if (V && !Frozen() && (!Post() || Post()->Operator!=this)) AddMovementInput(GetActorForwardVector(),V);
}
void ADobroiPlayer::Strafe(float V)
{
    if (V && !Frozen() && (!Post() || Post()->Operator!=this)) AddMovementInput(GetActorRightVector(),V);
}
void ADobroiPlayer::Turn(float V) { if (V && !Frozen() && (!Post() || Post()->Operator!=this)) AddControllerYawInput(V); }
void ADobroiPlayer::Look(float V) { if (V && !Frozen() && (!Post() || Post()->Operator!=this)) AddControllerPitchInput(V); }
void ADobroiPlayer::HoldLeft() { Held=-1; Repeat=.32f; Send(EPostAction::Left); }
void ADobroiPlayer::HoldRight() { Held=1; Repeat=.32f; Send(EPostAction::Right); }
void ADobroiPlayer::StopLeft() { if (Held<0) Held=0; }
void ADobroiPlayer::StopRight() { if (Held>0) Held=0; }

void ADobroiPlayer::ShowDetail_Implementation(int32 Kind,float When)
{
    Detail=Kind;
    DetailAt=When;
}

void ADobroiPlayer::ReadPanel_Implementation(bool Open)
{
    Reading=Open;
}

void ADobroiPlayer::Tick(float Delta)
{
    Super::Tick(Delta);
    if (Post() && Post()->bWest)
    {
        GetCharacterMovement()->MaxWalkSpeed=Frozen() ? 0.f : Panel ? 98.f : 265.f;
        if (Post()->Waiting || !Post()->West.Roster) Panel=0;
        if (IsLocallyControlled() && ReportedReading!=(Panel!=0))
        {
            ReportedReading=Panel!=0;
            ReadPanel(ReportedReading);
        }
        Beam->SetVisibility(LightOn);
        if (LightOn)
        {
            Beam->SetWorldRotation(GetBaseAimRotation());
            if (HasAuthority() && !Post()->Waiting)
            {
                CellSeconds+=Delta;
                if (CellSeconds>=1)
                {
                    const int32 Spend=FMath::FloorToInt(CellSeconds);
                    Charge=FMath::Max(0,Charge-Spend);
                    CellSeconds-=Spend;
                    if (Charge==0) LightOn=false;
                }
            }
        }
    }
    if (Held && (!Post() || Post()->Operator!=this)) Held=0;
    if (Held && IsLocallyControlled() && (Repeat-=Delta)<=0)
    {
        Repeat=.095f;
        Send(Held<0 ? EPostAction::Left : EPostAction::Right);
    }
}

void ADobroiPlayer::Send(EPostAction A)
{
    if (auto* R=Range())
    {
        RangeInput(A,++NextSequence,R->Lease,GetControlRotation());
        return;
    }
    if (auto* W=Post(); W && W->bWest)
    {
        using E=EPostAction;
        if (A==E::Cancel) { Panel=0; return; }
        if (!Frozen() && W->Operator!=this)
        {
            if (A==E::Pockets || A==E::Journal || A==E::Left)
            {
                const int N=A==E::Pockets ? 1 : A==E::Journal ? 2 : 3;
                Panel=Panel==N ? 0 : N;
                Held=0;
                return;
            }
            if (A==E::Radio) { NotifyPlayer(TEXT("Голосовая связь недоступна")); return; }
            if (Panel)
            {
                if (Panel==3 && A>=E::BarrelOne && A<=E::Five && A!=E::NewSeries)
                    Request(A,++NextSequence,W->Lease);
                if (Panel==1 && A==E::ReplaceCell) Request(A,++NextSequence,W->Lease);
                Panel=0;
                return;
            }
        }
        Request(A,++NextSequence,W->Lease);
        return;
    }
    if (A>EPostAction::Load) return;
    if (A!=EPostAction::Use && A!=EPostAction::Save && A!=EPostAction::Load &&
        A!=EPostAction::Knock && A!=EPostAction::Six && (!Post() || Post()->Operator!=this)) return;
    if (Post()) Request(A,++NextSequence,Post()->Lease);
}
void ADobroiPlayer::RangeInput_Implementation(EPostAction A,int32 Sequence,int32 Lease,FRotator Look)
{
    if (!Controller || Sequence<=Received || Look.ContainsNaN() || !Range()) return;
    Received=Sequence;
    Range()->Act(this,A,Lease,Look.GetNormalized());
}
void ADobroiPlayer::Request_Implementation(EPostAction A,int32 Sequence,int32 Lease)
{
    if (Controller && Sequence>Received && Post() && Post()->bWest)
    {
        Received=Sequence;
        Post()->WestAction(this,A,Lease);
        return;
    }
    if (A>EPostAction::Load || Sequence<=Received || !Controller || !Post()) return;
    Received=Sequence;
    if (A!=EPostAction::Save && A!=EPostAction::Load && A!=EPostAction::Knock &&
        !Post()->AtDoor(this) && Lease!=Post()->Lease)
    {
        NotifyPlayer(TEXT("Оператор сменился"));
        return;
    }
    Post()->Act(this,A);
}
void ADobroiPlayer::NotifyPlayer_Implementation(const FString& Line)
{
    Message=Line;
    MessageUntil=Line.IsEmpty() ? 0 : GetWorld()->GetTimeSeconds()+3;
}
void ADobroiPlayer::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority() && Console.IsValid()) { Console->LeaveWest(this); Console->Release(this); }
    if (HasAuthority() && RangeActor.IsValid()) RangeActor->Release(this);
    Super::EndPlay(Reason);
}
