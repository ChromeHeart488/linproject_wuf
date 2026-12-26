#include "DobroiMode.h"
#include "DobroiPost.h"
#include "BDR90.h"
#include "DobroiPlayer.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

ADobroiMode::ADobroiMode()
{
    DefaultPawnClass = ADobroiPlayer::StaticClass();
    HUDClass = ADobroiHud::StaticClass();
    PostClass = ADobroiPost::StaticClass();
}

void ADobroiMode::InitGame(const FString& Map, const FString& Options, FString& Error)
{
    Super::InitGame(Map,Options,Error);
    if (FParse::Param(FCommandLine::Get(),TEXT("Range")))
        GetWorld()->SpawnActor<ABDR90>();
    else
        Post = GetWorld()->SpawnActor<ADobroiPost>(PostClass,FVector::ZeroVector,FRotator::ZeroRotator);
    const TCHAR* Args=FCommandLine::Get();
    int32 TestSize=0;
    if (Post && !FParse::Param(Args,TEXT("PostOnly")) && !FParse::Param(Args,TEXT("G1Walk")) &&
        !FParse::Value(Args,TEXT("G1Test="),TestSize) && !FParse::Value(Args,TEXT("G1Handoff="),TestSize))
    {
        Post->bWest=true;
        for (float X : {-180.f,-330.f,-480.f,-630.f})
            Starts.Add(GetWorld()->SpawnActor<APlayerStart>(FVector(X,2990,95),FRotator::ZeroRotator));
        return;
    }
    for (float X : {3550.f,3400.f,3700.f,3850.f})
    {
        Starts.Add(GetWorld()->SpawnActor<APlayerStart>(FVector(X,3540,95),FRotator(0,-90,0)));
    }
}

AActor* ADobroiMode::ChoosePlayerStart_Implementation(AController* Player)
{
    for (AActor* Start : Starts)
    {
        if (!Start) continue;
        bool bFree = true;
        for (TActorIterator<ADobroiPlayer> It(GetWorld()); It; ++It)
            if (It->GetDistanceTo(Start)<100) bFree=false;
        if (bFree) return Start;
    }
    return Super::ChoosePlayerStart_Implementation(Player);
}

FString ADobroiMode::InitNewPlayer(APlayerController* PC,const FUniqueNetIdRepl& NetId,const FString& Options,const FString& Portal)
{
    if (!Post || !Post->bWest) return Super::InitNewPlayer(PC,NetId,Options,Portal);
    // Local split processes use a stable guest number from their respective launchers.
    const int32 Slot=PC->IsLocalController() ? 0 : UGameplayStatics::GetIntOption(Options,TEXT("Guest"),-1);
    if (Slot<0 || Slot>3 || (!PC->IsLocalController() && Slot==0) || Guests.FindKey(Slot) ||
        (Post->West.Roster && Post->Profiles[Slot]<0))
        return TEXT("Это место недоступно. Для возврата используйте прежний номер участника.");
    FString Result=Super::InitNewPlayer(PC,NetId,Options,Portal);
    if (Result.IsEmpty()) Guests.Add(PC,Slot);
    return Result;
}

void ADobroiMode::RestartPlayer(AController* Player)
{
    Super::RestartPlayer(Player);
    if (Post && Post->bWest && Player && Guests.Contains(Player))
        if (auto* P=Cast<ADobroiPlayer>(Player->GetPawn())) Post->JoinWest(P,Guests[Player]);
}

void ADobroiMode::Logout(AController* Exiting)
{
    Guests.Remove(Exiting);
    if (Post && Exiting) { Post->LeaveWest(Exiting->GetPawn()); Post->Release(Exiting->GetPawn()); }
    if (!Post && Exiting)
        for (TActorIterator<ABDR90> It(GetWorld()); It; ++It)
            It->Release(Cast<ADobroiPlayer>(Exiting->GetPawn()));
    Super::Logout(Exiting);
}
