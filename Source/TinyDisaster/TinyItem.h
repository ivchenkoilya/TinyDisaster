#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TinyItem.generated.h"

class ATinyCharacter;
class USoundBase;
struct FLooseItem;

namespace TinyAudio
{
    USoundBase* Find(const TCHAR* Clip);
    void At(AActor* Source,const TCHAR* Clip,float Volume,float Pitch=1.f,float StartTime=0.f);
}

UCLASS()
class TINYDISASTER_API ATinyItem : public AActor
{
    GENERATED_BODY()
public:
    ATinyItem();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(ReplicatedUsing=InitializeBody) FString Model;
    UPROPERTY(Replicated) FString Label;
    UPROPERTY(Replicated) float Mass=1;
    UPROPERTY(Replicated) uint8 MissionPart=0;
    UPROPERTY(ReplicatedUsing=UpdateGrip) TObjectPtr<ATinyCharacter> Holder;
    UPROPERTY(Replicated) TObjectPtr<ATinyCharacter> Assistant;
    UPROPERTY(Replicated) bool bFreight=false;
    bool IsHeavy() const { return bFreight; }
    bool Pair(ATinyCharacter* Mate);
    void Unpair();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void Tick(float Dt) override;
    void Setup(const FLooseItem& Item);
    UFUNCTION() void InitializeBody();
    UFUNCTION() void UpdateGrip();
    void Follow();
    bool SetGrip(ATinyCharacter* NewHolder,bool bLaunch=false,bool bForce=false);
    UFUNCTION() void Impact(UPrimitiveComponent* Comp,AActor* Other,UPrimitiveComponent* OtherComp,FVector Impulse,const FHitResult& Hit);
    UFUNCTION(NetMulticast,Unreliable) void Sound(bool bPickup);
private:
    TWeakObjectPtr<ATinyCharacter> Thrower;
    double CatchUntil=0;
    FVector LastFlight=FVector::ZeroVector;
    double LastClink=0;
    UPROPERTY(Replicated) double LiftStart=0;
    UPROPERTY(Replicated) FVector RestingPosition=FVector::ZeroVector;
    UPROPERTY(Replicated) FQuat RestingRotation=FQuat::Identity;
    bool FindRelease(FVector& Point,FQuat& Rotation) const;
    float GripHeight=110;
};
