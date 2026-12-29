#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PopDevices.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UProceduralMeshComponent;
class UHouseLife;
class ATinyCharacter;

/** Shared apartment devices. Inputs are ground contacts and actions of the resident,
 * never client-authored characters. Only the short display state crosses the network. */
UCLASS()
class TINYDISASTER_API APopDevices final : public AActor
{
    GENERATED_BODY()
public:
    APopDevices();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float Delta) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static APopDevices* Find(const UWorld* World);
    static FVector KeyPoint(TCHAR Letter);
    static FVector SwitchPoint();
    static FVector BookPoint(int Index);
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Portal;
    UPROPERTY(Replicated) FString Code;
    UPROPERTY(Replicated) FString Document;
    UPROPERTY(Replicated) bool LightOn=true;
    UPROPERTY(Replicated) bool TVOn=false;
    UPROPERTY(Replicated) double DisplayUntil=0.;
    UPROPERTY(Replicated) double ButtonUntil=0.;
    UPROPERTY(Replicated) uint64 KeyMask=0;
    bool Monitor(double Time) const {return Time<DisplayUntil;}
    void Goals(FVector& Left,FVector& Right,float& Weight,int Pose,double Time,FQuat& HandRotation) const;
private:
    void Sense(UHouseLife* Life,double Time);
    void Render(UHouseLife* Life,double Time,float Delta);
    void RefreshDisplay(bool Awake);
    void RefreshLegends();
    void Push(int Key,bool ByResident,double Time);
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Display;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Legends;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rocker;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PendantSwitch;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Handset;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Button;
    UPROPERTY(Transient) TObjectPtr<UBoxComponent> HandsetBody;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Volumes;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> BookBodies;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Keys;
    UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> KeyBodies;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ClockHands;
    int32 LastMinute=INDEX_NONE;
    TWeakObjectPtr<UStaticMeshComponent> Wall;
    TWeakObjectPtr<UHouseLife> Room;
    FString LastDocument,LastCode;
    double NextPoll=0,NextSwitch=0,NextSound=0;
    uint64 Contact=0,LastMask=0;
    int32 LastRound=-1,Stroke=-1;
    bool bAwake=false,bTouched=false,bSwitch=false,bDown=false;
    uint8 LastPose=255;
    FVector LH=FVector::ZeroVector,RH=FVector::ZeroVector;
    FQuat GripAxis=FQuat::Identity;
    float Influence=0;
};
