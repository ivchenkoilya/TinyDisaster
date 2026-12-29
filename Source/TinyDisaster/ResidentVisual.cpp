#include "ResidentVisual.h"
#include "ResidentKitchen.h"
#include "Animation/MorphTarget.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace TDResidentMotion
{
#include "../../Art/Resident/ResidentPose.inl"

    // Order from the Blender armature, independent of FBX import order.
    enum EJoint : int32
    {
        Hip=0, LThigh=1, RThigh=5, Lumbar=9, Chest=11,
        LShoulder=12, LArm=13, LElbow=14, LWrist=15, Neck=16, Skull=17,
        RShoulder=20, RArm=21, RElbow=22, RWrist=23
    };
    static_assert(Count==24 && UE_ARRAY_COUNT(Walk)==25);

    static FVector Center(const FKey& Key)
    {
        return FVector(Key.X,Key.Y,Key.Z)*.01;
    }
    static FQuat Sample(const FKey& Key,int32 Joint)
    {
        const auto& Q=Key.Q[Joint];
        return FQuat(Q[0],Q[1],Q[2],Q[3]).GetNormalized();
    }
    static bool Seated(int32 Pose)
    {
        return (Pose>=2 && Pose<=4)||KitchenVisit::Seated(Pose);
    }
}

void FResidentVisual::Setup(AActor* Owner,USceneComponent* Root)
{
    using namespace TDResidentMotion;
    if(!Owner||!Root||Owner->GetNetMode()==NM_DedicatedServer||Body.IsValid())return;
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Resident/SK_ResidentService.SK_ResidentService"));
    if(!Mesh)Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Resident/SK_ResidentHands.SK_ResidentHands"));
    if(Mesh)
    {
        const auto& Shapes=Mesh->GetMorphTargets();
        for(int I=0;I<Shapes.Num();++I)
        {
            const FString Name=Shapes[I]->GetName();
            if(Name.Contains(TEXT("HoldRemote")))RemoteMorph=I;
            if(Name.Contains(TEXT("HoldVolume")))BookMorph=I;
            if(Name.Contains(TEXT("HoldService")))ServiceMorph=I;
        }
        UE_LOG(LogTemp,Display,TEXT("TD resident grip remote=%d volume=%d service=%d"),RemoteMorph,BookMorph,ServiceMorph);
    }
    else Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Resident/SK_Resident.SK_Resident"));
    if(!Mesh)
    {
        UE_LOG(LogTemp,Error,TEXT("TD resident is missing. Run Tools/ImportResident.py."));
        return;
    }
    const FReferenceSkeleton& Ref=Mesh->GetRefSkeleton();
    Rest=Ref.GetRefBonePose();
    Joints.Init(INDEX_NONE,Rest.Num());
    int32 Index[Count];
    for(int32 I=0; I<Count; ++I)
    {
        Index[I]=Ref.FindBoneIndex(Names[I]);
        if(Index[I]==INDEX_NONE)
        {
            UE_LOG(LogTemp,Error,TEXT("TD resident missing joint %s"),*Names[I].ToString());
            return;
        }
        Joints[Index[I]]=I;
    }
    for(int32 I=0;I<Rest.Num();++I)
    {
        const int32 Parent=Ref.GetParentIndex(I);
        if(Parent!=INDEX_NONE)Rest[I]*=Rest[Parent];
    }
    const FVector Side=Rest[Index[RArm]].GetTranslation()-Rest[Index[LArm]].GetTranslation();
    Basis=FRotationMatrix::MakeFromZY(FVector::UpVector,Side).ToQuat();
    // Blender samples are in cm. Reconstruct any uniform FBX conversion using two known landmarks.
    const double RefDistance=Rest[Index[Skull]].GetTranslation().Z-Rest[Index[Hip]].GetTranslation().Z;
    const double Unit=52.6063/FMath::Max(.001,RefDistance);
    constexpr double Magnification=6480./178.;
    Scale=Unit*Magnification;
    auto Point=[&](int32 Joint)
    {
        return Basis.UnrotateVector(Rest[Index[Joint]].GetTranslation())*Unit;
    };
    Origin=Point(Hip)*Magnification;
    for(int32 I=0;I<Count;++I)
    {
        Anchors[I]=Point(I);
        int32 Parent=Ref.GetParentIndex(Index[I]);
        while(Parent!=INDEX_NONE&&Joints[Parent]==INDEX_NONE)Parent=Ref.GetParentIndex(Parent);
        Parents[I]=Parent==INDEX_NONE?INDEX_NONE:Joints[Parent];
    }
    for(int32 K=0;K<2;++K)
    {
        const int32 Leg=K==0?LThigh:RThigh;
        Legs[K]={Point(Leg)-Point(Hip),Point(Leg+1)-Point(Leg),Point(Leg+2)-Point(Leg+1),Point(Leg+2).Z};
    }
    Current.Init(FQuat::Identity,Count);
    Previous=Current;
    auto* Skin=NewObject<UPoseableMeshComponent>(Owner);
    Skin->SetupAttachment(Root);
    Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skin->SetGenerateOverlapEvents(false);
    Skin->SetCanEverAffectNavigation(false);
    Skin->SetSkinnedAssetAndUpdate(Mesh);
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Resident/M_Resident.M_Resident")))
        Skin->SetMaterial(0,Material);
    Skin->SetRelativeRotation(Basis.Inverse());
    Skin->SetRelativeScale3D(FVector(Scale));
    Skin->SetCastShadow(true);
    Skin->SetBoundsScale(1.4f);
    Skin->RegisterComponent();
    Skin->MorphTargetWeights.SetNumZeroed(Mesh->GetMorphTargets().Num());
    Body=Skin;
    Animate(0.f,0.f,0.f,0,0.f);
    UE_LOG(LogTemp,Display,TEXT("TD resident bones=%d scale=%.3f height=%.1f"),Rest.Num(),Scale,
        Mesh->GetImportedBounds().BoxExtent.Z*2.*Scale);
}

double FResidentVisual::SoleHeight(const FVector& Position,const TArray<FQuat>& Rotation) const
{
    using namespace TDResidentMotion;
    double Floor=1.e5;
    for(int32 K=0;K<2;++K)
    {
        const auto& L=Legs[K];
        const int32 Thigh=K==0?LThigh:RThigh;
        const FVector Ankle=Position+Rotation[Hip].RotateVector(L.Hip)+
            Rotation[Thigh].RotateVector(L.Thigh)+Rotation[Thigh+1].RotateVector(L.Calf);
        const FQuat Foot=Rotation[Thigh+2];
        Floor=FMath::Min(Floor,Ankle.Z+FMath::Min(Foot.RotateVector(FVector(-7.,0.,-L.AnkleHeight)).Z,
                                                  Foot.RotateVector(FVector(14.,0.,-L.AnkleHeight)).Z));
    }
    return Floor;
}

void FResidentVisual::Animate(float Delta,float Time,float Speed,int32 Pose,float Phase)
{
    using namespace TDResidentMotion;
    auto* Skin=Body.Get();
    if(!Skin||Skin->BoneSpaceTransforms.Num()!=Rest.Num())return;
    if(Pose==255)
    {
        LastPose=INDEX_NONE;
        return;
    }
    if(LastPose!=Pose)
    {
        Previous=Current;
        PreviousPelvis=Pelvis;
        Transition=LastPose==INDEX_NONE?1.f:0.f;
        Duration=Seated(Pose)?.64f:Seated(LastPose)?.42f:LastPose==16||LastPose==15?.59f:.20f;
        if(Pose==16&&LastPose==15)Transition=1.f;
        LastPose=Pose;
    }
    Phase=FMath::Clamp(Phase,0.f,1.f);
    Transition=FMath::Min(1.f,Transition+Delta/Duration);
    const float Blend=FMath::SmoothStep(0.f,1.f,Transition);
    const float Reach=FMath::SmoothStep(.03f,MovingStool?.22f:.33f,Phase)*
        (1.f-FMath::SmoothStep(MovingStool?.78f:.70f,.97f,Phase));
    const float Motion=(Pose==1||Pose==9)?FMath::SmoothStep(0.f,600.f,Speed):0.f;
    // Heel strike of the right foot is at sample 18. The trip supplies the phase by distance.
    const float Frame=18.f+Phase*25.f;
    const int32 Tick=FMath::FloorToInt(Frame);
    const auto& A=Walk[Tick%25];
    const auto& B=Walk[(Tick+1)%25];
    const auto* Action=&Idle;
    float Amount=1.f;
    switch(Pose)
    {
    case 2:Action=&Sofa;break;
    case 3:Action=&TV;break;
    case 4:Action=&Desk;break;
    case 5:Action=&Switch;Amount=Reach;break;
    case 6:Action=&Pick;Amount=Reach;break;
    case 7:Action=MovingStool?&Pick:&Clean;Amount=Reach;break;
    case 11:case 12:case 13:Action=&Look;Amount=.59f*Reach;break;
    case 14:Action=&Switch;Amount=Reach;break;
    case 8:Action=&Look;Amount=Reach;break;
    case 9:Action=&Carry;break;
    default:break;
    }
    const bool Service=KitchenVisit::Serving(Pose);
    const bool MealGrip=KitchenVisit::Dish(Pose)||KitchenVisit::Pull(Pose)||Pose==KitchenVisit::Eat;
    if(KitchenVisit::Action(Pose))
    {
        if(KitchenVisit::Seated(Pose))Action=&Desk;
        else if(Pose==KitchenVisit::Stand)Action=&Carry;
        else if(Pose==KitchenVisit::Watch){Action=&Look;Amount=.81f;}
        else
        {
            const bool Low=Pose==KitchenVisit::OpenCabinet||Pose==KitchenVisit::CloseCabinet;
            Action=Low?&Pick:&Clean;
            Amount=Grip;
            if(Pose==KitchenVisit::Fetch||Pose==KitchenVisit::Stow)Amount*=.46f;
            // Stay upright while supporting a load close to the chest.
            if(KitchenVisit::Dish(Pose)&&Pose!=KitchenVisit::Wash)
                Amount*=FMath::SmoothStep(.02f,.28f,Phase)*(1.f-FMath::SmoothStep(.71f,.97f,Phase));
        }
    }
    const float Alpha=Frame-Tick;
    const bool Catch=Pose==15||Pose==16;
    const float Bend=Pose==15?FMath::SmoothStep(0.f,.9f,Phase):1.f;
    const float Gait=Phase*2.f*UE_PI;
    const float Breath=FMath::Sin(Time*1.78f);
    const float Survey=Pose==8?33.f*Reach*FMath::Sin(Phase*2.f*UE_PI):0.f;
    const float Shift=Pose==7&&!MovingStool?Reach*FMath::Sin(Phase*6.f*UE_PI):0.f;
    const float Gaze=FMath::Sin(Time*.83f)+.38f*FMath::Sin(Time*1.7f);
    const float IdlePitch=.6f*Breath*(1.f-Motion);
    const float Cloth=Motion*FMath::Sin(Gait-.48f)*7.5f+Shift*2.2f+Breath*.76f;
    HemSwing=FMath::FInterpTo(HemSwing,Cloth,Delta,12.f);

    FRotator Target=FRotator::ZeroRotator;
    if(!Focus.IsZero()&&Skin->GetAttachParent())
    {
        const FVector P=Skin->GetAttachParent()->GetComponentTransform().InverseTransformPosition(Focus);
        const FRotator G=(P-FVector(0,0,Seated(Pose)?4350.:5710.)).Rotation();
        Target=FRotator(FMath::Clamp(G.Pitch+(Pose==8?26.:0.),-56.,24.),FMath::Clamp(G.Yaw,-68.,68.),0);
    }
    if(Service&&!Seated(Pose)&&Pose!=KitchenVisit::Carry)
        Target.Pitch*=KitchenVisit::Pull(Pose)?.29:.46;
    Attention=FMath::RInterpTo(Attention,Target,Delta,6.f);
    const FVector Anchor=FMath::Lerp(Center(Idle),Center(*Action),double(Amount));
    FVector Destination=FMath::Lerp(Anchor,FMath::Lerp(Center(A),Center(B),double(Alpha)),double(Motion));
    for(int32 I=0;I<Count;++I)
    {
        FQuat Q=FQuat::Slerp(Sample(Idle,I),Sample(*Action,I),Amount);
        if(Motion>0 && (Pose!=9||I<Lumbar))
            Q=FQuat::Slerp(Q,FQuat::Slerp(Sample(A,I),Sample(B,I),Alpha),Motion);
        float Pitch=0.f, Yaw=0.f, Roll=0.f;
        if(I>=Lumbar&&I<=Chest)
        {
            Pitch=IdlePitch*(.55f+.22f*(I-Lumbar));
            Yaw=Survey*.29f+Shift*6.f;
            Roll=(Pose==2?2.3f:0.f)+.7f*Gaze;
        }
        else if(I==Neck||I==Skull)
        {
            Yaw=Survey+Shift*4.f+Gaze*(Pose==4?1.7f:3.5f);
            Pitch=(Pose==4?1.2f:2.f)*FMath::Sin(Time*.91f)+IdlePitch;
            Yaw+=float(Attention.Yaw)*(I==Neck?.45f:1.f);
            Pitch+=float(Attention.Pitch)*(I==Neck?.42f:1.f);
            Roll=1.2f*Gaze;
        }
        else if(I==LShoulder||I==RShoulder)
        {
            Yaw=Survey*.28f+Shift*6.f;
            Roll=(I==LShoulder?-1.f:1.f)*Breath*.85f;
        }
        else if(I==LArm||I==RArm||I==LElbow||I==RElbow||I==LWrist||I==RWrist)
        {
            const float Side=I>=RShoulder?1.f:-1.f;
            Yaw=Shift*(Side>0?18.f:4.f)+Survey*.15f;
            if(Pose==4)
            {
                const float Tap=FMath::Sin(Time*(Side>0?11.7f:13.1f));
                const float Weight=I==LWrist||I==RWrist?4.2f:1.f;
                Pitch=Weight*Tap;
                Yaw=3.2f*FMath::Sin(Time*1.3f+.8f*Side);
            }
            else if(Pose==5||Pose==6)Pitch=Reach*3.2f*FMath::Sin(Phase*UE_PI*3.f);
            else if(Pose==0||Pose==8)Pitch=1.7f*FMath::Sin(Time*1.4f+Side*.47f);
        }
        Current[I]=FRotator(Pitch,Yaw,Roll).Quaternion()*Q;
    }
    if(Catch)
    {
        // The normal Pick pose reaches the furniture, not the floor. Sink
        // the hips between the heels, then rise with the player's capsule.
        Destination=FMath::Lerp(Center(Idle),FVector(-8.,0.,40.5+24.*Lift),double(Bend));
        Current[Hip]=FQuat::Slerp(Sample(Idle,Hip),FRotator(-43.+17.*Lift,0,0).Quaternion(),Bend);
        for(int32 I:{9,10,11,int(LShoulder),int(RShoulder),int(Neck),int(Skull)})
        {
            const double Angle=I==Skull?-57.+20.*Lift:-71.+23.*Lift;
            Current[I]=FQuat::Slerp(Sample(Idle,I),FRotator(Angle,0,0).Quaternion(),Bend);
        }
        for(int32 I:{LArm,LElbow,LWrist,RArm,RElbow,RWrist})
            Current[I]=FQuat::Slerp(Sample(Idle,I),Sample(Pick,I),Bend);
        for(int32 Side=0;Side<2;++Side)
        {
            const int32 Leg=Side?RThigh:LThigh;
            const auto& L=Legs[Side];
            const FVector Foot(Side?8.:-4.,Side?16.:-16.,L.AnkleHeight);
            const FVector Aim=Foot-Destination-Current[Hip].RotateVector(L.Hip);
            const FVector Axis=Aim.GetSafeNormal();
            const FVector Pole(1.,Side?.31:-.31,0.);
            const FVector Out=(Pole-Axis*FVector::DotProduct(Pole,Axis)).GetSafeNormal();
            const double U=L.Thigh.Size(),V=L.Calf.Size();
            const double Dist=FMath::Clamp(Aim.Size(),FMath::Abs(U-V)+.1,U+V-.05);
            const double Along=(U*U-V*V+Dist*Dist)/(2.*Dist);
            const FVector Knee=Axis*Along+Out*FMath::Sqrt(FMath::Max(0.,U*U-Along*Along));
            Current[Leg]=FQuat::FindBetweenVectors(L.Thigh,Knee);
            Current[Leg+1]=FQuat::FindBetweenVectors(L.Calf,Axis*Dist-Knee);
            Current[Leg+2]=FQuat::Identity;
            Current[Leg+3]=FQuat::Identity;
        }
    }
    Pelvis=Destination;
    if(Blend<1.f)
    {
        // Straight interpolation of hip height drives the boot through the floor mid-sit.
        // Preserve the interpolated contact plane instead, without pinning the airborne foot.
        const double Contact=FMath::Lerp(SoleHeight(PreviousPelvis,Previous),SoleHeight(Destination,Current),double(Blend));
        for(int32 I=0;I<Count;++I)Current[I]=FQuat::Slerp(Previous[I],Current[I],Blend);
        Pelvis=FMath::Lerp(PreviousPelvis,Destination,double(Blend));
        Pelvis.Z+=Contact-SoleHeight(Pelvis,Current);
    }
    // Work in the same centred centimetres as the captured poses. Pose rotations
    // are component-space deltas, so no child inherits the wrist correction twice.
    const bool ObjectGrip=Catch||Pose==3||(Pose>=11&&Pose<=13)||MealGrip;
    // Kitchen transfers can continue uninterrupted from one pose into
    // the next. The server already eased the IK weight before liftoff.
    const float GripWeight=Service?Grip:Grip*Blend;
    Skin->ActiveMorphTargets.Reset();
    for(float& Weight:Skin->MorphTargetWeights)Weight=0.f;
    const int32 Shape=MealGrip&&ServiceMorph!=INDEX_NONE?ServiceMorph:
        ((Pose==3||MealGrip)?RemoteMorph:BookMorph);
    // UV seam duplicates in the source HoldVolume / HoldRemote blend
    // diverge by up to 2.58 cm at the thumb web. The catch aligns the
    // intact reference hand's thumb and index around the player's shoulders.
    if(ObjectGrip&&!Catch&&Grip>0.f&&Skin->MorphTargetWeights.IsValidIndex(Shape))
    {
        // A spoon needs a lighter pinch than the drawer's broad handle.
        const float Curl=Pose==KitchenVisit::Eat?.78f:KitchenVisit::Dish(Pose)?.90f:1.f;
        Skin->MorphTargetWeights[Shape]=Curl*FMath::SmoothStep(.66f,1.f,GripWeight);
        Skin->ActiveMorphTargets.Add(Skin->GetSkinnedAsset()->GetMorphTargets()[Shape].Get(),Shape);
    }
#if !UE_BUILD_SHIPPING
    ContactError=0.;
#endif
    if(Grip>0.f&&Skin->GetAttachParent())for(int32 K=0;K<2;++K)
    {
        if(Targets[K].IsZero())continue;
        const int32 Arm=K?RArm:LArm,Elbow=Arm+1,Wrist=Arm+2;
        FVector Shoulder=Pelvis;
        for(int32 I=Arm;Parents[I]!=INDEX_NONE;I=Parents[I])
            Shoulder+=Current[Parents[I]].RotateVector(Anchors[I]-Anchors[Parents[I]]);
        FVector HandPoint=Targets[K];
        FQuat HandAxis=GripAxis;
        if(K==1&&KitchenVisit::Dish(Pose)&&!Targets[0].IsZero())
        {
            // Pivot around the porcelain loop, turning the fingertips along
            // the rim. Offset the palm outwards to clear the inner wall.
            const FVector Offset(-3.4,-2.35,11.5);
            const FVector Loop=HandPoint-GripAxis.RotateVector(Offset)*(6480./178.);
            HandAxis=FQuat(FVector::UpVector,FMath::DegreesToRadians(42.))*GripAxis;
            HandPoint=Loop+HandAxis.RotateVector(Offset)*(6480./178.)+(Loop-Targets[0]).GetSafeNormal2D()*136.-FVector(0,0,24);
        }
        const FVector Tip=Skin->GetAttachParent()->GetComponentTransform().InverseTransformPosition(HandPoint)*(178./6480.);
        // Measurements from the weighted SK_Resident hand vertices. Use
        // the fingertip for keys and the rocker, the palm for a held object.
        const bool Finger=Pose==4||Pose==10||Pose==14||KitchenVisit::Button(Pose);
        const FVector Hand=Finger?(K?FVector(.37,5.18,-19.72):FVector(.16,-5.58,-19.73)):
            (K?FVector(.73,4.28,-12.4):FVector(.91,-4.68,-12.4));
        // HoldRemote is a right-hand shape. The other hand cups the
        // opposite loop from below with its open palm.
        const bool WristTarget=ObjectGrip&&(!MealGrip||K==1);
        const bool Supporting=Pose==6||MovingStool||Pose==KitchenVisit::Wipe||(MealGrip&&K==0);
        const FVector Palm=WristTarget?FVector::ZeroVector:
            (Pose==4?FVector(1.,K?-.10:.10,-.34):(Supporting?FVector(.85,K?-.35:.35,-.34):FVector::ForwardVector)).GetSafeNormal()*Hand.Size();
        const FVector Upper=Anchors[Elbow]-Anchors[Arm],Lower=Anchors[Wrist]-Anchors[Elbow];
        const double U=Upper.Size(),L=Lower.Size();
        const FVector Contact=Finger&&Service?FVector(.68,.02,-.73).GetSafeNormal()*Hand.Size():Palm;
        const FVector Aim=Tip-Contact-Shoulder;
        const double Dist=FMath::Clamp(Aim.Size(),FMath::Abs(U-L)+.05,U+L-.05);
        const FVector Axis=Aim.GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector);
        const FVector Pole(-.68,K?.75:-.75,-1.);
        const FVector Out=(Pole-Axis*FVector::DotProduct(Axis,Pole)).GetSafeNormal();
        const double Along=(Dist*Dist+U*U-L*L)/(2.*Dist);
        const FVector Bent=Axis*Along+Out*FMath::Sqrt(FMath::Max(0.,U*U-Along*Along));
        auto Solve=[&](int32 Joint,FVector From,FVector To)
        {
            const FQuat Goal=FQuat::FindBetweenNormals(From.GetSafeNormal(),To.GetSafeNormal());
            Current[Joint]=FQuat::Slerp(Current[Joint],Goal,GripWeight);
        };
        Solve(Arm,Upper,Bent);
        Solve(Elbow,Lower,Axis*Dist-Bent);
        if(WristTarget)
        {
            const FQuat Desired=Skin->GetAttachParent()->GetComponentQuat().Inverse()*HandAxis;
            Current[Wrist]=FQuat::Slerp(Current[Wrist],Desired,GripWeight);
        }
        else if(Pose==4||Supporting)
        {
            // A direction alone leaves the hand resting on its edge. Align
            // the measured thumb axis towards the centre of the keyboard.
            const FVector Across=K?FVector(-.97,.24,.05):FVector(.97,.22,-.05);
            const FQuat RestHand=FRotationMatrix::MakeFromXY(Hand,Across).ToQuat();
            const FQuat Flat=FRotationMatrix::MakeFromXZ(Palm,FVector::UpVector).ToQuat()*RestHand.Inverse();
            Current[Wrist]=FQuat::Slerp(Current[Wrist],Flat,GripWeight);
        }
        else Solve(Wrist,Hand,Contact);
#if !UE_BUILD_SHIPPING
        if(Service&&GripWeight>.998f)
        {
            const FVector PalmEnd=Shoulder+Current[Arm].RotateVector(Upper)+Current[Elbow].RotateVector(Lower)
                +(WristTarget?FVector::ZeroVector:Current[Wrist].RotateVector(Hand));
            ContactError=FMath::Max(ContactError,(Tip-PalmEnd).Size()*(6480./178.));
        }
#endif
    }
    Skin->SetRelativeLocation(Pelvis*(6480./178.)-Origin);
    const FReferenceSkeleton& Ref=Skin->GetSkinnedAsset()->GetRefSkeleton();
    TArray<FQuat,TInlineAllocator<32>> World;
    World.Reserve(Rest.Num());
    for(int32 I=0;I<Rest.Num();++I)
    {
        const int32 Parent=Ref.GetParentIndex(I);
        const FQuat ParentQ=Parent==INDEX_NONE?FQuat::Identity:World[Parent];
        const int32 Joint=Joints[I];
        FQuat Q;
        if(Joint==INDEX_NONE)
        {
            static const FName LeftHem(TEXT("LeftHem")), RightHem(TEXT("RightHem"));
            const FName Name=Ref.GetBoneName(I);
            if(Name!=LeftHem&&Name!=RightHem)
            {
                World.Add(ParentQ*Skin->BoneSpaceTransforms[I].GetRotation());
                continue;
            }
            const double Side=Name==LeftHem?-1.:1.;
            Q=FRotator(HemSwing*Side,0.,1.8*Side*FMath::Abs(HemSwing)*.24).Quaternion()*Current[Lumbar];
        }
        else Q=Current[Joint];
        const FQuat Global=Basis*Q*Basis.Inverse()*Rest[I].GetRotation();
        World.Add(Global);
        Skin->BoneSpaceTransforms[I].SetRotation((ParentQ.Inverse()*Global).GetNormalized());
    }
    Skin->MarkRefreshTransformDirty();
}
