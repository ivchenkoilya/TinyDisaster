#include "RugPile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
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

void ARugPile::BeginPlay()
{
    Super::BeginPlay();
    if(GetNetMode()==NM_DedicatedServer)return;
    auto* Fabric=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Pop/M_Twill.M_Twill"));
    auto* Nap=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pop/SM_Nap.SM_Nap"));
    if(!Fabric||!Nap)return;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* C=It->GetStaticMeshComponent();
        if(!C->GetStaticMesh()||C->GetStaticMesh()->GetFName()!=TEXT("AreaRug"))continue;
        C->SetMaterial(0,Fabric);
    }

    // Preserve the artist's tiling, including any manually removed tiles. The
    // original level is static, so replace the render component at play time.
    const int32 Count=Loops->GetInstanceCount();
    TArray<FTransform> Tiles;
    Tiles.Reserve(Count);
    for(int32 I=0;I<Count;++I)
    {
        FTransform Tile;
        if(Loops->GetInstanceTransform(I,Tile))Tiles.Add(Tile);
    }
    Loops->SetCastShadow(false);
    Loops->SetVisibility(false,false);
    auto* Fibres=NewObject<UInstancedStaticMeshComponent>(this);
    Fibres->SetupAttachment(Loops);
    Fibres->SetMobility(EComponentMobility::Static);
    Fibres->SetStaticMesh(Nap);
    Fibres->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Fibres->SetGenerateOverlapEvents(false);
    Fibres->SetCanEverAffectNavigation(false);
    Fibres->SetCastShadow(false);
    Fibres->bAffectDistanceFieldLighting=false;
    Fibres->SetCullDistances(960,1480);
    Fibres->AddInstances(Tiles,false,false,false);
    Fibres->RegisterComponent();
}
