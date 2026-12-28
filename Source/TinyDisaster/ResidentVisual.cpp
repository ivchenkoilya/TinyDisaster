#include "ResidentVisual.h"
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
        return Pose>=2 && Pose<=4;
    }
}

void FResidentVisual::Setup(AActor* Owner,USceneComponent* Root)
{
    using namespace TDResidentMotion;
    if(!Owner||!Root||Owner->GetNetMode()==NM_DedicatedServer||Body.IsValid())return;
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Resident/SK_Resident.SK_Resident"));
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
        Duration=Seated(Pose)?.64f:Seated(LastPose)?.42f:.20f;
        LastPose=Pose;
    }
    Phase=FMath::Clamp(Phase,0.f,1.f);
    Transition=FMath::Min(1.f,Transition+Delta/Duration);
    const float Blend=FMath::SmoothStep(0.f,1.f,Transition);
    const float Reach=FMath::SmoothStep(.03f,.33f,Phase)*(1.f-FMath::SmoothStep(.70f,.97f,Phase));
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
    case 7:Action=&Clean;Amount=Reach;break;
    case 8:Action=&Look;Amount=Reach;break;
    case 9:Action=&Carry;break;
    default:break;
    }
    const float Alpha=Frame-Tick;
    const float Gait=Phase*2.f*UE_PI;
    const float Breath=FMath::Sin(Time*1.78f);
    const float Survey=Pose==8?33.f*Reach*FMath::Sin(Phase*2.f*UE_PI):0.f;
    const float Shift=Pose==7?Reach*FMath::Sin(Phase*6.f*UE_PI):0.f;
    const float Gaze=FMath::Sin(Time*.83f)+.38f*FMath::Sin(Time*1.7f);
    const float IdlePitch=.6f*Breath*(1.f-Motion);
    const float Cloth=Motion*FMath::Sin(Gait-.48f)*7.5f+Shift*2.2f+Breath*.76f;
    HemSwing=FMath::FInterpTo(HemSwing,Cloth,Delta,12.f);

    const FVector Anchor=FMath::Lerp(Center(Idle),Center(*Action),double(Amount));
    const FVector Destination=FMath::Lerp(Anchor,FMath::Lerp(Center(A),Center(B),double(Alpha)),double(Motion));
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
