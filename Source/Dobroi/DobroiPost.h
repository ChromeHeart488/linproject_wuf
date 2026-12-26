#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PostState.h"
#include "DobroiPost.generated.h"

UCLASS(Blueprintable)
class DOBROI_API ADobroiPost : public AActor
{
    GENERATED_BODY()
public:
    ADobroiPost();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(ReplicatedUsing=Refresh, BlueprintReadOnly, Category="G1") FPostState State;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="G1") TObjectPtr<class ADobroiPlayer> Operator;
    UPROPERTY(Replicated) int32 Lease = 0;
    UPROPERTY(Replicated) float OpenAt = -100;
    UPROPERTY(Replicated) float ReadyAt = 0;
    UPROPERTY(Replicated) float ArchiveAt = -100;
    UPROPERTY(Replicated) float LayerAt = -100;
    UPROPERTY(EditDefaultsOnly, Category="G1") FLinearColor WallPaint = FLinearColor(.50f,.45f,.31f);
    UPROPERTY(EditDefaultsOnly, Category="G1") FLinearColor LowerPaint = FLinearColor(.06f,.22f,.20f);
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> Signal;
    UFUNCTION(BlueprintImplementableEvent, Category="G1") void OnPostChanged(const FPostState& Current);
    UPROPERTY(Replicated) bool bWest=false;
    UPROPERTY(Replicated) FWestState West;
    UPROPERTY(Replicated) float IntroEnd=0;
    UPROPERTY(Replicated) float FoyerAt=-100;
    UPROPERTY(Replicated) float GlassAt=-100;
    UPROPERTY(Replicated) float RingAt=-100;
    UPROPERTY(Replicated) float MemoryAt=-100;
    UPROPERTY(Replicated) int32 Focus=-1;
    UPROPERTY(Replicated) int32 Votes=0;
    UPROPERTY(Replicated) bool Waiting=false;
    void JoinWest(ADobroiPlayer* Player,int32 Guest);
    void ResetVotes();
    bool Locked(const ADobroiPlayer* Player) const;
    void WestAction(ADobroiPlayer* Player,EPostAction Action,int32 Ticket);
    FString Context(const ADobroiPlayer* Player) const;
    TArray<int32> Profiles={-1,-1,-1,-1};
    void LeaveWest(APawn* Player);
    void Act(ADobroiPlayer* Player, EPostAction Action);
    void Release(APawn* Player);
    bool AtDesk(const APawn* Player) const;
    bool AtDoor(const APawn* Player) const;
    bool Occupied() const;
    bool NeedsRoute() const;
    bool IsWriting() const { return PendingSave!=nullptr; }
    bool InArchive() const { return State.bArchive && State.bLayer && !State.bOpen && Now()>=ArchiveAt && Now()-ArchiveAt<35; }
    float ChapterUntil=0;
    float Now() const;
    bool Store(bool bLoad,bool bChapter=false);
    UFUNCTION(NetMulticast,Reliable) void Chapter();
    UFUNCTION() void Refresh();
    UFUNCTION(NetMulticast,Reliable) void Announce(const FString& Line);
    FString Notice;
    float NoticeUntil = 0;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Plaster;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Door;
private:
    void BuildRoom();
    void BuildWest();
    void WestTick(float Dt);
    void PrepareDirector();
    void Direct(float Dt);
    void Mark(FName Id);
    void EndDetail();
    bool TryDetail(int Index,ADobroiPlayer* Player,int Draw);
    FChapterEvents Events;
    TSet<FName> Registry;
    int Chance[4]{},EventDuration[4]{},EnteredSite[4]{};
    float DetailUntil=0,ReadingUntil=0;
    FVector ReviewOrigin[4]{};
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Water;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shadows;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Palm;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PageCorner;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Thumb;
    int32 Group(bool RequireReady) const;
    void StartWest(bool Load);
    bool Stable() const;
    void PlaceWest(ADobroiPlayer* Player,int32 Zone);
    int32 ZoneFor(ADobroiPlayer* Player) const;
    int32 PrivateNotes[4]{};
    int32 Charges[4]{};
    int32 SafeZone[4]{};
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Barrier;
    UPROPERTY() TObjectPtr<USceneComponent> Bars;
    UPROPERTY() TObjectPtr<USceneComponent> Cutout;
    UPROPERTY() TObjectPtr<USceneComponent> Engineer;
    UPROPERTY() TObjectPtr<USceneComponent> Handset;
    UPROPERTY() TObjectPtr<USceneComponent> FaceProfile;
    UPROPERTY() TObjectPtr<USceneComponent> DryCell;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Recording;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> WetPrint;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> StudioLamp;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SparePasses;
    float BarOffset=0;
#if !UE_BUILD_SHIPPING
    int32 WestParty=0, WestStep=0, WestHero=0;
    float WestDue=0, WestStart=0;
    bool WestError=false;
    FKey WestUp;
    void CheckWest(float Delta);
#endif
    void SetOperator(ADobroiPlayer* Next);
    void SaveFinished(const FString& Slot,int32 User,bool bOK);
    UPROPERTY() TObjectPtr<UPostSave> PendingSave;
    FGuid CampaignId;
    uint8 InitialRoster=0;
    bool bQueueChapter=false;
    bool bPendingChapter=false;
    bool bLastWriteOK=false;
    FString LastSlot;
    UFUNCTION(NetMulticast,Unreliable) void Rebound();
    void Animate(float Delta);
#if !UE_BUILD_SHIPPING
    bool bWalk=false;
    bool bRecording=false;
    bool bWalkFailed=false;
    bool bWalkSave=false;
    int32 WalkStep=0;
    int32 FrameNumber=0;
    float NextAction=0;
    float NextCapture=0;
    float WalkStart=0;
    FKey PendingRelease;
    void Walk(float Delta);
    void RecordFrame(int32 Width,int32 Height,const TArray<FColor>& Pixels);
#endif
    UPROPERTY() TObjectPtr<class UPointLightComponent> FloorLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> ConsoleLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> HallLight;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Thread;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Shade;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> OpenBlock;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Selector;
    UPROPERTY() TObjectPtr<UMaterialInterface> DarkGlass;
    UPROPERTY() TObjectPtr<class UAudioComponent> Music;
    TArray<uint8> MusicBytes;
    void SetupSound();
    void ArchiveSound(float Age,bool bPlaying);
    UAudioComponent* PlayPCM(const uint8* Bytes,int32 Count,float Gain,FVector At) const;
    void Effect(const FName Kind,FVector At,float Gain=1.f) const;
    FPostState Previous;
    bool bInitialized=false;
    float VisualAngle=-11,VisualScale=9,VisualStop=0,VisualKey=0,PressAt=-100;
    float LastLayer=-100;
    int32 BeatCount=0;
    bool bSimulateWriteFailure=false;
    bool bSilentRestore=false;
    void UpdateScene(float Delta);

    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> Camera;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Glass;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Dial;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lever;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Key;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Latch;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lamp;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Fingers;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Frame;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CRT;
    float CaptureDelay = 0;
    float LastArchiveAge = -1;
    bool bChair = false;
#if !UE_BUILD_SHIPPING
    void CheckPrototype();
    void CheckHandoff();
    int32 HandoffParty=0;

    int32 TestParty = 0;
    int32 TestStep = 0;
    float TestNext = 0;
    bool bTestError = false;
#endif
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Details;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Paper;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Trim;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Slit;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> ArchiveSign;
    TSet<TWeakObjectPtr<APawn>> Approaching;
};
