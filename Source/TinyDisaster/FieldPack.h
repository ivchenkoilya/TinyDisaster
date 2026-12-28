#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "FieldPack.generated.h"

class ATinyCharacter;
class ATinyItem;
class USpotLightComponent;
class UTexture2D;

struct FToolSpec
{
    const TCHAR* Asset;
    const TCHAR* Sound;
    int32 Grams;
    const TCHAR* Ru;
    const TCHAR* En;
    const TCHAR* UseRu;
    const TCHAR* UseEn;
};

UCLASS()
class TINYDISASTER_API AFieldDrop final : public AActor
{
    GENERATED_BODY()
public:
    AFieldDrop();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Visual;
    UPROPERTY(ReplicatedUsing=ShowItem) uint8 Kind=0;
    UPROPERTY(Replicated) int32 Contract=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION() void ShowItem();
    static AFieldDrop* Place(UWorld* World,uint8 Id,FVector Origin,int32 Round=0);
};

UCLASS(ClassGroup=(TinyDisaster))
class TINYDISASTER_API UFieldPack final : public UActorComponent
{
    GENERATED_BODY()
public:
    UFieldPack();
    virtual void BeginPlay() override;
    virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static const FToolSpec& Spec(uint8 Id);
    enum : int32 { Capacity=1500, Slots=6 };
    UPROPERTY(Replicated) TArray<uint8> Cells;
    UPROPERTY(Replicated) bool bLight=false;
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Icons;
    bool Has(uint8 Id) const {return Id==6||Cells.Contains(Id);}
    uint8 At(int32 Index) const {return Cells.IsValidIndex(Index)?Cells[Index]:0;}
    int32 Weight() const;
    bool Fits(uint8 Id) const;
    bool Interact();
    AFieldDrop* Nearest() const;
    ATinyItem* Freight() const;
    ATinyCharacter* Neighbor() const;
    bool SubmitNut();
    void ResetCargo();
    void Commit();
    void Restore(const TArray<uint8>& Saved);
    UFUNCTION(Server,Reliable) void ServerMove(uint8 From,uint8 To,uint8 Expected);
    UFUNCTION(Server,Reliable) void ServerUse(uint8 Cell,uint8 Expected);
    UFUNCTION(Server,Reliable) void ServerDrop(uint8 Cell,uint8 Expected,bool bPass);
    UFUNCTION(Server,Reliable) void ServerOrder(const TArray<uint8>& Order);
    UFUNCTION(NetMulticast,Unreliable) void Cue(uint8 Kind);
private:
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Torch;
    UPROPERTY(Transient) TObjectPtr<USpotLightComponent> Beam;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pouch;
    ATinyCharacter* OwnerHero() const;
    bool Allowed() const;
    bool bOrdered=false;
    float KitTime=0.f;
    double NextAction=0.;
};
