#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KitchenLife.generated.h"

class ATinyCharacter;
class ATinyState;
class UStaticMeshComponent;
class ULightComponent;
class USoundAttenuation;
class UMaterialInstanceDynamic;

UENUM()
enum class EKitchenDevice : uint8 { Fridge, Drawer, Cabinet, Tap, Stove, Kettle, Microwave, Lamp, Oven, Count };
UENUM()
enum class EKitchenSound : uint8 { Step, Dish, Sizzle, Splash, Slide, Rustle, Switch, Pour, Boil, Hum, Steam, Crash, Surge, Seal, Motor };
UENUM()
enum class EKitchenEvent : uint8 { Calm, Flood, Hot, Cooking, Dishes, Cold, Steam };

USTRUCT()
struct FKitchenControl
{
    GENERATED_BODY()
    UPROPERTY() double Changed=-200.;
    UPROPERTY() float From=0;
    UPROPERTY() bool Enabled=false;
};
USTRUCT()
struct FKitchenIncident
{
    GENERATED_BODY()
    UPROPERTY() double Start=0;
    UPROPERTY() EKitchenEvent Kind=EKitchenEvent::Calm;
    UPROPERTY() uint8 Source=0;
};

/** Replicate transitions on the household clock. Only the server schedules incidents and applies forces. */
UCLASS()
class TINYDISASTER_API UKitchenLife final : public UActorComponent
{
    GENERATED_BODY()
public:
    UKitchenLife();
    static UKitchenLife* Find(const UWorld* World);
    static bool Inside(const FVector& P);
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void Advance(float Dt);
    bool On(EKitchenDevice Device) const;
    void Set(EKitchenDevice Device,bool Enabled);
    float Motion(EKitchenDevice Device) const;
    bool IsCooking() const {return Incident.Kind==EKitchenEvent::Cooking;}
    void FinishCooking();
    bool IsFlooded() const;
    float Water(const FVector& P,FVector& Current) const;
    bool Use(ATinyCharacter* Hero);
    FString Prompt(const ATinyCharacter* Hero,bool English) const;
    FString Exposure(const ATinyCharacter* Hero,bool English) const;
    UFUNCTION(NetMulticast,Unreliable) void Cue(EKitchenSound Sound,FVector_NetQuantize Where);
private:
    friend class ATinyController;
    friend class UHouseLife;
    UPROPERTY(Replicated) FKitchenIncident Incident;
    UPROPERTY(Replicated) TArray<FKitchenControl> Controls;
    UPROPERTY(Replicated) float Residual=0;
    UPROPERTY(Replicated) double Dropped=-1000.;
    UPROPERTY(Replicated) uint8 Chill[4]={};
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Devices;
    UPROPERTY(Transient) TArray<TObjectPtr<ULightComponent>> Lights;
    UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> Loops;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WaterSkin;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Jet;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Spill;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Saucer;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Steam;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Glass;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cup;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Coil;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Window;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Falloff;
    UPROPERTY(Transient) TObjectPtr<class UNiagaraSystem> Foam;
    UPROPERTY(Transient) TObjectPtr<class UNiagaraComponent> Spray;
    TMap<TWeakObjectPtr<ATinyCharacter>,float> ColdTime;
    double MealRest=0.,NextEvent=0.,NextHarm=0.,NextDrift=0.,NextVisual=0.,LastSplash=-100.,LastWave=-100.;
    int Round=-1;
    bool bHitFloor=false,bForceCook=false;
    uint8 LastSource=0;
    double Now() const;
    float Heat() const;
    bool Powered() const;
    bool Cold(const FVector& P) const;
    bool Hot(const FVector& P) const;
    bool Venting(const FVector& P) const;
    void Begin(EKitchenEvent Type,uint8 Source=0);
    void Schedule(ATinyState* State,double T);
    void Simulate(float Dt,double T);
    void Build();
    void Animate(double T);
    void Soundscape();
    void FloodShape(double T,FVector& Center,FVector& Radius) const;
    FVector Key(EKitchenDevice Device) const;
    EKitchenDevice Focus(const ATinyCharacter* Hero) const;
    bool Obstructed(EKitchenDevice Device,float A,float B) const;
};
