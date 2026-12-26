#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PostState.h"
#include "BDR90.generated.h"

class ADobroiPlayer;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

// Training copy of the six distinct cartridges. Even IDs are slugs, odd IDs are buckshot.
// An ID belongs to one chamber, the spent mask, or the shared reserve, exclusively.
USTRUCT()
struct FDoubleBarrel
{
    GENERATED_BODY()
    UPROPERTY() int32 Left=0;
    UPROPERTY() int32 Right=1;
    UPROPERTY() int32 Selected=0;
    UPROPERTY() int32 Kind=0;
    UPROPERTY() int32 Spent=0;
    UPROPERTY() bool Open=false;
    UPROPERTY() bool Aiming=false;

    int32& Slot() { return Selected ? Right : Left; }
    bool Available(int32 ID) const { return Left!=ID && Right!=ID && !(Spent & (1<<ID)); }
    int32 Count(int32 Type) const
    {
        int32 N=0;
        for (int32 ID=Type;ID<6;ID+=2) if (Available(ID)) ++N;
        return N;
    }
};

UCLASS()
class DOBROI_API ABDR90 : public AActor
{
    GENERATED_BODY()
public:
    ABDR90();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void Act(ADobroiPlayer* P,EPostAction A,int32 Ticket,FRotator Look);
    void Release(ADobroiPlayer* P);
    UPROPERTY(Replicated) TObjectPtr<ADobroiPlayer> Holder;
    UPROPERTY(Replicated) FDoubleBarrel Gun;
    UPROPERTY(Replicated) FVector Drop;
    UPROPERTY(Replicated) int32 Lease=0;
    UPROPERTY(Replicated) int32 Hits=0;
    float Aim=0;
    float HitTime=-1;
    bool CanPick(ADobroiPlayer* P) const;
private:
    struct FShot { FVector Origin,Pos,Velocity,Initial; double Age; };
    struct FPlate { USceneComponent* Mount; UStaticMeshComponent* Face; float Angle=0,Speed=0; };
    TArray<FShot> Flying;
    TArray<FPlate> Plates;
    TArray<UStaticMeshComponent*> Marks;
    UPROPERTY() TObjectPtr<USceneComponent> Frame;
    UPROPERTY() TObjectPtr<USceneComponent> Pivot;
    UPROPERTY() TObjectPtr<UPointLightComponent> Flash;
    UStaticMeshComponent* Shell[2][2]{};
    UStaticMeshComponent* Sight[2]{};
    UStaticMeshComponent* FireGlow=nullptr;
    UStaticMeshComponent* Trace=nullptr;
    UPROPERTY() TMap<uint64,TObjectPtr<UMaterialInstanceDynamic>> Finishes;
    UStaticMesh* Shapes[3]{};
    UMaterialInterface* Base=nullptr;
    int32 PartIndex=0;
    UStaticMeshComponent* Part(USceneComponent* Parent,int32 Form,FVector At,FVector Size,uint32 Color,
        FRotator Rotation=FRotator::ZeroRotator,float Glow=.05f,bool Solid=false);
    USceneComponent* Joint(USceneComponent* Parent,FVector At);
    void BuildGallery();
    void BuildGun();
    void Animate(float Dt);
    void Shoot(ADobroiPlayer* P,FRotator Look);
    void Fly(float Dt);
    UFUNCTION(NetMulticast,Reliable) void Blast(FVector_NetQuantize10 Start,FVector_NetQuantizeNormal Dir);
    UFUNCTION(NetMulticast,Reliable) void Impact(FVector_NetQuantize10 At,FVector_NetQuantizeNormal Normal,int32 Plate,bool Scatter);
    UFUNCTION(NetMulticast,Reliable) void Clean();
    float Hinge=0,Kick=0,Flare=0,NextAction=0;
    bool Assigned=false;
    int32 Launched=0,Stopped=0;
    double WorstDrop=0;
#if !UE_BUILD_SHIPPING
    void CheckRange();
    int32 Party=0,Step=0;
    float Due=0;
    bool Failed=false;
    FKey Up;
#endif
};
