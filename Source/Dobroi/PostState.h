#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PostState.generated.h"

UENUM(BlueprintType)
enum class EPostAction : uint8
{
    Use, Six, Left, Right, ZoomIn, ZoomOut, Latch, Layer, Knock, Save, Load,
    Fire, Aim, Lower, BarrelOne, BarrelTwo, NewSeries,
    Three, Four, Five, Confirm, Difficulty, Pockets, Journal, ReplaceCell, Radio, Cancel
};

// All distances are centimetres. Screen coordinates are measured in image heights.
namespace Post06
{
    inline const FVector Desk(3550,3360,100);
    inline const FVector Threshold(3550,2400,100);
    constexpr float Depth = 940.f;
    constexpr float CameraHeight = 150.f;
    constexpr float HalfWidth = 284.f;
    constexpr float Aspect = 4.f/3.f;
    constexpr float Tolerance = .02f;
    inline FVector2D Mark(int32 Index)
    {
        return Index == 0 ? FVector2D(0,-32) : FVector2D(Index == 1 ? -120 : 120,60);
    }
    inline FVector2D Project(int32 Index, int32 Angle, int32 Scale)
    {
        const FVector2D P = Mark(Index);
        const double Radians = FMath::DegreesToRadians(Angle * .25);
        const double C = FMath::Cos(Radians), S = FMath::Sin(Radians);
        const double W = Depth * C + P.X * S;
        return FVector2D(P.X * C - Depth * S,-P.Y) *
            (Depth / W * (1.0 + Scale * .025) * Aspect / (2 * HalfWidth));
    }
}

USTRUCT(BlueprintType)
struct FPostState
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 Angle = -11;
    UPROPERTY(BlueprintReadOnly) int32 Scale = 9;
    UPROPERTY(BlueprintReadOnly) bool bSix = false;
    UPROPERTY(BlueprintReadOnly) bool bLatched = false;
    UPROPERTY(BlueprintReadOnly) bool bLayer = false;
    UPROPERTY(BlueprintReadOnly) bool bOpen = false;
    UPROPERTY(BlueprintReadOnly) bool bPending = false;
    UPROPERTY(BlueprintReadOnly) bool bArchive = false;
    UPROPERTY(BlueprintReadOnly) bool bReplied = false;
    UPROPERTY(BlueprintReadOnly) bool bComplete = false;
    UPROPERTY(BlueprintReadOnly) int32 Mistakes = 0;
    UPROPERTY(BlueprintReadOnly) int32 Touches = 0;
    UPROPERTY(BlueprintReadOnly) bool bHint = false;

    uint8 Mask() const
    {
        uint8 M = 0;
        if (bSix)
            for (int32 I=0; I<3; ++I)
                if (FVector2D::Distance(Post06::Project(I,Angle,Scale), Post06::Project(I,0,0)) <= Post06::Tolerance)
                    M |= 1 << I;
        return M;
    }
    void Adjust(EPostAction A)
    {
        if (!bSix || bLatched || bLayer) return;
        if (A==EPostAction::Left || A==EPostAction::Right)
        {
            bHint = Mistakes >= 3;
            Angle = FMath::Clamp(Angle + (A==EPostAction::Left ? -1 : 1), -24, 24);
        }
        if (A==EPostAction::ZoomIn || A==EPostAction::ZoomOut)
            Scale = FMath::Clamp(Scale + (A==EPostAction::ZoomIn ? 1 : -1), -12, 14);
    }
    void Stop()
    {
        if (!bLayer && Mask()==7) bLatched = !bLatched;
    }
    void Toggle(bool bOccupied)
    {
        if (!bSix || bPending) return;
        if (Mask()!=7) { Mistakes = FMath::Min(3,Mistakes+1); return; }
        if (!bLatched) return;
        if (bLayer && bOccupied) { bPending = true; return; }
        bLayer = !bLayer;
        bOpen = false;
    }
    void CheckThreshold(bool bOccupied)
    {
        if (bPending && !bOccupied) bPending = bOpen = bLayer = false;
    }
    bool Approach()
    {
        if (!bLatched || !bLayer || bArchive) return false;
        bArchive = true;
        return true;
    }
    bool IsValidState() const
    {
        return Angle>=-24 && Angle<=24 && Scale>=-12 && Scale<=14 &&
            Mistakes>=0 && Mistakes<=3 && Touches>=0 && Touches<=2 && (!bHint || Mistakes==3) &&
            (!bLatched || Mask()==7) && (!bLayer || bLatched) &&
            (!bOpen || (bLayer && bArchive)) && (!bPending || bLayer) &&
            (!bReplied || bArchive) && (!bComplete || bArchive);
    }
};

// Shared, observable state only. A bit refers to the hero, never to connection order.
USTRUCT()
struct FWestState
{
    GENERATED_BODY()
    UPROPERTY() int32 Roster=0;
    UPROPERTY() int32 Level=1;
    UPROPERTY() int32 Pass=0;
    UPROPERTY() int32 Entered=0;
    UPROPERTY() bool Sealed=false;
    UPROPERTY() bool Rang=false;
    UPROPERTY() bool Knocked=false;
    UPROPERTY() bool Studio=false;
    UPROPERTY() bool Glass=false;
    UPROPERTY() int32 Paper=0;
    UPROPERTY() int32 Cell=-1; // -1 drawer, 0..3 carried, 4 consumed
    int32 Capacity() const
    {
        const int Seconds[]={2100,1500,1080,720};
        return Seconds[FMath::Clamp(Level,0,3)];
    }
};

USTRUCT()
struct FChapterEvents
{
    GENERATED_BODY()
    UPROPERTY() int32 Tried=0;
    UPROPERTY() int32 Played=0;
    UPROPERTY() int32 Viewer=-1;
    UPROPERTY() int32 Table=0;
    UPROPERTY() float Quiet=90.f;
    UPROPERTY() TArray<FName> Fired;
};

UCLASS()
class UPostSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() FPostState State;
    UPROPERTY() int32 Generation = 0;
    UPROPERTY() int32 Format = 1;
    UPROPERTY() int32 Party = 0;
    // Format defaults to 1 because the previous SaveGame omitted that default.
    UPROPERTY() FString ContentRevision;
    UPROPERTY() FGuid CampaignId;
    UPROPERTY() FName CheckpointId;
    UPROPERTY() int64 TimeUTC = 0;
    UPROPERTY() uint8 InitialRoster = 0;
    UPROPERTY() uint8 Roster = 0;
    UPROPERTY() uint8 Beyond = 0;
    UPROPERTY() FWestState West;
    UPROPERTY() FChapterEvents Events;
    UPROPERTY() TArray<int32> Guests;
    UPROPERTY() TArray<int32> Notes;
    UPROPERTY() TArray<int32> Energy;
    UPROPERTY() TArray<int32> Zones;
    UPROPERTY() uint32 Integrity = 0;
    uint32 Digest() const;
    bool ValidFor(uint8 Heroes, int32 Size) const;
};
