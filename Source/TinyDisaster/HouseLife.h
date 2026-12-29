#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HouseLife.generated.h"

class ATinyCharacter;
class ATinyItem;
class ATinyState;
class ADisasterManager;
class ULightComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UAudioComponent;
class UBoxComponent;
class UMaterialInstanceDynamic;
class FResidentVisual;
class FCatVisual;

enum class ESunPhase : uint8 { Dawn, Morning, Day, Evening, Twilight, Night };
enum class EPressure : uint8 { Calm, Rising, Danger, Peak, Rest };

UENUM()
enum class EHouseEvent : uint8 { Quiet, Wind, Falling, Cleaning, Alert, Blackout };

// Each motion is a server-authored segment. Late joiners sample it on the room clock.
USTRUCT()
struct FHomeTrip
{
    GENERATED_BODY()
    UPROPERTY() FVector From=FVector::ZeroVector;
    UPROPERTY() FVector To=FVector::ZeroVector;
    UPROPERTY() double Start=0;
    UPROPERTY() float Seconds=0;
    UPROPERTY() float Yaw=0;
    UPROPERTY() float Gait=0;
    UPROPERTY() uint8 Pose=255;
    float Alpha(double T) const {return Seconds>0?FMath::Clamp(float(T-Start)/Seconds,0.f,1.f):1.f;}
    FVector Point(double T) const {return FMath::Lerp(From,To,Alpha(T));}
    double End() const {return Start+Seconds;}
    float Speed() const {return Seconds>0?float(FVector::Dist2D(From,To))/Seconds:0.f;}
};

USTRUCT()
struct FHomeAlert
{
    GENERATED_BODY()
    UPROPERTY() EHouseEvent Kind=EHouseEvent::Quiet;
    UPROPERTY() double Start=0;
    UPROPERTY() double End=0;
    UPROPERTY() float Strength=1;
    UPROPERTY() FVector Focus=FVector::ZeroVector;
};

UCLASS()
class TINYDISASTER_API UHouseLife final : public UActorComponent
{
    GENERATED_BODY()
public:
    UHouseLife();
    double QuietUntil=0.;
    bool Disturbance() const;
    int NextGrip() const;
    void YieldToVacuum(FVector Center);
    void BreakHold(ATinyCharacter* Hero,int Key);
    UPROPERTY(Replicated) uint8 PawSeed=0;
    float Night() const;
    ESunPhase PhaseOfDay() const;
    float Illumination(FVector P) const;
    float FootNoise(const ATinyCharacter* Hero) const;
    bool ClearSight(FVector A,FVector B,const ATinyCharacter* Target=nullptr) const;
    bool MayEscalate() const;
    float Pace() const {return EventRate;}
    bool InRecovery() const {return Pressure==EPressure::Rest;}
    bool Peak() const {return Pressure==EPressure::Peak;}
    float SolarMinute() const;
    int MinutesOfDay() const;
    float Awareness(const ATinyCharacter* Hero,bool bCat) const;
    // One byte per observer for each seat. The server retains the unquantised values.
    UPROPERTY(Replicated) TArray<uint16> Suspicion;
    UPROPERTY(Replicated) TObjectPtr<ATinyCharacter> Watched;
    bool bPreviewNight=false;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void Advance(float Dt);
    UPROPERTY(Replicated) FHomeTrip OwnerTrip;
    UPROPERTY(Replicated) FHomeTrip Cat;
    UPROPERTY(Replicated) FHomeAlert Alert;
    UPROPERTY(Replicated) TObjectPtr<ATinyCharacter> Pinned;
    UPROPERTY(Replicated) uint8 Escapes=0;
    UPROPERTY(Replicated) uint8 Moved=0;
    UPROPERTY(Replicated) double DoorUntil=0;
    bool Present() const {return OwnerTrip.Pose!=255;}
    bool Active(EHouseEvent Kind) const;
    bool Window(uint8 Mission) const;
    bool Sheltered(const FVector& Foot) const;
    bool Help(const ATinyCharacter* Hero) const;
    bool Rescue(ATinyCharacter* Hero);
    void ResidentNoise(const FVector& P);
    void Hear(const FVector& Where,bool bThrown);
    bool PermitVacuum() const;
    bool FurnitureInWay(FVector From,FVector To,double Radius) const;
    FString Warning(const FVector& P,bool English,bool& Urgent) const;
    float Breeze() const {return FanPower;}
    double Now() const;
    static FVector Fan();
    static FVector Gust();
    // Per-player states for the danger display. 0 idle, 1 closing, 2 strike, 3 searching.
    uint8 Threat(const ATinyCharacter* Hero,bool bCat) const;
    bool InHand() const {return Pinned!=nullptr&&OwnerTrip.Pose==16;}
    UFUNCTION(NetMulticast,Unreliable) void Cue(uint8 Index,FVector_NetQuantize Point);
private:
    friend class ATinyController;
    struct FVisit {FVector Point; float Yaw; uint8 Pose; float Seconds;};
    ADisasterManager* Robot() const;
    void SetupRoom();
    void Visuals(float Dt,double T);
    void SetLights(float Amount,float Dusk,bool bPower);
    void DressWindow(UStaticMeshComponent* Surface);
    void TouchCurtain(float Dt);
    void ResetRound(ATinyState* State,double T);
    void PlanWindow(const ATinyState* State,double T);
    void Schedule(ATinyState* State,double T);
    bool Announce(EHouseEvent Kind,float Delay,float Length);
    void Physics(float Dt,double T);
    void Footstep(FVector Where,bool bRight);
    void Plan(uint8 Routine);
    void Resident(double T);
    void PlanMeal();
    void StopMeal();
#if !UE_BUILD_SHIPPING
    void CheckMeal(double T);
    void CheckTransit(double T);
    struct FTransitCheck
    {
        uint8 Mask=0;
        double Start=-1.,Last=-1.;
        FVector CatAt=FVector::ZeroVector,RobotAt=FVector::ZeroVector;
    } Transit;
    uint32 MealVisited=0;
    uint8 MealPicture=255;
    double MealStarted=-1.,MealChecked=-1.,MealError=0.;
    TWeakObjectPtr<class ACameraActor> MealCamera;
#endif
    void SetUpMeal();
    bool WantsMeal() const;
    void UseAppliance(uint8 Pose);
    void FinishMealStep(uint8 Pose);
    float MealYaw(double T) const;
    void MealMotion(double T,FVector& Left,FVector& Right,float& Weight,FQuat& Axis,FVector& LookAt);
    bool PatrolKitchen(const FVector& P,double T);
    UPROPERTY(Replicated) uint8 DishStop=0;
    UPROPERTY(Replicated) bool DishEmpty=false;
    UPROPERTY(Replicated) float MealFacing=0;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Tableware;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> MealBases;
    bool bKitchenBound=false;
    double NextPatrol=0.;
    void Animal(double T);
    void Observe(double T);
    struct FAttention
    {
        TWeakObjectPtr<ATinyCharacter> Player;
        float Resident=0.f,Animal=0.f;
        double LastResident=-10.,LastCat=-10.;
    };
    FAttention Attention[4];
    double LastObservation=-1.,NextCuriosity=0.;
    TWeakObjectPtr<ATinyCharacter> CatFocus;

    void Direct(const ATinyState* State,double T);
    void NightSound(double T,float Dark);
    float EventRate=1.f,Stress=0.f;
    double NextSample=0.,NextCreak=0.,RecoveryEnd=0.,NextDecoy=0.;
    EPressure Pressure=EPressure::Calm;
    bool bNeedsBreak=false,bHadIncident=false,bPreferenceUsed=false;
    float LastGold=-1.f;
    UPROPERTY(Transient) TArray<TObjectPtr<class USpotLightComponent>> StreetLights;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> MonitorLight;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Adaptation;
    UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> NightLoops;
    bool bStreet=false,bBreathing=false;
    void SetCat(uint8 Pose,const FVector& Target,float Duration,float Yaw);
    void ReleaseHold(double T);
    void StartHandHold(ATinyCharacter* Hero,double T);
    void SwatPlayer(ATinyCharacter* Hero,double T);
    void LowerHand(double T);
    bool HuntResident(double T);
    bool ExposedPlayer(const ATinyCharacter* Hero,double T) const;
    bool MakeStep(const FVector& Origin,const FVector& Goal,bool bCat,FVector& Result) const;
    bool ClearReach(const FVector& From,const FVector& To,double Radius) const;
    float Lift(double T) const;
    void MarkThreat(const ATinyCharacter* Hero,bool bCat,uint8 State);
    UPROPERTY(Replicated) FVector HandPoint=FVector::ZeroVector;
    UPROPERTY(Replicated) FVector PawPoint=FVector::ZeroVector;
    UPROPERTY(Replicated) uint8 HumanThreat=0;
    UPROPERTY(Replicated) uint8 AnimalThreat=0;
    TWeakObjectPtr<ATinyCharacter> Quarry;
    FVector LastHumanSight=FVector::ZeroVector,LastAnimalSight=FVector::ZeroVector;
    double HumanDeadline=0.,HumanRetry=0.,HumanScan=0.,NextBeatCue=0.;
    double NextAnimalScan=0.,NextSwat=0.;
    TArray<FVector> ReturnPath;
    bool bChasing=false;
    bool bStageRoutine=false;
    bool CatPath(const FVector& A,const FVector& B) const;
    bool Suspect(const ATinyCharacter* Hero,bool bCat) const;
    void FinishChase(double T);
    void MoveFurniture(double T);
    void Fall();
    void Sync();
    TArray<FVisit> Visits;
    TWeakObjectPtr<class APopDevices> Devices;
    FVector LastSignal=FVector::ZeroVector;
    double AttentionUntil=0.,NextLook=0.;
    TWeakObjectPtr<ATinyCharacter> Prey;
    TMap<TWeakObjectPtr<ATinyCharacter>,double> Protection;
    TMap<TWeakObjectPtr<ATinyCharacter>,double> StepGrace;
    TWeakObjectPtr<ATinyItem> Falling;
    FVector Noise=FVector::ZeroVector;
    double NoiseUntil=0,NextSense=0,SafeUntil=0,LastEscape=0,NextVisit=0,NextEvent=0,LastBeat=0;
    double NextWind=0,ReturnFurniture=0,PressTime=0;
    int32 CurrentRound=0;
    uint8 CurrentLeg=0;
    EHouseEvent PreviousEvent=EHouseEvent::Quiet;
    uint8 LastRoutine=255;
    bool bActivated=false,bEnabled=true,bMoved=false,bInMenu=false,bForced=false,bLure=false;
    float FanPower=0,Angle=0,Door=0,Darkness=0,ShadeApplied=0;
    float PropBlend[3]={};
    TSharedPtr<FResidentVisual> ResidentArt;
    TSharedPtr<FCatVisual> CatArt;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Person;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Bengal;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rotor;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Leaf;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Screen;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Broadcast;
    int32 BroadcastFrame=INDEX_NONE;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> DeviceLight;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Props;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> Blocks;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> FanSound;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Purr;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Veil;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Drape;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Outside;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Lamp;
    TWeakObjectPtr<UStaticMeshComponent> DressedShell;
    struct FDaylight {float Strength; FLinearColor Color;};
    TMap<TWeakObjectPtr<ULightComponent>,FDaylight> Lights;
    TArray<FVector> Contacts;
    float CheckCloth=0.f,LastNight=0.f;
    bool bLamps=true;
    TWeakObjectPtr<class ASkyLight> Sky;
    float SkyLevel=1.f;
    bool bFanAudio=false,bPurring=false;
};
