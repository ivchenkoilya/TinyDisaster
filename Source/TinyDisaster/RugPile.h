#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RugPile.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class TINYDISASTER_API ARugPile : public AActor
{
    GENERATED_BODY()
public:
    ARugPile();
    virtual void BeginPlay() override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Loops;
};
