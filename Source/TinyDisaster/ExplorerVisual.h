#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ExplorerVisual.generated.h"

/** Locally animates the replicated character. No pose traffic or collision. */
UCLASS(ClassGroup=(TinyDisaster), meta=(BlueprintSpawnableComponent))
class TINYDISASTER_API UExplorerVisual : public USceneComponent
{
    GENERATED_BODY()

public:
    UExplorerVisual();
    UFUNCTION(BlueprintCallable, Category="Explorer")
    void SetStyle(int32 Slot);
    UFUNCTION(BlueprintCallable, Category="Explorer")
    void SetFirstPerson(bool bEnabled);
    UFUNCTION(BlueprintCallable, Category="Explorer")
    void SetCarrying(bool bEnabled) { bCarrying = bEnabled; }

protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<class UPoseableMeshComponent> Body;
    TArray<FTransform> RestPose;
    TArray<int32> JointIndices;
    TArray<bool> TorsoMask;
    int32 UpperArms[2] = {INDEX_NONE, INDEX_NONE};
    int32 Forearms[2] = {INDEX_NONE, INDEX_NONE};
    int32 Wrists[2] = {INDEX_NONE, INDEX_NONE};
    FVector GripPosition = FVector::ZeroVector;
    FVector GripRadius = FVector::ZeroVector;
    FQuat MeshBasis = FQuat::Identity;
    FVector Origin = FVector::ZeroVector;
    float ModelScale = 1.f;
    float LowWeight = 0.f;
    void EvaluatePose(float Dt);
    int32 Style = 0;
    bool bFirstPerson = false;
    bool bCarrying = false;
    float Phase = 0.f;
    float Motion = 0.f;
    float Run = 0.f;
    float Air = 0.f;
    float Bank = 0.f, LandWeight = 0.f;
    double PreviousVerticalSpeed = 0.;
    float Rest = 0.f;
    float Hold = 0.f;
    float ClimbWeight=0.f, ClimbPhase=0.f;
    bool ClimbMantle=false;
};
