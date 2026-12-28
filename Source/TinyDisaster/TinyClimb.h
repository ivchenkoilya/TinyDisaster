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
    UPROPERTY() uint8 Mode=0; // 1 up, 2 down, 3 mantle, 4 hook, 5 rappel, 6 assisted
    UPROPERTY() FVector Anchor=FVector::ZeroVector;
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
    bool IsMantling() const { return Route.Mode==3||Route.Mode==6; }
    bool IsOnLine() const { return Route.Mode==4||Route.Mode==5; }
    bool CanUseLine(bool bDown) const;
    bool TryLine(bool bDown);
    bool TryPull(const class ATinyCharacter* Helper);
    float GetPhase() const;
    void Cancel();
private:
    UPROPERTY(ReplicatedUsing=OnRep_Route) FTinyTraversal Route;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> AnchorMesh;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Reel;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Cord;
    UFUNCTION() void OnRep_Route();
    UFUNCTION(NetMulticast,Unreliable) void RungSound();
    bool Prepare(bool bMantle,FTinyTraversal& Out) const;
    bool StartRoute(bool bMantle);
    bool Commit(FTinyTraversal& Next);
    bool PrepareLine(bool bDown,FTinyTraversal& Out) const;
    void UpdateRope(float T);
    mutable double CheckedAt[2]={-1.,-1.};
    mutable bool bAvailable[2]={false,false};
    double Clock() const;
    int32 LastBeat=-1;
    bool bWasActive=false;
};
