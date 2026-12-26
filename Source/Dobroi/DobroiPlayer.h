#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "PostState.h"
#include "DobroiPlayer.generated.h"

UCLASS()
class DOBROI_API ADobroiPlayer : public ACharacter
{
    GENERATED_BODY()
public:
    ADobroiPlayer();
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Props) const override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& Out) override;
    UPROPERTY(Replicated) int32 Seat = INDEX_NONE;
    FString Hero() const;
    UPROPERTY(Replicated) bool Ready=false;
    UPROPERTY(Replicated) bool LightOn=false;
    UPROPERTY(Replicated) int32 Notes=0;
    UPROPERTY(Replicated) int32 Charge=0;
    int32 Guest=-1;
    int32 Panel=0;
    int32 Detail=0;
    float DetailAt=-100;
    bool Reading=false;
    bool ReportedReading=false;
    UFUNCTION(Server,Reliable) void ReadPanel(bool Open);
    UFUNCTION(Client,Reliable) void ShowDetail(int32 Kind,float When);
    float CellSeconds=0;
    UPROPERTY() TObjectPtr<class USpotLightComponent> Beam;
    bool Frozen() const;
    class ADobroiPost* Post() const;
    class ABDR90* Range() const;
    UFUNCTION(Server,Reliable) void RangeInput(EPostAction A,int32 Sequence,int32 Lease,FRotator Look);
    void Send(EPostAction A);
    UFUNCTION(Server,Reliable) void Request(EPostAction A, int32 Sequence, int32 Lease);
    UFUNCTION(Client,Reliable) void NotifyPlayer(const FString& Line);
    FString Message;
    float MessageUntil = 0;
private:
    void Forward(float V);
    void Strafe(float V);
    void Turn(float V);
    void Look(float V);
    void HoldLeft();
    void HoldRight();
    void StopLeft();
    void StopRight();
    float Lean = 0;
    int32 Held = 0;
    float Repeat = 0;
    int32 NextSequence = 0;
    int32 Received = 0;
    mutable TWeakObjectPtr<ABDR90> RangeActor;
    mutable TWeakObjectPtr<ADobroiPost> Console;
};

UCLASS()
class ADobroiHud : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    bool DrawWest(ADobroiPlayer* Player,ADobroiPost* Post);
};
