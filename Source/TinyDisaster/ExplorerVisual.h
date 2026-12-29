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
    static void Dress(class USkinnedMeshComponent* Mesh,int32 Seat,uint8 Outfit,uint8 Bag,uint8 Hat,uint8 Accent);
    bool LightInHand() const {return bHoldingLamp;}
    FTransform LampPose() const {return LampWorld;}
    FTransform VestPose() const {return Chest;}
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
    int32 GripShapes[2] = {INDEX_NONE, INDEX_NONE};
    FVector GripPosition = FVector::ZeroVector;
    FVector GripRadius = FVector::ZeroVector;
    FQuat MeshBasis = FQuat::Identity;
    FVector Origin = FVector::ZeroVector;
    FTransform LampWorld=FTransform::Identity;
    FTransform Chest=FTransform::Identity;
    bool bHoldingLamp=false;
    float LampWeight=0.f;
    float ToolWeight=0.f;
    FTransform LastToolPose=FTransform::Identity;
    bool bOarGrip=false;
    float ModelScale = 1.f;
    float LowWeight = 0.f;
    void EvaluatePose(float Dt);
    void SolveFall(float Dt,const class ATinyCharacter& Hero,FVector Center);
    struct FParticle
    {
        FVector P=FVector::ZeroVector;
        FVector Previous=FVector::ZeroVector;
        FVector Bind=FVector::ZeroVector;
        int32 Bone=INDEX_NONE;
        double Floor=-80.;
    };
    TArray<FParticle> Particles;
    float FallBlend=0.f, FallTime=0.f, FallRemainder=0.f;
    float GlideWeight=0.f, BalanceWeight=0.f, AssistWeight=0.f, LiftWeight=0.f;
    bool bLimp=false;
    int32 Style = 0;
    int32 LastLook = INDEX_NONE;
    bool bFirstPerson = false;
    bool bCarrying = false;
    float PinWeight=0.f,PainWeight=0.f;
    float LastStepTime=-1.f;
    bool bPinned=false;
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
