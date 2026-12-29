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
    uint8 Remaining=100;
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
    enum : int32 { Capacity=1500, Slots=6, LargestPack=8, ToolCount=14 };
    enum : uint8 { Sponge=8, Skiff=9, Paddle=10, Foil=11, Winch=12, Sling=13 };
    static bool KitchenTool(uint8 Id){return Id>=Sponge&&Id<ToolCount;}
    // 10–21 in the workshop turntable are reserved for scenery.
    static int PreviewKey(uint8 Id){return KitchenTool(Id)?20+Id:Id;}
    UPROPERTY(Replicated) TArray<uint8> Cells;
    UPROPERTY(Replicated) TArray<uint8> Condition;
    // Upgrades belong to the operator. Condition travels with each individual tool.
    UPROPERTY(Replicated) TArray<uint8> Grades;
    UPROPERTY(Replicated) uint8 Outfit=0;
    UPROPERTY(Replicated) uint8 Bag=0;
    UPROPERTY(Replicated) uint8 Hat=0;
    UPROPERTY(Replicated) uint8 Accent=0;
    UPROPERTY(Replicated) bool bLight=false;
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Icons;
    void Configure(const TArray<uint8>& Tiers,uint8 Coat,uint8 Satchel,uint8 Cap,uint8 Trim);
    int Rank(uint8 Id) const {return Grades.IsValidIndex(Id)?Grades[Id]:0;}
    int MaxSlots() const {return Slots+Rank(6);}
    int MaxWeight() const {return Capacity+400*Rank(6);}
    int HookRange() const {return 7200+1080*Rank(1);}
    int HookSpeed() const {return 1040+160*Rank(1);}
    int BeamRange() const {return 2600+650*Rank(2);}
    int LampMinutes() const {return 10+5*Rank(2);}
    int SinkRate() const {return 252-28*Rank(3);}
    int Healing() const {return 65+13*Rank(4);}
    static bool Durable(uint8 Id){return Id==1||Id==2||Id==3||Id==5||KitchenTool(Id);}
    bool IsFitted(int Slot) const;
    bool CanUseKitchenTool(uint8 Id) const;
    float HaulSpeed() const {return (Worn&2)?220.f+40.f*Rank(Sling):150.f;}
    float Insulation() const {return (Worn&1)?.35f-.1f*Rank(Foil):1.f;}
    void Scorch(float Dt);
    FVector ApplyWater(float SurfaceZ,FVector Flow,float Dt);
    bool Afloat() const {return Hull!=0;}
    bool Rowing(double Now) const;
    FTransform OarPose(double Now) const;
    bool Winding(double Now) const {return LineEnd>Now;}
    FTransform ReelPose(double Now) const;
    int HealthAt(int Index) const {return Condition.IsValidIndex(Index)?Condition[Index]:100;}
    int WorkingSlot(uint8 Id) const;
    bool IsLit(int Slot) const {return bLight&&LitSlot==Slot;}
    bool Has(uint8 Id) const {return Id==6||WorkingSlot(Id)!=INDEX_NONE;}
    bool Repair(int Slot);
    void Wear(uint8 Id,int Amount);
    UFUNCTION(Server,Reliable) void ServerRepair(uint8 Slot,uint8 Id);
    bool Supply(uint8 Id);
    uint8 At(int32 Index) const {return Cells.IsValidIndex(Index)?Cells[Index]:0;}
    int32 Weight() const;
    bool Fits(uint8 Id) const;
    bool Interact();
    AFieldDrop* Nearest() const;
    ATinyItem* Freight() const;
    ATinyCharacter* Neighbor(bool bForPass=false) const;
    bool SubmitNut();
    void ResetCargo();
    void Commit();
    void Restore(const TArray<uint8>& Saved,const TArray<uint8>& Health={});
    UFUNCTION(Server,Reliable) void ServerMove(uint8 From,uint8 To,uint8 Expected);
    UFUNCTION(Server,Reliable) void ServerUse(uint8 Cell,uint8 Expected);
    UFUNCTION(Server,Reliable) void ServerDrop(uint8 Cell,uint8 Expected,bool bPass);
    UFUNCTION(Server,Reliable) void ServerOrder(const TArray<uint8>& Order);
    UFUNCTION(NetMulticast,Unreliable) void Cue(uint8 Kind);
private:
    // Slot bindings are independent of kind. Two tools may have different wear.
    UPROPERTY(Replicated) int8 DeckSlot=-1;
    UPROPERTY(Replicated) int8 FoilSlot=-1;
    UPROPERTY(Replicated) int8 HaulSlot=-1;
    UPROPERTY(Replicated) uint8 Worn=0;
    UPROPERTY(Replicated) uint8 Hull=0;
    UPROPERTY(Replicated) double StrokeEnd=0.;
    UPROPERTY(Replicated) double LineEnd=0.;
    UPROPERTY(Replicated) FVector_NetQuantize Anchor=FVector::ZeroVector;
    UPROPERTY(Replicated) TObjectPtr<ATinyCharacter> Towed;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Deck;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Oar;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Jacket;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Harness;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Reel;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Cable;
    double LastWet=-10.;
    double NextSplash=0.;
    bool bBladeDry=false;
    TWeakObjectPtr<ATinyCharacter> RescueLead;
    FVector StrokeDirection=FVector::ZeroVector;
    float DeckWear=0.f,HaulWear=0.f,FoilWear=0.f;
    float HullBlend=0.f,FoilBlend=0.f,SlingBlend=0.f;
    uint8 LastHull=0;
    bool bReelCrew=false;
    bool UseKitchenTool(uint8 Cell,uint8 Id);
    bool CastLifeline();
    void ClearLifeline();
    void TickEquipment(float Dt);
    void AnimateEquipment(float Dt);
    void AccrueWear(int Slot,float& Sum,float Amount);
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Torch;
    UPROPERTY(Transient) TObjectPtr<USpotLightComponent> Beam;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Pouch;
    ATinyCharacter* OwnerHero() const;
    bool Allowed() const;
    bool bOrdered=false;
    bool WearSlot(int Index,int Cost);
    int ActiveCell=INDEX_NONE;
    UPROPERTY(Replicated) int32 LitSlot=INDEX_NONE;
    float LampSeconds=0.f;
    int BeamGrade=-1;
    float KitTime=0.f;
    double NextAction=0.;
};
