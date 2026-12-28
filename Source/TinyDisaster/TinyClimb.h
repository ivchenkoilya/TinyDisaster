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
    // Manual routes replicate only key transitions, never per-frame positions.
    UPROPERTY() bool bHoldEnd=false;
    UPROPERTY() float Initial=0.f;
    UPROPERTY() FVector Anchor=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantizeNormal SurfaceNormal=FVector::UpVector;
    UPROPERTY() uint8 Ladder=0;
    UPROPERTY() bool bLip=false;
};

USTRUCT()
struct FTinyDrive
{
    GENERATED_BODY()
    UPROPERTY() double ChangedAt=0.;
    UPROPERTY() float Position=0.f;
    UPROPERTY() int32 Axis=0;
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
    UFUNCTION(Server,Reliable) void ServerDrive(int32 Axis);
    void FireHook(uint8 Cell);
    bool IsManual() const {return IsOnLadder()||IsOnLine();}
    bool CanMount(int32 Axis) const;
    int32 UpSign() const {return Route.Mode==2||Route.Mode==5?-1:1;}
    bool TryMantle();
    bool IsClimbing() const { return Route.Mode!=0; }
    bool IsHanging() const {return Route.Mode==7;}
    bool AtLip() const {return IsHanging()||(IsMantling()&&Route.bLip);}
    float GripStrength() const;
    FVector CableDirection() const;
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
    UPROPERTY(Replicated) FTinyDrive Drive;
    UFUNCTION(Server,Reliable) void ServerFire(uint8 Cell,FVector_NetQuantize100 Camera,FVector_NetQuantizeNormal Sight);
    bool bUseShot=false;
    FVector ShotEye=FVector::ZeroVector,ShotAim=FVector::ForwardVector;
    bool AimAtSurface(FTinyTraversal& Out) const;
    UPROPERTY(ReplicatedUsing=OnRep_Route) FTinyTraversal Route;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> AnchorMesh;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Reel;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Cord;
    UFUNCTION() void OnRep_Route();
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Lead;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Tail;
    float NextCatchTime=0.f;
    FVector SolveLine(double T) const;
    FVector Harness() const;
    FTransform HookPose() const;
    FVector HookEye() const;
    FVector LadderContact(int32 Arm,float& Open) const;
    double NextSightCheck=0.;
    static constexpr float ThrowTime=.10f;
    FVector PathTarget(float T);
    bool TryAirLadder();
    bool TryEdge();
    bool ClearLedge(const FTinyTraversal& Next) const;
    UFUNCTION(NetMulticast,Unreliable) void RungSound();
    bool Prepare(bool bMantle,FTinyTraversal& Out) const;
    bool Commit(FTinyTraversal& Next);
    bool PrepareLine(bool bDown,FTinyTraversal& Out) const;
    void UpdateRope(float T);
    mutable double CheckedAt[2]={-1.,-1.};
    mutable bool bAvailable[2]={false,false};
    double Clock() const;
    int32 LastBeat=-1;
    bool bWasActive=false;
};
