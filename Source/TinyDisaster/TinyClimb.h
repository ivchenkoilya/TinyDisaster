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
    UPROPERTY() uint8 Mode=0; // 1 up, 2 down, 3 mantle, 4 hook, 5 rappel, 6 assisted, 7 hanging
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
    bool IsHanging() const {return Route.Mode==7;}
    bool IsOnLadder() const {return Route.Mode==1||Route.Mode==2;}
    float Progress() const;
    FVector AnchorPoint() const {return Route.Anchor;}
    bool TryCatch();
    bool PullUp();
    bool Dismount();
    FVector Handhold(int32 Arm) const;
    float ReleaseWeight(int32 Arm) const;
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
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Lead;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Tail;
    FVector LinePoint=FVector::ZeroVector,LineVelocity=FVector::ZeroVector;
    double SimAge=0.,LineLength=0.,LineBase=0.,LineTop=0.;
    float NextCatchTime=0.f;
    void StartLine();
    FVector SolveLine(double Age);
    FVector Harness() const;
    FVector HookEye() const;
    FVector PathTarget(float T);
    bool TryAirLadder();
    bool TryEdge();
    bool ClearLedge(const FTinyTraversal& Next) const;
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
