#include "ThrowFringe.h"
#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

namespace TinyFringe
{
    constexpr double Step = 1.0 / 90.0;
    constexpr double Scale = 3600.0; // The room and its fabric UVs are authored in metres.
}

AThrowFringe::AThrowFringe()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bAllowTickOnDedicatedServer = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    Fabric = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Tassels"));
    SetRootComponent(Fabric);
    Fabric->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Fabric->SetGenerateOverlapEvents(false);
    Fabric->SetCanEverAffectNavigation(false);
}

void AThrowFringe::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || Roots.IsEmpty())
    {
        SetActorTickEnabled(false);
        return;
    }

    FRandomStream Random(18472);
    Threads.Reserve(Roots.Num());
    for (int32 Index = 0; Index < Roots.Num(); ++Index)
    {
        const FVector Root = Roots[Index];
        FThreadState& T = Threads.AddDefaulted_GetRef();
        T.Radius = Random.FRandRange(4.7f, 6.6f);
        T.Length = FMath::Clamp<double>(Random.FRandRange(210.f, 275.f), 1., FMath::Max(1., Root.Z - 16.));
        T.Phase = Random.FRandRange(0.f, 2.f * PI);
        T.Bind[0] = Root;
        // Neighbouring strands cross under the knot, then hang in irregular shallow waves.
        const double Sign = Index % 2 ? -1. : 1.;
        const double Lean = Random.FRandRange(-18.f, 20.f);
        for (int32 I = 1; I <= T.Links; ++I)
        {
            const double V = double(I) / T.Links;
            const double Wave = FMath::Sin(8. * V + T.Phase);
            const double Knot = FMath::Exp(-FMath::Square((V - .17) / .108));
            const FVector Target = Root + FVector(16. * Sign * Knot + V * Lean + 5. * Wave,
                6. * Sign * Knot + 6. * FMath::Cos(V * 12. + T.Phase), -V * T.Length);
            T.Bind[I] = T.Bind[I-1] + (Target - T.Bind[I-1]).GetSafeNormal() * (T.Length / T.Links);
        }
        for (int32 I = 0; I <= T.Links; ++I)
        {
            T.Point[I] = T.Last[I] = T.Bind[I];
            Bounds += T.Point[I];
        }
        T.FirstVertex = Positions.Num();
        DrawThread(T, true);
    }

    Fabric->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Surfaces/M_Linen.M_Linen")));
    Fabric->CreateMeshSection(0, Positions, Indices, Normals, UV, {}, Tangents, false);
    Indices.Reset();
    UV.Reset();
}

void AThrowFringe::Simulate(FThreadState& T, bool bNear)
{
    for (int32 I = 1; I <= T.Links; ++I)
    {
        const FVector Current = T.Point[I];
        const FVector Velocity = ((Current - T.Last[I]) * .957).GetClampedToMaxSize(13.);
        // Gravity in the miniature world and a weak spring to the original curled shape.
        const FVector Acceleration = FVector(0, 0, -2450.) + Air + (T.Bind[I] - Current) * 51.;
        T.Point[I] += Velocity + Acceleration * FMath::Square(TinyFringe::Step);
        T.Last[I] = Current;
    }

    for (int32 Pass = 0; Pass < 6; ++Pass)
    {
        for (int32 I = 1; I <= T.Links; ++I)
        {
            FVector& P = T.Point[I];
            FVector& Prev = T.Point[I-1];
            const FVector D = P - Prev;
            const FVector Error = D - D.GetSafeNormal() * (T.Length / T.Links);
            if (I > 1)
            {
                Prev += Error * .5;
                P -= Error * .5;
            }
            else
            {
                P -= Error;
            }
            P.Z = FMath::Max(P.Z, T.Radius);
            if (!bNear) continue;
            for (const FBody& Body : Bodies)
            {
                const FVector AxisPoint = Body.Centre + FVector(0., 0., FMath::Clamp(P.Z - Body.Centre.Z, -Body.HalfAxis, Body.HalfAxis));
                const FVector Offset = P - AxisPoint;
                const double Distance = Body.Radius + T.Radius + 2.;
                if (Offset.SizeSquared() < Distance * Distance)
                {
                    P = AxisPoint + Offset.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector) * Distance;
#if !UE_BUILD_SHIPPING
                    if (!bLoggedContact)
                    {
                        bLoggedContact = true;
                        UE_LOG(LogTemp, Display, TEXT("ThrowFringe first capsule contact at %s"), *P.ToCompactString());
                    }
#endif
                }
            }
        }
    }
}

void AThrowFringe::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Danger=ADisasterManager::Find(GetWorld());
    const float Flow=Danger?Danger->Life->Breeze():0.f;
    Air=UHouseLife::Gust()*Flow*(1750.+720.*FMath::Sin(GetWorld()->GetTimeSeconds()*4.1f));
    Bodies.Reset();
    const FTransform ToWorld = GetActorTransform();
    for (TActorIterator<ATinyCharacter> It(GetWorld()); It; ++It)
    {
        const UCapsuleComponent* Capsule = It->GetCapsuleComponent();
        const FVector Centre = ToWorld.InverseTransformPosition(Capsule->GetComponentLocation());
        if (Bounds.ComputeSquaredDistanceToPoint(Centre) > 450. * 450.) continue;
        const double Radius = Capsule->GetScaledCapsuleRadius();
        Bodies.Add(FBody{Centre, Capsule->GetScaledCapsuleHalfHeight() - Radius, Radius});
    }
    Accumulated = FMath::Min(Accumulated + DeltaSeconds, 6. * TinyFringe::Step);
    const int32 Steps = FMath::FloorToInt(Accumulated / TinyFringe::Step);
    if (!Steps) return;
    Accumulated -= Steps * TinyFringe::Step;

    bool bChanged = false;
    for (FThreadState& T : Threads)
    {
        bool bNear = false;
        for (const FBody& Body : Bodies)
        {
            if (FVector::DistSquared2D(T.Point[0], Body.Centre) < FMath::Square(Body.Radius + 69.))
            {
                bNear = true;
                break;
            }
        }
        if (!bNear && !T.bActive && Flow<=0) continue;
        for (int32 I = 0; I < Steps; ++I) Simulate(T, bNear);
        double SpeedSq = 0.;
        for (int32 I = 1; I <= T.Links; ++I)
            SpeedSq = FMath::Max(SpeedSq, FVector::DistSquared(T.Point[I], T.Last[I]));
        const bool bMoving = SpeedSq > .00032;
        if (bMoving || T.bActive)
        {
            DrawThread(T, false);
            bChanged = true;
        }
        T.bActive = bMoving;
    }
    if (bChanged) Fabric->UpdateMeshSection(0, Positions, Normals, {}, {}, Tangents);
}

void AThrowFringe::DrawThread(FThreadState& T, bool bCreate)
{
    int32 Cursor = T.FirstVertex;
    // Every band has a seam duplicate. Only positions and the tangent frame change after spawn.
    auto Ring = [&](const FVector& Centre, const FVector& Axis, FVector& Across, double Radius,
                    double Twist, double V, int32 Sides, bool bStart)
    {
        Across = (Across - Axis * (Axis | Across)).GetSafeNormal();
        if (Across.IsNearlyZero())
        {
            FVector Other;
            Axis.FindBestAxisVectors(Across, Other);
        }
        const FVector Side = Axis ^ Across;
        for (int32 J = 0; J <= Sides; ++J, ++Cursor)
        {
            const double U = double(J) / Sides;
            const double A = 2. * PI * U;
            const FVector Radial = Across * FMath::Cos(A) + Side * FMath::Sin(A);
            const FVector Around = Axis ^ Radial;
            const double Helix = 3. * A + Twist;
            const double Ridge = Sides > 5 ? .15 : .035;
            const FVector P = Centre + Radial * Radius * (1. + Ridge * FMath::Cos(Helix));
            const FVector N = (Radial + Around * (3. * Ridge * FMath::Sin(Helix))).GetSafeNormal();
            const FProcMeshTangent Tangent(Axis ^ N, false);
            if (bCreate)
            {
                Positions.Add(P);
                Tangents.Add(Tangent);
                Normals.Add(N);
                UV.Add(FVector2D(U * 2. * PI * T.Radius / TinyFringe::Scale, V * T.Length / TinyFringe::Scale + .04 * T.Phase));
                if (!bStart && J > 0)
                {
                    const int32 Prev = Cursor - Sides - 1;
                    Indices.Append({Prev - 1, Cursor - 1, Cursor, Prev - 1, Cursor, Prev});
                }
            }
            else
            {
                Positions[Cursor] = P;
                Normals[Cursor] = N;
                Tangents[Cursor] = Tangent;
            }
        }
    };

    FVector Across = FVector::ForwardVector;
    constexpr int32 Rings = 32;
    for (int32 J = 0; J <= Rings; ++J)
    {
        const double V = double(J) / Rings;
        const double Sample = V * 14.;
        const int32 K = FMath::FloorToInt(Sample);
        const FVector Centre = FMath::Lerp(T.Point[K], T.Point[K+1], Sample - K);
        const FVector Axis = (T.Point[K+1] - T.Point[FMath::Max(K-1, 0)]).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
        const double Knot = FMath::Exp(-FMath::Square((V-.12) / .061)) + .77 * FMath::Exp(-FMath::Square((V-.93) / .047));
        const double Radius = T.Radius * (1. + .58 * Knot + .065 * FMath::Sin(T.Phase + V * 41.));
        Ring(Centre, Axis, Across, Radius, T.Phase + V * 49., V * .875, 9, J == 0);
    }
    // Split the tail just below the binding. Each ply splays and tapers separately.
    for (int32 Ply = 0; Ply < 3; ++Ply)
    {
        FVector Frame = Across;
        for (int32 J = 0; J <= 5; ++J)
        {
            const double V = double(J) / 5.;
            const double Sample = V * (1.73 + .25 * FMath::Sin(T.Phase + Ply));
            const int32 K = 14 + FMath::FloorToInt(Sample);
            const FVector Axis = (T.Point[K+1] - T.Point[K]).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
            const double A = T.Phase + Ply * (2. * PI / 3.) + V * .95;
            const FVector Offset = Frame * FMath::Cos(A) + (Axis ^ Frame) * FMath::Sin(A);
            const FVector Centre = FMath::Lerp(T.Point[K], T.Point[K+1], Sample - FMath::FloorToDouble(Sample))
                + Offset * (T.Radius * (.45 + V * .88));
            Ring(Centre, Axis, Frame, T.Radius * (.55 - .51 * V * V), A, .875 + V * .125, 5, J == 0);
        }
    }
}
