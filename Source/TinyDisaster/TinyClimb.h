#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TinyClimb.generated.h"

USTRUCT()
struct FTinyTraversal
{
    GENERATED_BODY()
    UPROPERTY() FVector Origin=FVector::ZeroVector;
    UPROPERTY() FVector Align=FVector::ZeroVector;
    UPROPERTY() FVector Crest=FVector::ZeroVector;
    UPROPERTY() FVector Exit=FVector::ZeroVector;
    UPROPERTY() double Start=0;
    UPROPERTY() float Duration=0;
    UPROPERTY() float Yaw=0;
    UPROPERTY() uint8 Mode=0; // 1 up, 2 down, 3 mantle
};

UCLASS(ClassGroup=(TinyDisaster),meta=(BlueprintSpawnableComponent))
class TINYDISASTER_API UTinyClimb final : public UActorComponent
{
    GENERATED_BODY()
public:
    UTinyClimb();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
    bool CanClimb() const;
    bool CanMantle() const;
    bool TryClimb();
    bool TryMantle();
    bool IsClimbing() const { return Route.Mode!=0; }
    bool IsMantling() const { return Route.Mode==3; }
    float GetPhase() const;
    void Cancel();
private:
    UPROPERTY(ReplicatedUsing=OnRep_Route) FTinyTraversal Route;
    UFUNCTION() void OnRep_Route();
    UFUNCTION(NetMulticast,Unreliable) void RungSound();
    bool Prepare(bool bMantle,FTinyTraversal& Out) const;
    bool StartRoute(bool bMantle);
    double Clock() const;
    int32 LastBeat=-1;
    bool bWasActive=false;
};
