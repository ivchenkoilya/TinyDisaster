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
    virtual void Landed(const FHitResult& Hit) override;
    virtual void OnJumped_Implementation() override;
    virtual void SetupPlayerInputComponent(UInputComponent* Component) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UExplorerVisual> Explorer;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UTinyClimb> Climb;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USpringArmComponent> Boom;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(Replicated) uint8 Seat=0;
    UPROPERTY(Replicated) TObjectPtr<ATinyItem> Carry;
    bool bFirstPerson=false;
    ATinyItem* Target() const;
    void Drop(bool bThrow,bool bForce=true);
    void ToggleView();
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
    float HeldTime=0, StepDistance=0;
    float Stride=0, Bob=0, Landing=0;
    float JumpBuffer=0;
    double LastHalf=0;
    bool bHiddenNearWall=false;
    double StableFloorZ=0;
    bool bOnProp=false;
    bool bPressed=false,bAltStep=false;
    int32 LastSeat=-1;
    bool bLastCarry=false;
    double NextUse=0;
    int32 VacuumSlot=INDEX_NONE;
};
