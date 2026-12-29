#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightFauna.generated.h"

class ADisasterManager;
class ATinyCharacter;
class ATinyState;
class USoundAttenuation;
struct FFaunaVisual;

UENUM()
enum class EFaunaMotion : uint8 { Hidden, Rest, Probe, Hunt, Rear, Pounce, Bolt, Retreat };

// A segment covers one server decision. No leg transforms or per-frame
// target positions cross the network, even when a guest joins mid-pounce.
USTRUCT()
struct FFaunaTrack
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize10 Nest = FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 From = FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 To = FVector::ZeroVector;
    UPROPERTY() float Start=0;
    UPROPERTY() uint8 Facing=0;
    UPROPERTY() EFaunaMotion Motion=EFaunaMotion::Hidden;
    FVector At(double Now) const;
};

UCLASS()
class TINYDISASTER_API ANightFauna final : public AActor
{
    GENERATED_BODY()
public:
    ANightFauna();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    bool Hunting() const;
    uint32 NestSignature() const;
private:
    struct FMind
    {
        FVector Goal=FVector::ZeroVector;
        double NextTurn=0.,Until=0.,LastSense=-100.,Safe=0.,NextRustle=0.,NextBite=0.;
        TWeakObjectPtr<ATinyCharacter> Victim;
    };
    static constexpr int32 Count=8;
    UPROPERTY(Replicated) TArray<FFaunaTrack> Tracks;
    UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Falloff;
    TWeakObjectPtr<ADisasterManager> House;
    FMind Minds[Count];
    TSharedPtr<FFaunaVisual> Art[Count];
    FCollisionQueryParams WalkQuery;
    int32 LastRound=INDEX_NONE;
    double NextThink=0.;
    bool bCheck=false;
    bool Ground(FVector P,FVector& Grounded) const;
    bool Step(FVector From,FVector& To,double Radius) const;
    void ResetFauna(int32 Round);
    void Think(int32 Index,ATinyState* State,double Now,const TArray<ATinyCharacter*>& Players);
    void MakeVisuals();
    void Animate(double Now,float Delta);
    UFUNCTION(NetMulticast,Unreliable) void Rustle(FVector_NetQuantize Point,uint8 Clip);
#if !UE_BUILD_SHIPPING
    int32 TestStep=0;
    double TestAt=0.;
    float TestHealth=0.f;
    TWeakObjectPtr<class ACameraActor> TestCamera;
    void Check(double Now);
#endif
};
