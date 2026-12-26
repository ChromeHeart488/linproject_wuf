#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DobroiMode.generated.h"

UCLASS()
class DOBROI_API ADobroiMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADobroiMode();
    virtual void InitGame(const FString& Map, const FString& Options, FString& Error) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual FString InitNewPlayer(APlayerController* PC,const FUniqueNetIdRepl& NetId,const FString& Options,const FString& Portal) override;
    virtual void RestartPlayer(AController* Player) override;
    virtual void Logout(AController* Exiting) override;
    UPROPERTY(EditDefaultsOnly, Category="G1") TSubclassOf<class ADobroiPost> PostClass;
private:
    TMap<TWeakObjectPtr<AController>,int32> Guests;
    UPROPERTY() TObjectPtr<ADobroiPost> Post;
    UPROPERTY() TArray<TObjectPtr<AActor>> Starts;
};
