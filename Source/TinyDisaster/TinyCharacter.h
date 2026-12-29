#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TinyCharacter.generated.h"

class UInputMappingContext;
class UInputAction;
class UCameraComponent;
class USpringArmComponent;
class ATinyItem;
class UExplorerVisual;
class UTinyClimb;
class UFieldPack;
class UStaticMeshComponent;
struct FInputActionValue;

UCLASS()
class TINYDISASTER_API ATinyCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ATinyCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual FRotator GetBaseAimRotation() const override;
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnJumped_Implementation() override;
    virtual bool CanJumpInternal_Implementation() const override;
    virtual void SetupPlayerInputComponent(UInputComponent* Component) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UExplorerVisual> Explorer;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UTinyClimb> Climb;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UFieldPack> Pack;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(Replicated) uint8 Seat=0;
    UPROPERTY(Replicated) TObjectPtr<ATinyItem> Carry;
    UPROPERTY(Replicated) float Health=100.f;
    UPROPERTY(Replicated) float Stamina=100.f;
    UPROPERTY(Replicated) double WakeAt=0.;
    UPROPERTY(Replicated) double StunUntil=0.;
    UPROPERTY(Replicated) FVector_NetQuantize Knockback=FVector::ZeroVector;
    UPROPERTY(Replicated) bool bGliding=false;
    UPROPERTY(Replicated) bool bBalancing=false;
    UPROPERTY(Replicated) TObjectPtr<ATinyCharacter> Casualty;
    UPROPERTY(ReplicatedUsing=OnRep_Carrier) TObjectPtr<ATinyCharacter> Carrier;
    UPROPERTY(Replicated) double AssistUntil=0.;
    UPROPERTY(Replicated) double RespawnAt=0.;
    bool IsDead() const {return RespawnAt>0.;}
    bool CanDeployGlider() const;
    FVector GliderHandle(int32 Arm) const;
    float GliderOpen() const {return GliderSpread;}
    bool IsDown() const {return WakeAt>0.;}
    bool IsStunned() const {return StunUntil>0.;}
    bool bHostLanding=false;
    bool CanAct() const;
    bool UseGear(uint8 Id);
    void WindEffort(float Cost);
    void Harm(float Damage,FVector Impact=FVector::ZeroVector);
    void PawLaunch(FVector Velocity,double HitTime);
    void Recover(bool bRespawn);
    ATinyCharacter* RescueTarget() const;
    UFUNCTION(Server,Reliable) void ServerShoulder();
    bool SetDown(bool bForce=false);
    bool bFirstPerson=false;
    ATinyItem* Target() const;
    void Drop(bool bThrow,bool bForce=true);
    void ToggleView();
    void Tremor(float Strength){Landing=FMath::Max(Landing,Strength);}
    void Interact();
    void Release();
    UFUNCTION(Server,Reliable) void ServerUse(ATinyItem* Item);
    UFUNCTION(Server,Reliable) void ServerRelease(bool bThrow);
    UFUNCTION(Server,Reliable) void ServerSprint(bool bActive);
    UFUNCTION(Server,Reliable) void ServerAction();
    UFUNCTION(Server,Reliable) void ServerMantle();
    UFUNCTION(Server,Reliable) void ServerReplay();
    UFUNCTION(Client,Reliable) void ClientVacuumSeat(int32 Slot,FVector Position);
    void Replay();
    void Sprint(bool bActive);
private:
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Canopy;
    UPROPERTY(Replicated) bool bExhausted=false;
    UFUNCTION() void OnRep_Carrier();
    UFUNCTION() void Struck(UPrimitiveComponent* Body,AActor* Other,UPrimitiveComponent* OtherBody,FVector Impulse,const FHitResult& Hit);
    UFUNCTION(Client,Reliable) void ClientPawLaunch(FVector Velocity,double HitTime);
    UFUNCTION(Client,Reliable) void ClientReseat(FVector Position);
    UFUNCTION(Server,Reliable) void ServerGetUp();
    void Die();
    void Shoulder();
    void StartOrbit();
    void ViewOrClimb();
    void UpdateClimbInput();
    void ApplyLook(float Yaw,float Pitch);
    int32 ClimbAxis=0;
    bool bWaitForRungRelease=false,bManualLastFrame=false;
    double NextMountProbe=0.;
    float TumbleAge=0.f,TumbleWeight=0.f,TumbleSide=1.f;
    void EndOrbit();
    void LandFoot(bool bLeft,float Weight);
    UFUNCTION(Server,Reliable) void ServerDismount();
    bool bOrbit=false;
    FRotator OrbitAngles=FRotator::ZeroRotator;
    double CatchUntil=0.,NextAirProbe=0.,LastBreath=0.;
    float InjuryBlend=0.f;
    friend class UExplorerVisual;
    friend class ATinyController;
    friend class ATinyBot;
    void TickSurvival(float Dt);
    void TickGlider(float Dt);
    void UpdatePace();
    bool HelpTeammate();
    void PlaceHero(FVector Position);
    bool bRunning=false;
    double LastHurt=-20., NextBalanceCheck=0., RegenAfter=0., NextGear=0.;
    float GliderSpread=0.f;
    int32 LastRound=0;
    UPROPERTY() TObjectPtr<UInputMappingContext> Keys;
    UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
    void Forward(const FInputActionValue& Value);
    void Strafe(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void Turn(const FInputActionValue& Value);
    void StartRunning();
    void StopRunning();
    void Duck();
    void Stand();
    void BeginRelease();
    void DoJump();
    bool Playing() const;
    float HeldTime=0;
    float Stride=0, Bob=0, Landing=0;
    float JumpBuffer=0;
    double LastHalf=0;
    bool bHiddenNearWall=false;
    double StableFloorZ=0;
    bool bOnProp=false;
    bool bPressed=false;
    int32 LastSeat=-1;
    bool bLastCarry=false;
    double NextUse=0;
    int32 VacuumSlot=INDEX_NONE;
};
