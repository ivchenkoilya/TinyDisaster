#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PopSet.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/** Dressing and geometry follow the authoritative round state. No replicated cosmetics. */
UCLASS()
class TINYDISASTER_API UPopSet final : public UActorComponent
{
    GENERATED_BODY()
public:
    UPopSet();
    static bool ShelterAt(const FVector& P);
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick) override;
private:
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Display;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Indicators;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Dial;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Flux;
    float Energy = 0.f;
    int32 Mask = INDEX_NONE;
};
