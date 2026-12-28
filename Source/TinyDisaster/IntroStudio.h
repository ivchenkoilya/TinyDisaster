#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IntroStudio.generated.h"

/** Client-only remote set. Never spawns a second pawn or changes play collision. */
UCLASS(NotPlaceable)
class TINYDISASTER_API AIntroStudio final : public AActor
{
    GENERATED_BODY()
public:
    AIntroStudio();
    virtual void BeginPlay() override;
    void Present(float Elapsed);
    void View(FVector& Eye,FVector& Focus,float& Lens) const;

private:
    UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> Explorer;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Rotor;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Cap;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Field;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Warning;
    UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Wave;
    TArray<FTransform> Bind;
    TArray<int32> Joints;
    FQuat Basis=FQuat::Identity;
    FVector Origin=FVector::ZeroVector;
    double RigScale=1.;
    float Seconds=0.f;
    void PoseExplorer(float Elapsed,float Press);
};
