#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "TinyBot.generated.h"

class ATinyCharacter;

// Each teammate possesses an ordinary replicated explorer. Only the server
// makes decisions, at ten Hz. CharacterMovement consumes steering each frame.
UCLASS()
class TINYDISASTER_API ATinyBot final : public AAIController
{
    GENERATED_BODY()
public:
    ATinyBot();
    virtual void PostInitializeComponents() override;
    virtual void Tick(float Dt) override;
private:
    void Think(ATinyCharacter* Self,double Now);
    void Approach(ATinyCharacter* Self,FVector Goal,double Radius,bool Urgent);
    FVector Direction=FVector::ZeroVector;
    TWeakObjectPtr<ATinyCharacter> Guide;
    TArray<FVector> Breadcrumbs;
    double ThinkAt=0.,NextEffort=0.,DetourUntil=0.;
    float TurnSign=1.f;
};
