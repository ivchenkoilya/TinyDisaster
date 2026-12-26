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
    void At(AActor* Source,const TCHAR* Clip,float Volume);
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
    UPROPERTY(ReplicatedUsing=UpdateGrip) TObjectPtr<ATinyCharacter> Holder;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void Setup(const FLooseItem& Item);
    UFUNCTION() void InitializeBody();
    UFUNCTION() void UpdateGrip();
    void Follow();
    void SetGrip(ATinyCharacter* NewHolder,bool bLaunch=false);
    UFUNCTION() void Impact(UPrimitiveComponent* Comp,AActor* Other,UPrimitiveComponent* OtherComp,FVector Impulse,const FHitResult& Hit);
    UFUNCTION(NetMulticast,Unreliable) void Sound(bool bPickup);
private:
    double LastClink=0;
};
