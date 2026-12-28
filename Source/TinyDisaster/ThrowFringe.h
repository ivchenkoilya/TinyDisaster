#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "ThrowFringe.generated.h"

/** Cosmetic, client-side tassels. The map supplies one local anchor per edge stitch. */
UCLASS()
class TINYDISASTER_API AThrowFringe : public AActor
{
    GENERATED_BODY()

public:
    AThrowFringe();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditAnywhere, Category="Throw")
    TArray<FVector> Roots;

private:
    UPROPERTY(VisibleAnywhere, Category="Throw")
    TObjectPtr<UProceduralMeshComponent> Fabric;

    struct FThreadState
    {
        static constexpr int32 Links = 16;
        FVector Point[Links+1];
        FVector Last[Links+1];
        FVector Bind[Links+1];
        double Radius = 0;
        double Phase = 0;
        double Length = 0;
        int32 FirstVertex = 0;
        bool bActive = false;
    };

    struct FBody
    {
        FVector Centre;
        double HalfAxis;
        double Radius;
    };

    FVector Air=FVector::ZeroVector;
    TArray<FThreadState> Threads;
    TArray<FBody> Bodies;
    TArray<FVector> Positions;
    TArray<FVector> Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<FVector2D> UV;
    TArray<int32> Indices;
    FBox Bounds = FBox(ForceInit);
    double Accumulated = 0;
    bool bLoggedContact = false;

    void DrawThread(FThreadState& Thread, bool bCreate);
    void Simulate(FThreadState& Thread, bool bNear);
};
