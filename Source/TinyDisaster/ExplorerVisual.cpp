#include "ExplorerVisual.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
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
        int32 Index = INDEX_NONE;
        for (int32 J = 0; J < TDExplorer::NumJoints; ++J)
        {
            if (Bone == TDExplorer::Joints[J]) { Index = J; break; }
        }
        JointIndices.Add(Index);
        TorsoMask.Add(Bone == TEXT("Spine02") || Bone == TEXT("Spine01") || Bone == TEXT("Spine") ||
                      Bone == TEXT("LeftShoulder") || Bone == TEXT("RightShoulder") || Bone == TEXT("neck"));
    }
    UpperArms[0] = Left;
    UpperArms[1] = Right;
    Forearms[0] = Ref.FindBoneIndex(TEXT("LeftForeArm"));
    Forearms[1] = Ref.FindBoneIndex(TEXT("RightForeArm"));
    Wrists[0] = Ref.FindBoneIndex(TEXT("LeftHand"));
    Wrists[1] = Ref.FindBoneIndex(TEXT("RightHand"));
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
    const ATinyCharacter* Hero = Cast<ATinyCharacter>(GetOwner());
    if (!Body || !Hero || Body->BoneSpaceTransforms.Num() != RestPose.Num())
    {
        return;
    }

    // A casualty lies across the carrier's shoulders, directly in front of
    // the eyes in first person. Suppress only that client's local render.
    const auto* Carrier=Hero->Carrier.Get();
    const bool HidePatient=IsValid(Carrier)&&Carrier->IsLocallyControlled()&&
        Carrier->Explorer&&Carrier->Explorer->bFirstPerson;
    if(Body->bHiddenInGame!=HidePatient)Body->SetHiddenInGame(HidePatient);
    const auto* Climber=Hero->Climb.Get();
    const auto* State=GetWorld()->GetGameState();
    const double Now=State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
    GlideWeight=FMath::FInterpConstantTo(GlideWeight,Hero->bGliding?1.f:0.f,Dt,4.f);
    BalanceWeight=FMath::FInterpConstantTo(BalanceWeight,Hero->bBalancing?1.f:0.f,Dt,4.f);
    AssistWeight=FMath::FInterpConstantTo(AssistWeight,Hero->AssistUntil>Now?1.f:0.f,Dt,6.f);
    LiftWeight=FMath::FInterpConstantTo(LiftWeight,Hero->Casualty?1.f:0.f,Dt,4.f);
    const bool Ascending=Climber && Climber->IsClimbing();
    ClimbWeight=FMath::FInterpConstantTo(ClimbWeight,Ascending?1.f:0.f,Dt,7.f);
    if(Ascending)
    {
        ClimbPhase=Climber->GetPhase();
        ClimbMantle=Climber->IsMantling();
    }
    const float Cling=FMath::SmoothStep(0.f,1.f,ClimbWeight);
    const float Cycle=ClimbPhase*2.f*UE_PI;
    const float Push=ClimbMantle?FMath::Sin(ClimbPhase*UE_PI):0.f;
    const FVector Velocity = Hero->GetVelocity();
    const float Speed = Velocity.Size2D();
    const bool bAirborne = Hero->GetCharacterMovement()->IsFalling();
    const float StandHeight = Hero->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    // Work in actor space, with height measured from the soles, so the reach
    // follows the replicated prop even if the capsule changes mid-pickup.
    const ATinyItem* Item = Hero->Carry.Get();
    const bool bGripping = bCarrying && IsValid(Item) && Item->Body && Item->Body->GetStaticMesh();
    const bool Paired=bGripping&&IsValid(Item->Assistant)&&IsValid(Item->Holder);
    FVector CargoAxis=FVector::ZeroVector;
    if (bGripping)
    {
        const FTransform Local = Item->Body->GetComponentTransform().GetRelativeTransform(GetComponentTransform());
        const FBox PropBounds = Item->Body->GetStaticMesh()->GetBoundingBox().TransformBy(Local);
        GripRadius = PropBounds.GetExtent();
        GripPosition = PropBounds.GetCenter() + FVector(0,0,StandHeight);
        if(Paired)
        {
            // In a shared lift each player reaches for their own end cap.
            // Retain the free arm's gait when walking side by side.
            CargoAxis=Local.GetRotation().GetForwardVector()*(Item->Holder==Hero?1.:-1.);
            const double HalfLength=Item->Body->GetStaticMesh()->GetBounds().BoxExtent.X;
            GripPosition-=CargoAxis*FMath::Max(0.,HalfLength-8.);
        }
    }
    Hold = FMath::FInterpConstantTo(Hold, bGripping ? 1.f : 0.f, Dt, bGripping ? 6.f : 4.5f);
    const float GripWeight = FMath::SmoothStep(0.f, 1.f, Hold);
    const float Bend = GripWeight * (1.f - FMath::SmoothStep(30.f, 98.f, float(GripPosition.Z)));
    const float TargetLow = FMath::Max3(Bend,AssistWeight, FMath::Clamp((90.f - StandHeight) / 33.f, 0.f, 1.f));
    LowWeight = Dt > 0.f ? FMath::FInterpTo(LowWeight, TargetLow, Dt, 17.f) : TargetLow;
    Motion = FMath::FInterpTo(Motion, FMath::Clamp(Speed / 110.f, 0.f, 1.f), Dt, 13.f);
    Run = FMath::FInterpTo(Run, FMath::Clamp((Speed - 340.f) / 320.f, 0.f, 1.f), Dt, 9.f);
    Air = FMath::FInterpTo(Air, bAirborne ? 1.f : 0.f, Dt, 12.f);
    const float SideSpeed=FVector::DotProduct(Velocity,Hero->GetActorRightVector());
    Bank=FMath::FInterpTo(Bank,FMath::Clamp(SideSpeed/550.f,-1.f,1.f)*(1.f-Cling),Dt,9.f);
    if(!bAirborne && PreviousVerticalSpeed < -185.)
        LandWeight=FMath::Clamp(float(-PreviousVerticalSpeed/535.),0.f,1.f);
    PreviousVerticalSpeed=Velocity.Z;
    LandWeight=FMath::FInterpTo(LandWeight,0.f,Dt,11.f);
    Rest = FMath::Fmod(Rest + Dt * 2.8f, 2.f * UE_PI);
    const bool bReverse = FVector::DotProduct(Velocity, Hero->GetActorForwardVector()) < -.3 * Speed;
    const float Stride = FMath::Lerp(FMath::Lerp(205.f, 340.f, Run), 94.f, LowWeight);
    Phase += (bReverse ? -1.f : 1.f) * Dt * (1.f - Air) * Speed / Stride;
    Phase -= FMath::FloorToFloat(Phase);

    const FCycle Walking = SampleAt(Walk, Phase);
    const FCycle Running = SampleAt(TDExplorer::Run, Phase);
    const FCycle Crawling = SampleAt(Crawl, Phase);
    FVector Center = FMath::Lerp(Pelvis(Idle), FMath::Lerp(Walking.Position(), Running.Position(), Run), Motion);
    Center = FMath::Lerp(Center, FMath::Lerp(Pelvis(Low), Crawling.Position(), Motion), LowWeight);
    Center = FMath::Lerp(Center, Pelvis(Jump), Air);
    // At half flexion the leg projects farther down than the linear
    // interpolation of the two hip heights. Keep both boots above the floor.
    Center.Z += (1.f-Air) * LowWeight * (1.f-LowWeight) * 42.f;
    Center.Z += .4 * (1.f - Motion) * FMath::Sin(Rest) - StandHeight;
    Center.Z-=Cling*(8.f+Push*15.f+2.7f*FMath::Cos(Cycle*2.f));
    Center.X+=Cling*3.f;
    Center.Z-=LandWeight*3.5f;
    Center.Y+=Bank*1.85f;
    Body->SetRelativeLocation(Center - Origin);

    // Restore imported parent axes from sampled component-space rotation offsets.
    const FReferenceSkeleton& Ref = Body->GetSkinnedAsset()->GetRefSkeleton();
    TArray<FQuat,TInlineAllocator<32>> Absolute;
    Absolute.Reserve(RestPose.Num());
    TArray<FVector,TInlineAllocator<32>> Points;
    Points.Reserve(RestPose.Num());
    for (int32 I = 0; I < RestPose.Num(); ++I)
    {
        const int32 Parent = Ref.GetParentIndex(I);
        const int32 Joint = JointIndices[I];
        const FQuat ParentQ = Parent < 0 ? FQuat::Identity : Absolute[Parent];
        const FVector Offset = Body->BoneSpaceTransforms[I].GetLocation();
        Points.Add(Parent < 0 ? Offset : Points[Parent] + ParentQ.RotateVector(Offset * RestPose[Parent].GetScale3D()));
        if (Joint == INDEX_NONE)
        {
            Absolute.Add(ParentQ * Body->BoneSpaceTransforms[I].GetRotation());
            continue;
        }
        const FQuat Standing = FQuat::Slerp(Decode(Idle, Joint),
            FQuat::Slerp(Walking.Rotation(Joint), Running.Rotation(Joint), Run), Motion);
        const FQuat Crouched = FQuat::Slerp(Decode(Low, Joint), Crawling.Rotation(Joint), Motion);
        FQuat Delta = FQuat::Slerp(FQuat::Slerp(Standing, Crouched, LowWeight), Decode(Jump, Joint), Air);
        static const FName HeadName(TEXT("Head"));
        if (TorsoMask[I])
        {
            Delta = FRotator(-GripWeight * (9.f + Bend * 13.f)-4.f*LandWeight-LiftWeight*13.f-AssistWeight*14.f,
                0,Bank*3.2f+BalanceWeight*4.f*FMath::Sin(Rest*1.7f)).Quaternion() * Delta;
        }
        if (Joints[Joint] == HeadName)
        {
            const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(Hero->GetBaseAimRotation().Pitch), -45.f, 45.f);
            Delta = FRotator(Pitch * .50f - Bend * 17.f, 0, 0).Quaternion() * Delta;
        }
        if(Cling>0)
        {
            const FName Name=Joints[Joint];
            static const FName LHip(TEXT("LeftUpLeg")), RHip(TEXT("RightUpLeg"));
            static const FName LShin(TEXT("LeftLeg")), RShin(TEXT("RightLeg"));
            static const FName LBoot(TEXT("LeftFoot")), RBoot(TEXT("RightFoot"));
            const float Side=(Name==LHip || Name==LShin || Name==LBoot)?-1.f:1.f;
            const float Flex=.5f+.5f*Side*FMath::Sin(Cycle);
            float Target=0.f;
            bool Modify=true;
            if(Name==LHip||Name==RHip)Target=19.f+46.f*Flex+Push*14.f;
            else if(Name==LShin||Name==RShin)Target=-9.f-19.f*Flex;
            else if(Name==LBoot||Name==RBoot)Target=-8.f+7.f*Flex;
            else if(TorsoMask[I])Target=-6.f-16.f*Push;
            else if(Name==HeadName)Target=16.f*(1.f-Push);
            else Modify=false;
            if(Modify)Delta=FQuat::Slerp(Delta,FRotator(Target,0,0).Quaternion()*Decode(Idle,Joint),Cling);
        }
        const FQuat GlobalQ = MeshBasis * Delta * MeshBasis.Inverse() * RestPose[I].GetRotation();
        Absolute.Add(GlobalQ);
        Body->BoneSpaceTransforms[I].SetRotation((ParentQ.Inverse() * GlobalQ).GetNormalized());
    }
    // Two-bone solve with outward elbows. Never scale bones to reach a
    // distant item. Preserve the previous contact briefly on release.
    const float Special=FMath::Max(FMath::Max3(GlideWeight,AssistWeight,LiftWeight),BalanceWeight*(1.f-GripWeight));
    for (int32 Arm = 0; (GripWeight > 0.f || Cling > 0.f || Special>0.f) && Arm < 2; ++Arm)
    {
        const int32 U = UpperArms[Arm], F = Forearms[Arm], W = Wrists[Arm];
        if (F < 0 || W < 0 || Ref.GetParentIndex(F) != U || Ref.GetParentIndex(W) != F) continue;
        const double Side = Arm == 0 ? -1. : 1.;
        const FVector Upper = MeshBasis.UnrotateVector(RestPose[F].GetLocation() - RestPose[U].GetLocation()) * ModelScale;
        const FVector Lower = MeshBasis.UnrotateVector(RestPose[W].GetLocation() - RestPose[F].GetLocation()) * ModelScale;
        const double A = Upper.Size(), B = Lower.Size();
        const FVector Shoulder = MeshBasis.UnrotateVector(Points[U]) * ModelScale + Center - Origin + FVector(0,0,StandHeight);
        const double Width = FMath::Clamp(GripRadius.Y * .65 + 4., 7., 23.);
        FVector GripTarget = GripPosition + FVector(-FMath::Clamp(GripRadius.X * .58, 3., 17.) - 8.,
            Side * Width, -FMath::Clamp(GripRadius.Z * .56, 1., 13.));
        float Grip=GripWeight;
        if(Paired)
        {
            const float SideBySide=FMath::SmoothStep(.32f,.78f,float(FMath::Abs(CargoAxis.Y)));
            if(CargoAxis.Y*Side<0.)Grip*=1.f-SideBySide;
            const FVector Cross=FVector::CrossProduct(FVector::UpVector,CargoAxis).GetSafeNormal2D();
            GripTarget=GripPosition+Cross*(Side*17.*(1.-SideBySide))+FVector(0,0,-16.);
        }
        // Each arm reaches a rung half a stride before its opposite boot.
        // Keep the right arm under cargo while the other hand climbs.
        const float Hand=Cling*(Arm==1?1.f-GripWeight:1.f);
        const float Influence=FMath::Max3(Grip,Hand,Special);
        if(Influence<.0001f)continue;
        const float Stroke=Side*FMath::Cos(Cycle);
        const FVector Rung=ClimbMantle?FVector(46.+Push*7.,Side*21.,161.-Push*42.):
            FVector(44.+4.*FMath::Sin(Cycle)*Side,Side*22.,151.+25.*Stroke);
        FVector Contact=FMath::Lerp(GripTarget,Rung,double(FMath::Clamp(Hand/Influence,0.f,1.f)));
        if(Climber&&Climber->IsOnLine())Contact.Y=Side*5.;
        if(Special>0.f)
        {
            const FVector Pose=GlideWeight>0.f?FVector(16.,Side*44.,186.):
                LiftWeight>0.f?FVector(27.,Side*35.,138.):
                AssistWeight>0.f?FVector(77.,Side*12.,57.):
                FVector(8.,Side*85.,137.+Side*9.*FMath::Cos(Rest*1.7f));
            Contact=FMath::Lerp(Contact,Pose,double(Special/Influence));
        }
        const FVector Reach = Contact - Shoulder;
        const FVector Direction = Reach.GetSafeNormal();
        if (Direction.IsNearlyZero() || FMath::Min(A,B) < 1.) continue;
        const double Distance = FMath::Clamp(Reach.Size(), FMath::Abs(A-B) + 5., A+B-.35);
        const double Along = (A*A - B*B + Distance*Distance) / (2.*Distance);
        const FVector Pole = FVector::VectorPlaneProject(FVector(-.72, Side*.65, -1.), Direction).GetSafeNormal();
        const FVector Elbow = Along * Direction + Pole * FMath::Sqrt(FMath::Max(0., A*A-Along*Along));
        const FVector Fore = Distance * Direction - Elbow;
        const FQuat UpperQ = FQuat::FindBetweenVectors(Upper, Elbow);
        const FQuat ForeQ = FQuat::FindBetweenVectors(Lower, Fore);
        const FVector Fingers(.38, Side*.23, -.90);
        const FVector Palm(1., -Side*.26, .18 - .45*Bend);
        const FQuat HandQ = FQuat::FindBetweenVectors(ForeQ.RotateVector(Fingers), Palm) * ForeQ;
        auto SetReach = [&](int32 Bone, const FQuat& Q)
        {
            const FQuat TargetQ = MeshBasis * Q * MeshBasis.Inverse() * RestPose[Bone].GetRotation();
            Absolute[Bone] = FQuat::Slerp(Absolute[Bone], TargetQ, Influence);
            const FQuat LocalQ = Absolute[Ref.GetParentIndex(Bone)].Inverse() * Absolute[Bone];
            Body->BoneSpaceTransforms[Bone].SetRotation(LocalQ.GetNormalized());
        };
        SetReach(U,UpperQ);
        SetReach(F,ForeQ);
        SetReach(W,HandQ);
    }
    SolveFall(Dt,*Hero,Center);
    Body->MarkRefreshTransformDirty();
}

// The imported poseable mesh has no physics asset. A constrained particle
// rig drives the same skin on every peer. The server still owns the capsule,
// damage, carrier and wake time. Pose variations cannot push gameplay objects.
void UExplorerVisual::SolveFall(float Dt,const ATinyCharacter& Hero,FVector Center)
{
    using namespace TDExplorer;
    const bool Collapse=Hero.IsDown()||Hero.IsStunned();
    if(!Collapse&&!bLimp&&FallBlend<=0.f)return;
    const FReferenceSkeleton& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
    const bool Transport=IsValid(Hero.Carrier);
    constexpr float Step=1.f/90.f;
    if(Collapse&&!bLimp)
    {
        TinyAudio::At(GetOwner(),TEXT("Tumble"),.66f);
        Particles.Reset();
        Particles.SetNum(NumJoints);
        const FVector Impact=GetComponentQuat().UnrotateVector(Hero.Knockback);
        const FVector Tilt=Impact.SizeSquared2D()>100.?Impact.GetSafeNormal2D():FVector(-1.,.17,0.);
        TArray<FTransform,TInlineAllocator<32>> Initial;
        for(int32 I=0;I<RestPose.Num();++I)
        {
            const int32 Parent=Ref.GetParentIndex(I);
            Initial.Add(Body->BoneSpaceTransforms[I]);
            if(Parent!=INDEX_NONE)Initial[I]*=Initial[Parent];
            const int32 Joint=JointIndices[I];
            if(Joint==INDEX_NONE)continue;
            auto& Node=Particles[Joint];
            Node.Bone=I;
            Node.Bind=MeshBasis.UnrotateVector(RestPose[I].GetLocation())*ModelScale-Origin;
            Node.P=MeshBasis.UnrotateVector(Initial[I].GetLocation())*ModelScale-Origin+Center;
            Node.Previous=Node.P-(Tilt*(96.+Node.Bind.Z*2.4)+FVector(0,0,FMath::Max(-260.,Impact.Z)))*Step;
        }
        FallTime=FallRemainder=0.f;
    }
    bLimp=Collapse;
    if(Particles.Num()!=NumJoints||Particles.ContainsByPredicate([](const FParticle& P){return P.Bone==INDEX_NONE;}))return;
    const float Blend=FallBlend=FMath::FInterpConstantTo(FallBlend,Collapse?1.f:0.f,Dt,Collapse?8.f:3.9f);
    if(Blend<=0.f){Particles.Reset();return;}
    // Joint order is exported with ExplorerPose.inl. Parent links preserve
    // lengths, crossed torso braces hold shoulder width and limit twist.
    enum : int32 { Hip=0, LThigh=1, LKnee=2, LFoot=3, RThigh=5, RKnee=6, RFoot=7,
        LArm=13, LElbow=14, LHand=15, Neck=16, Head=17, RArm=21, RElbow=22, RHand=23 };
    const bool Airborne=Hero.GetCharacterMovement()->IsFalling();
    if(Transport)
    {
        const FQuat Across=FRotator(0,0,90).Quaternion();
        for(auto& Node:Particles)
        {
            const double Sag=FMath::Square(Node.Bind.Z)*.006;
            Node.P=Across.RotateVector(Node.Bind)+FVector(4.,-7.,26.-Sag);
            Node.Previous=Node.P;
        }
        FallTime=0.f;
    }
    else if(Collapse&&(FallTime<2.4f||Airborne))
    {
        FallTime=Airborne?0.f:FallTime+Dt;
        FallRemainder+=FMath::Min(Dt,.085f);
        const double Ground=-Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const auto ToWorld=GetComponentTransform();
        const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
        FCollisionQueryParams Ignore(SCENE_QUERY_STAT(TinyFall),false,&Hero);
        for(int32 J=0;J<NumJoints;++J)
        {
            auto& Particle=Particles[J];
            const FVector P=ToWorld.TransformPosition(FVector(Particle.P.X,Particle.P.Y,Ground));
            FHitResult Hit;
            const double Radius=(J==Hip||J==Head||J==Neck)?17.:(J==LArm||J==RArm?11.:7.);
            double Floor=Ground;
            if(GetWorld()->LineTraceSingleByObjectType(Hit,P+FVector(0,0,80.),P-FVector(0,0,130.),Solid,Ignore))
                Floor+=Hit.ImpactPoint.Z-P.Z;
            Particle.Floor=Floor+Radius;
        }
        const auto Link=[this](int32 A,int32 B,double Weight,double Minimum=1.)
        {
            const double Span=FVector::Dist(Particles[A].Bind,Particles[B].Bind);
            FVector D=Particles[B].P-Particles[A].P;
            const double Length=D.Size();
            if(Length<.001)return;
            const FVector Bias=D*((Length-FMath::Clamp(Length,Span*Minimum,Span))*.5*Weight/Length);
            Particles[B].P-=Bias;
            Particles[A].P+=Bias;
        };
        while(FallRemainder>=Step)
        {
            FallRemainder-=Step;
            for(auto& Node:Particles)
            {
                const FVector Speed=(Node.P-Node.Previous)*.986;
                Node.Previous=Node.P;
                Node.P+=Speed+FVector(0,0,-980.*Step*Step);
            }
            for(int Pass=0;Pass<7;++Pass)
            {
                for(int J=1;J<NumJoints;++J)
                {
                    const int32 Parent=Ref.GetParentIndex(Particles[J].Bone);
                    if(Parent!=INDEX_NONE&&JointIndices[Parent]!=INDEX_NONE)Link(J,JointIndices[Parent],1.);
                }
                Link(LArm,RArm,1.);Link(LThigh,RThigh,1.);
                Link(LArm,RThigh,.95);Link(RArm,LThigh,.95);
                Link(Hip,Neck,.92,.92);Link(Head,Hip,.6,.92);
                Link(LThigh,LFoot,.7,.72);Link(RThigh,RFoot,.7,.72);
                Link(LArm,LHand,.5,.49);Link(RArm,RHand,.5,.49);
                Link(LKnee,RKnee,.35,.8);Link(LFoot,RFoot,.25,.85);
                // Keep the centre of mass close to the authoritative body.
                FVector& Root=Particles[Hip].P;
                const FVector Drift(Root.X,Root.Y,0.);
                if(Drift.SizeSquared()>18.*18.)Root-=Drift.GetSafeNormal()*(Drift.Size()-18.);
                for(auto& Node:Particles)
                {
                    if(Node.P.Z>=Node.Floor)continue;
                    Node.P.Z=Node.Floor;
                    Node.Previous.Z=Node.P.Z;
                    Node.Previous.X=FMath::Lerp(Node.Previous.X,Node.P.X,.32);
                    Node.Previous.Y=FMath::Lerp(Node.Previous.Y,Node.P.Y,.32);
                }
            }
        }
    }

    Body->SetRelativeLocation(FMath::Lerp(Center,Particles[Hip].P,double(Blend))-Origin);
    const FVector Spine=(Particles[Neck].P-Particles[Hip].P).GetSafeNormal();
    const FVector Width=(Particles[RArm].P-Particles[LArm].P).GetSafeNormal();
    const FQuat Torso=FRotationMatrix::MakeFromZY(Spine,Width).ToQuat();
    TArray<FQuat,TInlineAllocator<32>> Posed;
    for(int32 I=0;I<RestPose.Num();++I)
    {
        const int32 Parent=Ref.GetParentIndex(I);
        const FQuat ParentQ=Parent==INDEX_NONE?FQuat::Identity:Posed[Parent];
        auto& Local=Body->BoneSpaceTransforms[I];
        const int32 Joint=JointIndices[I];
        if(Joint==INDEX_NONE){Posed.Add(ParentQ*Local.GetRotation());continue;}
        FQuat Rotation=Torso;
        int32 From=Joint,To=INDEX_NONE;
        switch(Joint)
        {
        case LThigh:case LKnee:case RThigh:case RKnee:
        case LArm:case LElbow:case RArm:case RElbow:case Neck:To=Joint+1;break;
        case LHand:case RHand:case LFoot:case RFoot:From=Joint-1;To=Joint;break;
        default:break;
        }
        if(To!=INDEX_NONE)
        {
            const FVector A=Torso.RotateVector(Particles[To].Bind-Particles[From].Bind);
            const FVector B=Particles[To].P-Particles[From].P;
            if(!A.IsNearlyZero()&&!B.IsNearlyZero())Rotation=FQuat::FindBetweenVectors(A,B)*Torso;
        }
        const FQuat Q=MeshBasis*Rotation*MeshBasis.Inverse()*RestPose[I].GetRotation();
        Local.SetRotation(FQuat::Slerp(Local.GetRotation(),ParentQ.Inverse()*Q,Blend).GetNormalized());
        Posed.Add(ParentQ*Local.GetRotation());
    }
}
