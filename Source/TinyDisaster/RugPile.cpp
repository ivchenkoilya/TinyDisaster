#include "RugPile.h"
#include "Components/InstancedStaticMeshComponent.h"

ARugPile::ARugPile()
{
    Loops=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Wool"));
    SetRootComponent(Loops);
    Loops->SetMobility(EComponentMobility::Static);
    Loops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Loops->SetGenerateOverlapEvents(false);
    Loops->SetCanEverAffectNavigation(false);
    Loops->bAffectDistanceFieldLighting=false;
}
