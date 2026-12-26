#include "ExplorerVisual.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"

namespace TDExplorer
{
#include "../../Art/Explorer/ExplorerPose.inl"

    static FQuat Decode(const FSample& Sample, int32 Joint)
    {
        const auto& Q = Sample.Q[Joint];
        return FQuat(Q[0],Q[1],Q[2],Q[3]).GetNormalized();
    }

    static FVector Pelvis(const FSample& Sample)
    {
        return FVector(Sample.X, Sample.Y, Sample.Z) * .01;
    }

    struct FCycle
    {
        const FSample& A;
        const FSample& B;
        float Alpha;

        FQuat Rotation(int32 Joint) const
        {
            return FQuat::Slerp(Decode(A,Joint), Decode(B,Joint), Alpha);
        }

        FVector Position() const
        {
            return FMath::Lerp(Pelvis(A), Pelvis(B), Alpha);
        }
    };

    template<int32 Size>
    static FCycle SampleAt(const FSample (&Data)[Size], float Phase)
    {
        const float Frame = Phase * Size;
        const int32 Key = FMath::FloorToInt(Frame);
        return {Data[Key % Size], Data[(Key+1) % Size], Frame-Key};
    }
}

UExplorerVisual::UExplorerVisual()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UExplorerVisual::SetStyle(int32 Slot)
{
    const int32 NewStyle = FMath::Clamp(Slot, 0, 3);
    if (Body && (NewStyle != Style || !Body->GetNumOverrideMaterials()))
    {
        const FString Path = FString::Printf(TEXT("/Game/Explorer/M_Explorer_%d.M_Explorer_%d"),NewStyle,NewStyle);
        if (UMaterialInterface* Outfit = LoadObject<UMaterialInterface>(nullptr,*Path))
        {
            Body->SetMaterial(0,Outfit);
        }
    }
    Style = NewStyle;
}

void UExplorerVisual::SetFirstPerson(bool bEnabled)
{
    bFirstPerson = bEnabled;
    if (Body)
    {
        Body->SetOwnerNoSee(bFirstPerson);
    }
}

void UExplorerVisual::BeginPlay()
{
    Super::BeginPlay();
    if (!GetOwner() || GetOwner()->GetNetMode() == NM_DedicatedServer)
    {
        SetComponentTickEnabled(false);
        return;
    }
    USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Explorer/SK_Explorer.SK_Explorer"));
    if (!Mesh)
    {
        UE_LOG(LogTemp, Error, TEXT("Missing SK_Explorer. Run Art/Explorer/import_explorer.py."));
        SetComponentTickEnabled(false);
        return;
    }
    const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
    const int32 Hips = Ref.FindBoneIndex(TEXT("Hips"));
    const int32 Head = Ref.FindBoneIndex(TEXT("Head"));
    const int32 Right = Ref.FindBoneIndex(TEXT("RightArm"));
    const int32 Left = Ref.FindBoneIndex(TEXT("LeftArm"));
    if (FMath::Min(FMath::Min(Hips,Head),FMath::Min(Right,Left)) < 0)
    {
        UE_LOG(LogTemp, Error, TEXT("Explorer reference skeleton is incompatible."));
        SetComponentTickEnabled(false);
        return;
    }
    RestPose = Ref.GetRefBonePose();
    for (int32 I = 0; I < RestPose.Num(); ++I)
    {
        const int32 Parent = Ref.GetParentIndex(I);
        if (Parent != INDEX_NONE)
        {
            RestPose[I] *= RestPose[Parent];
        }
        const FName Bone = Ref.GetBoneName(I);
        const FString Name = Bone.ToString();
        int32 Index = INDEX_NONE;
        for (int32 J = 0; J < TDExplorer::NumJoints; ++J)
        {
            if (Bone == TDExplorer::Joints[J]) { Index = J; break; }
        }
        JointIndices.Add(Index);
        ArmMask.Add(Name.EndsWith(TEXT("Arm")) || Name.EndsWith(TEXT("Hand")));
    }
    const FVector Side = RestPose[Right].GetLocation() - RestPose[Left].GetLocation();
    MeshBasis = FRotationMatrix::MakeFromZY(FVector::UpVector, Side).ToQuat();
    ModelScale = 55.9162f / FMath::Max(.01f,float(RestPose[Head].GetLocation().Z - RestPose[Hips].GetLocation().Z));
    Origin = MeshBasis.UnrotateVector(RestPose[Hips].GetLocation()) * ModelScale;
    UE_LOG(LogTemp, Display, TEXT("Explorer rig %d bones, scale %.3f, source yaw %.1f"), RestPose.Num(), ModelScale, MeshBasis.Rotator().Yaw);

    Body = NewObject<UPoseableMeshComponent>(GetOwner());
    Body->SetupAttachment(this);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCanEverAffectNavigation(false);
    Body->SetSkinnedAssetAndUpdate(Mesh);
    Body->SetRelativeScale3D(FVector(ModelScale));
    Body->SetRelativeRotation(MeshBasis.Inverse());
    Body->SetCastShadow(true);
    Body->SetCastHiddenShadow(true);
    Body->SetBoundsScale(1.5f);
    Body->RegisterComponent();
    SetFirstPerson(bFirstPerson);
    SetStyle(Style);
    EvaluatePose(0.f);
}

void UExplorerVisual::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Dt,TickType,TickFunction);
    EvaluatePose(Dt);
}

void UExplorerVisual::EvaluatePose(float Dt)
{
    using namespace TDExplorer;
    const ACharacter* Hero = Cast<ACharacter>(GetOwner());
    if (!Body || !Hero || Body->BoneSpaceTransforms.Num() != RestPose.Num())
    {
        return;
    }

    const FVector Velocity = Hero->GetVelocity();
    const float Speed = Velocity.Size2D();
    const bool bAirborne = Hero->GetCharacterMovement()->IsFalling();
    const float StandHeight = Hero->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const float TargetLow = FMath::Clamp((90.f - StandHeight) / 33.f, 0.f, 1.f);
    LowWeight = Dt > 0.f ? FMath::FInterpTo(LowWeight, TargetLow, Dt, 20.f) : TargetLow;
    Motion = FMath::FInterpTo(Motion, FMath::Clamp(Speed / 110.f, 0.f, 1.f), Dt, 13.f);
    Run = FMath::FInterpTo(Run, FMath::Clamp((Speed - 340.f) / 320.f, 0.f, 1.f), Dt, 9.f);
    Air = FMath::FInterpTo(Air, bAirborne ? 1.f : 0.f, Dt, 12.f);
    Hold = FMath::FInterpTo(Hold, bCarrying ? 1.f : 0.f, Dt, 11.f);
    Rest = FMath::Fmod(Rest + Dt * 2.8f, 2.f * UE_PI);
    const bool bReverse = FVector::DotProduct(Velocity, Hero->GetActorForwardVector()) < -.3 * Speed;
    const float Stride = FMath::Lerp(FMath::Lerp(205.f, 340.f, Run), 128.f, LowWeight);
    Phase += (bReverse ? -1.f : 1.f) * Dt * (1.f - Air) * Speed / Stride;
    Phase -= FMath::FloorToFloat(Phase);

    const FCycle Walking = SampleAt(Walk, Phase);
    const FCycle Running = SampleAt(TDExplorer::Run, Phase);
    const FCycle Crawling = SampleAt(Crawl, Phase);
    FVector Center = FMath::Lerp(Pelvis(Idle), FMath::Lerp(Walking.Position(), Running.Position(), Run), Motion);
    Center = FMath::Lerp(Center, FMath::Lerp(Pelvis(Low), Crawling.Position(), Motion), LowWeight);
    Center = FMath::Lerp(Center, Pelvis(Jump), Air);
    Center.Z += .4 * (1.f - Motion) * FMath::Sin(Rest) - StandHeight;
    Body->SetRelativeLocation(Center - Origin);

    // Restore imported parent axes from sampled component-space rotation offsets.
    const FReferenceSkeleton& Ref = Body->GetSkinnedAsset()->GetRefSkeleton();
    TArray<FQuat,TInlineAllocator<32>> Absolute;
    Absolute.Reserve(RestPose.Num());
    for (int32 I = 0; I < RestPose.Num(); ++I)
    {
        const int32 Parent = Ref.GetParentIndex(I);
        const int32 Joint = JointIndices[I];
        const FQuat ParentQ = Parent < 0 ? FQuat::Identity : Absolute[Parent];
        if (Joint == INDEX_NONE)
        {
            Absolute.Add(ParentQ * Body->BoneSpaceTransforms[I].GetRotation());
            continue;
        }
        const FQuat Standing = FQuat::Slerp(Decode(Idle, Joint),
            FQuat::Slerp(Walking.Rotation(Joint), Running.Rotation(Joint), Run), Motion);
        const FQuat Crouched = FQuat::Slerp(Decode(Low, Joint), Crawling.Rotation(Joint), Motion);
        FQuat Delta = FQuat::Slerp(FQuat::Slerp(Standing, Crouched, LowWeight), Decode(Jump, Joint), Air);
        if (ArmMask[I])
        {
            Delta = FQuat::Slerp(Delta, Decode(Carry, Joint), Hold);
        }
        static const FName HeadName(TEXT("Head"));
        if (Joints[Joint] == HeadName)
        {
            const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(Hero->GetBaseAimRotation().Pitch), -45.f, 45.f);
            Delta = FRotator(Pitch * .58f, 0, 0).Quaternion() * Delta;
        }
        const FQuat GlobalQ = MeshBasis * Delta * MeshBasis.Inverse() * RestPose[I].GetRotation();
        Absolute.Add(GlobalQ);
        Body->BoneSpaceTransforms[I].SetRotation((ParentQ.Inverse() * GlobalQ).GetNormalized());
    }
    Body->MarkRefreshTransformDirty();
}
