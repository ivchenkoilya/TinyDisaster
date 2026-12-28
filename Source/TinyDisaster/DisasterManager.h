#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DisasterManager.generated.h"

class ATinyCharacter;
class USceneComponent;
class UStaticMeshComponent;
class UBoxComponent;
class UAudioComponent;

UENUM(BlueprintType)
enum class EDisasterPhase : uint8 { Docked, Warning, Cleaning, Returning };

USTRUCT()
struct FVacuumPassenger
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<ATinyCharacter> Hero = nullptr;
    UPROPERTY() int32 Position = 0;
};

/** Server clock and hazards. Replicate state transitions, not every visual effect. */
UCLASS()
class TINYDISASTER_API ADisasterManager : public AActor
{
    GENERATED_BODY()
public:
    ADisasterManager();
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UPopSet> SetDressing;
    void Struggle(ATinyCharacter* Hero,int Key);
    int EscapeKey(const ATinyCharacter* Hero) const;
    bool DrawingIn(const ATinyCharacter* Hero) const;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UHouseLife> Life;
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static ADisasterManager* Find(const UWorld* World);

    UPROPERTY(Replicated, BlueprintReadOnly, Category="Disasters") EDisasterPhase Phase = EDisasterPhase::Docked;
    float Remaining() const;
    bool IsTrapped(const ATinyCharacter* Hero) const;
    static FVector BinOrigin();
    static FVector BinSpawn(int Slot);
    FVector PassengerPosition(int32 Slot) const;
    bool CanRescue(const ATinyCharacter* Hero) const;
    float EscapeProgress(const ATinyCharacter* Hero) const;
    bool Intervene(ATinyCharacter* Hero);
    void StartWarning(float Duration = 5.f);
    void ReturnToDock();

private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Shell;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Hull;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BrushA;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BrushB;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Charger;
    UPROPERTY() TObjectPtr<UBoxComponent> Backstop;
    UPROPERTY() TObjectPtr<UAudioComponent> Motor;
    UPROPERTY(Replicated) double Deadline = 0;
    UPROPERTY(Replicated) FVector Destination = FVector::ZeroVector;
    UPROPERTY(Replicated) float Heading = -90;
    UPROPERTY(Replicated) TArray<FVacuumPassenger> Passengers;
    TMap<TWeakObjectPtr<ATinyCharacter>, double> Grace;
    TArray<UStaticMeshComponent*> Dust;
    TArray<class UPointLightComponent*> ChamberLights;
    void BuildChamber();
    void AnimateChamber();
    TArray<FVector> Path;
    TArray<FVector> Trail;
    int32 Leg = 0;
    float Spin = 0;
    float Speed = 0;
    double BlockedAt = -1.;
    double LastProbe = -1.;
    double NextCleanup = 0.;
    bool bManualOnly = false;
    bool bActive = false;
    bool bQuick = false;
    bool bReceived = false;
    EDisasterPhase VisualPhase = EDisasterPhase::Docked;
    int32 VisualCount = 0;

    double Clock() const;
    void Enter(EDisasterPhase NewPhase, float Seconds);
    void Plan();
    bool Clear(const FVector& A, const FVector& B, double Margin = 94.) const;
    bool Reroute();
    void Drive(float Dt);
    void Suction(float Dt);
    void Release(int32 Index);
    int32 RescueIndex(const ATinyCharacter* Hero) const;
    void Effects(float Dt);
};
