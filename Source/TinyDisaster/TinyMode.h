#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/DataAsset.h"
#include "TinyMode.generated.h"

USTRUCT(BlueprintType)
struct FLooseItem
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) FString Model;
    UPROPERTY(EditAnywhere) FString Label;
    UPROPERTY(EditAnywhere) FVector Center = FVector::ZeroVector;
    UPROPERTY(EditAnywhere) float Heading = 0;
    UPROPERTY(EditAnywhere) float Mass = 1;
};

UCLASS(BlueprintType)
class TINYDISASTER_API UTinyLayout : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadOnly) TArray<FLooseItem> Items;
};

UCLASS()
class TINYDISASTER_API ATinyState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool bLobby = false;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class TINYDISASTER_API ATinyMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATinyMode();
    virtual void InitGameState() override;
    virtual void PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual void BeginPlay() override;
    void Launch();
    bool IsTitle() const;
private:
    TMap<TWeakObjectPtr<AController>,int32> Seats;
};
