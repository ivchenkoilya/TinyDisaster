#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/DataAsset.h"
#include "GameFramework/SaveGame.h"
#include "HideoutData.h"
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
    UPROPERTY(SaveGame) int32 Version=0;
    UPROPERTY(SaveGame) FGuid Key;
    UPROPERTY(SaveGame) FGuid WorldKey;
    UPROPERTY(SaveGame) FExplorerRecord Personal;
    UPROPERTY(SaveGame) TMap<FGuid,FExplorerRecord> Visitors;
    UPROPERTY(SaveGame) TMap<FGuid,FExplorerRecord> Journeys;
    UPROPERTY(SaveGame) uint8 Chapter=0;
    UPROPERTY(SaveGame) int32 Shelter=1;
    bool bReadOnly=false;
    void Apply(const FExplorerRecord& R);
    void Migrate();
    static FString Slot();
    static UExpeditionProfile* Open(UObject* Outer);
    bool Write();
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

// Active contract and the board's next offer are separate snapshots. Never
// apply a change of difficulty halfway through a job or its settlement.
USTRUCT()
struct FTDRunRules
{
    GENERATED_BODY()
    UPROPERTY() uint8 Difficulty=0;
    UPROPERTY() uint8 Risk=0;
    UPROPERTY() uint8 Tempo=0;
    UPROPERTY() uint8 Scarcity=0;
    int32 Grade() const {return (Risk+Tempo+Scarcity+1)/3;}
    const TCHAR* Name() const;
};

USTRUCT()
struct FTDOffer : public FTDRunRules
{
    GENERATED_BODY()
    UPROPERTY() uint8 Card=0;
    UPROPERTY() uint8 Main=0;
    UPROPERTY() uint8 Crew=1;
    UPROPERTY() uint8 Hazard=0;
    UPROPERTY() uint8 Optional=0;
    UPROPERTY() int32 Seed=0;
    UPROPERTY() int32 StartMinute=-1;
    UPROPERTY() int32 Limit=0;
    UPROPERTY() TArray<uint8> Steps;
    const TCHAR* Title(bool English) const;
    FString Forecast(bool English) const;
    bool Endless() const {return Card>=1&&Card<=3;}
    int32 Entry() const {return 1000+Card+8*(Seed&0x7fffff);}
    FHideoutCost Pay(bool Bonus) const;
};

USTRUCT()
struct FTDRunPlan : public FTDOffer
{
    GENERATED_BODY()
    UPROPERTY() FTDRunRules Draft;
    UPROPERTY() TArray<FTDOffer> Offers;
    UPROPERTY() double Departed=-1.;
    UPROPERTY() bool Failed=false;
    UPROPERTY() int32 Rescues=0;
    UPROPERTY() int32 Deaths=0;
    UPROPERTY() int32 Loot=0;
    bool Expired(double Time) const {return Limit>0&&Departed>=0.&&Time-Departed>=Limit;}
    FHideoutCost Settlement(bool Bonus) const;
};

USTRUCT()
struct FHostClock
{
    GENERATED_BODY()
    UPROPERTY() double Epoch=0.;
    UPROPERTY() float Minute=0.f;
    UPROPERTY() int32 Round=-1;
    UPROPERTY() uint8 Rate=1;
};

UCLASS()
class TINYDISASTER_API ATinyState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) FHostClock HostClock;
    UPROPERTY(Replicated) FTDRunPlan RunPlan;
    UPROPERTY(Replicated) uint8 Fitted=0;
    UPROPERTY(Replicated) FString Order;
    UPROPERTY(Replicated) uint8 Tuned=0;
    UPROPERTY(Replicated) uint8 ReadyBits=0;
    bool Calibrating() const {return Mission==10&&Fitted==7&&DeliveredMask!=7;}
    bool Armed() const {return Calibrating()&&Order.Len()>0&&Tuned==Order.Len();}
    // Route identifies the accepted contract. Mission is the current operation,
    // shared with the physical cargo, local compass and household scheduler.
    // Route IDs are stored as bits in FExplorerRecord::Routes. Append only.
    enum : uint8
    {
        ReturnPulse=10, Circuit=11, Expert=12, Electronics=13, SearchParty=14,
        KitchenChip=15, PowerHaul, MealWatch, FloodRescue, ColdSurvey, HighSalvage,
        MaterialRun, EnergyModule, MissionCount
    };
    enum : uint8 { Extraction=11, ReadMeter=23, AmbientProbe=24 };
    static bool RouteUnlocked(int32 Index,int32 Step)
    {
        return Index>=0&&Index<MissionCount&&(Index!=Electronics||Step==2)&&(Index!=EnergyModule||Step==8);
    }
    UPROPERTY(Replicated) uint8 Route=0;
    UPROPERTY(Replicated) uint8 Leg=0;
    UPROPERTY(Replicated) uint8 LegCount=1;
    UPROPERTY(Replicated) TObjectPtr<ATinyCharacter> RescueCargo;
    UPROPERTY(Replicated) bool BonusDone=false;
    UPROPERTY(Replicated) FVector BonusSpot=FVector::ZeroVector;
    const TCHAR* RouteTitle(bool English) const {return RunPlan.Card?RunPlan.Title(English):Title(Route,English);}
    const TCHAR* Hint(bool English) const;
    const TCHAR* BonusText(bool English) const;
    bool CanFile() const;
    bool NearBonus(const FVector& P) const {return Route>=Circuit&&!BonusDone&&DeliveredMask!=7&&FVector::Dist2D(P,BonusSpot)<285.&&FMath::Abs(P.Z-BonusSpot.Z)<140.;}
    UPROPERTY(Replicated) uint8 Mission=0;
    UPROPERTY(Replicated) FVector Survey=FVector::ZeroVector;
    UPROPERTY(Replicated) uint8 CargoCount=1;
    bool NeedsNuts() const {return Mission==3||Mission==7||Mission==MaterialRun;}
    bool KitchenSurvey() const {return Mission==MealWatch||Mission==ColdSurvey||Mission==ReadMeter||Mission==AmbientProbe;}
    bool SurveyOpen() const;
    const TCHAR* CargoName(int32 Index,bool English) const;
    int32 Required() const
    {
        if(Mission==MaterialRun||Mission==EnergyModule)return CargoCount;
        return Mission==0||Mission==3||Mission==10?3:(Mission==7?2:1);
    }
    int32 Progress() const {return DeliveredMask==7?Required():FMath::CountBits(uint32(Mission==10?Fitted:DeliveredMask));}
    static const TCHAR* Title(int Index,bool English);
    const TCHAR* Task(bool English) const;
    bool NearSurvey(const FVector& P) const
    {
        return (Mission==2||Mission==9||KitchenSurvey())&&FVector::Dist2D(P,Survey)<380.&&FMath::Abs(P.Z-Survey.Z)<140.;
    }
    UPROPERTY(Replicated) bool bLobby = false;
    UPROPERTY(Replicated) uint8 DeliveredMask=0;
    UPROPERTY(Replicated) int32 Round=0;
    UPROPERTY(Replicated) int32 FinishSeconds=0;
    UPROPERTY(Replicated) double StartedAt=0.;
    static FVector Crate(){return FVector(-2102,-5684,195);}
    static bool AtBase(FVector P){return P.Y < -4710 && P.Y > -6020 && P.X > -3540 && P.X < -1800 && P.Z<430;}
    static bool AtCrate(FVector P){return AtBase(P)&&FVector::DistSquared(P,Crate())<405.*405.;}
    UPROPERTY(Replicated) uint8 StoryStep=0;
    UPROPERTY(Replicated) double SamplePulseAt=-1.;
    UPROPERTY(Replicated) int32 BaseLevel=1;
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
    void ChooseRoute(uint8 NewRoute);
    bool ChooseCard(uint8 Card,int32 ExpectedEntry=0);
    bool ConfigureRun(uint8 Index);
    void RefreshOffers();
    bool Deposit(ATinyCharacter* Hero);
    void CheckParts();
    void InputPulse(ATinyCharacter* Hero,int Key);
    void NewOrder();
    double WaitUntil=0;
    void RewardExpedition(ATinyCharacter* Hero);
    int32 PaidRound=INDEX_NONE;
    UPROPERTY() TObjectPtr<UExpeditionProfile> Book;
private:
    FString Ticket;
    void Mark(uint8 Bits, ATinyCharacter* Hero);
    void ClearObjectives();
    void BeginRun(uint8 NewRoute,const FTDOffer& Offer);
    bool CheckDeadline();
    int32 OfferSignature=INDEX_NONE;
    void StartLeg();
    void SpawnScout();
    void TickRescue();
    void BuildRoute();
    void SetUpMission(uint8 Operation);
    void SetUpKitchenMission();
    FTimerHandle RescueTimer;
    TArray<uint8> Operations;
    int32 PlannedCrew=1;
    FVector ScoutHome=FVector::ZeroVector;
    FTimerHandle RecoveryTimer;
    TWeakObjectPtr<ATinyItem> Parts[3];
    FTransform Homes[3];
    TMap<TWeakObjectPtr<AController>,int32> Seats;
};
