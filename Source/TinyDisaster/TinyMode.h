#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/DataAsset.h"
#include "GameFramework/SaveGame.h"
#include "TinyMode.generated.h"

class ATinyCharacter;
class ATinyItem;

UCLASS()
class TINYDISASTER_API UExpeditionProfile : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 Crumbs=0;
    UPROPERTY(SaveGame) int32 Scrap=0;
    UPROPERTY(SaveGame) int32 Experience=0;
    UPROPERTY(SaveGame) int32 Completed=0;
    UPROPERTY(SaveGame) int32 BestSeconds=0;
    UPROPERTY(SaveGame) TArray<uint8> Loadout;
    UPROPERTY(SaveGame) TArray<uint8> Condition;
    UPROPERTY(SaveGame) TArray<uint8> NetworkOrder;
};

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
    // Original routes 0..4, Cat Territory, Giant Contact, Cleaning Day, Windstorm, Blackout.
    static constexpr int MissionCount=11;
    UPROPERTY(Replicated) uint8 Fitted=0;
    UPROPERTY(Replicated) FString Order;
    UPROPERTY(Replicated) uint8 Tuned=0;
    UPROPERTY(Replicated) uint8 ReadyBits=0;
    bool Calibrating() const {return Mission==10&&Fitted==7&&DeliveredMask!=7;}
    bool Armed() const {return Calibrating()&&Order.Len()>0&&Tuned==Order.Len();}
    UPROPERTY(Replicated) uint8 Mission=0;
    UPROPERTY(Replicated) FVector Survey=FVector::ZeroVector;
    int32 Required() const {return Mission==0||Mission==3||Mission==10?3:(Mission==7?2:1);}
    int32 Progress() const {return DeliveredMask==7?Required():FMath::CountBits(uint32(Mission==10?Fitted:DeliveredMask));}
    static const TCHAR* Title(int Index,bool English);
    const TCHAR* Task(bool English) const;
    bool NearSurvey(const FVector& P) const {return (Mission==2||Mission==9)&&FVector::Dist2D(P,Survey)<380.&&FMath::Abs(P.Z-Survey.Z)<140.;}
    UPROPERTY(Replicated) bool bLobby = false;
    UPROPERTY(Replicated) uint8 DeliveredMask=0;
    UPROPERTY(Replicated) int32 Round=0;
    UPROPERTY(Replicated) int32 FinishSeconds=0;
    UPROPERTY(Replicated) double StartedAt=0.;
    static FVector Crate(){return FVector(-2102,-5684,195);}
    static bool AtBase(FVector P){return P.Y < -4710 && P.Y > -6020 && P.X > -3540 && P.X < -1800 && P.Z<430;}
    static bool AtCrate(FVector P){return AtBase(P)&&FVector::DistSquared(P,Crate())<405.*405.;}
    enum : int32 { CrumbReward=120, ScrapReward=6, XPReward=250 };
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
    void ReturnPack(ATinyCharacter* Hero);
    void Launch();
    bool IsTitle() const;
    FString Invitation() const;
    void AdjustBots(bool Add);
    static FString DecodeRoom(const FString& Code);
    bool AcceptPart(ATinyItem* Item,ATinyCharacter* Hero);
    void StartExpedition();
    bool Deposit(ATinyCharacter* Hero);
    void CheckParts();
    void InputPulse(ATinyCharacter* Hero,int Key);
    void NewOrder();
    double WaitUntil=0;
private:
    TMap<int32,TArray<uint8>> Issued,IssuedCondition;
    void Mark(uint8 Bits, ATinyCharacter* Hero);
    FString Ticket;
    FTimerHandle RecoveryTimer;
    TWeakObjectPtr<ATinyItem> Parts[3];
    FTransform Homes[3];
    TMap<TWeakObjectPtr<AController>,int32> Seats;
};
