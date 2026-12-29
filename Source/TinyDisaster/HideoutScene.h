#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HideoutScene.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;

/** Cosmetic assembly built locally from the host's chapter and hideout state.
 *  Only the fixed furniture has collision. Upgrade parts never trap a pawn. */
UCLASS()
class TINYDISASTER_API AHideoutScene : public AActor
{
    GENERATED_BODY()

public:
    AHideoutScene();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    /** World-space action target. Does not depend on visibility or local progress. */
    static FVector Station(int32 Index);
    static UStaticMesh* StationMesh(int32 Index);
    void Present(int32 BaseLevel, int32 StoryStep, int32 TrophyCount);

private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Medals;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Loupe;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Switchgear;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Analyzer;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Gimbal;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Regulator;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SampleGear;
    UPROPERTY() TObjectPtr<UPointLightComponent> ReadingLight;
    UPROPERTY() TObjectPtr<UPointLightComponent> PulseLight;
    int32 Tier = 1;
    int32 Chapter = 0;
    int32 Accomplishments = 0;
    float Phase = 0.f;
    float SampleScale = 1.f;
    bool bPulseHeard = false;
};
