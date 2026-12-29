#include "NightFauna.h"
#include "TinyController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

// The simulation owns the floor contact and heading. Each machine only
// computes the pose and which local spider mesh to show.
struct FFaunaVisual
{
    struct FLeg
    {
        int32 Hip=0,Knee=0,Ankle=0,Toe=0;
        FVector Plant=FVector::ZeroVector;
        FVector Lift=FVector::ZeroVector;
        FVector Goal=FVector::ZeroVector;
        bool bSwing=false;
    };
    TWeakObjectPtr<UPoseableMeshComponent> Skin;
    TWeakObjectPtr<UStaticMeshComponent> Silk,Mask;
    TArray<FTransform> Bind,Pose;
    TArray<int32> Parent;
    FLeg Legs[8];
    int32 Thorax=0,Head=0,Feel[2][4]={};
    bool bSpider=false,bLive=false;
    double Last=0.,Phase=0.,Rear=0.;
    FVector Root=FVector::ZeroVector;
    double Yaw=0.;
    bool BindRig(USkeletalMesh* Asset);
    void Solve(double Now,const FFaunaTrack& Track,bool Simple,bool Near);
};

bool FFaunaVisual::BindRig(USkeletalMesh* Asset)
{
    if(!Asset)return false;
    const auto& Ref=Asset->GetRefSkeleton();
    bool Valid=true;
    auto Joint=[&](const FString& Label)
    {
        const int32 Id=Ref.FindBoneIndex(*Label);
        if(Id==INDEX_NONE)
        {
            UE_LOG(LogTemp,Error,TEXT("TD fauna missing joint %s on %s"),*Label,*Asset->GetName());
            Valid=false;
        }
        return Id;
    };
    Thorax=Joint(TEXT("Thorax"));
    Head=Joint(TEXT("Head"));
    for(int32 I=0;I<(bSpider?8:6);++I)
    {
        auto& Leg=Legs[I];
        const FString Base=FString::Printf(TEXT("Leg_%d_%s"),1+I/2,I%2?TEXT("R"):TEXT("L"));
        Leg.Hip=Joint(Base+TEXT("a"));
        Leg.Knee=Joint(Base+TEXT("b"));
        Leg.Ankle=Joint(Base+TEXT("c"));
        Leg.Toe=Joint(Base+TEXT("d"));
    }
    for(int32 Side=0;Side<2;++Side)
        for(int32 J=0;J<(bSpider?3:4);++J)
        {
            const TCHAR* Label=Side?TEXT("R"):TEXT("L");
            Feel[Side][J]=Joint(bSpider?FString::Printf(TEXT("Palp_%s%c"),Label,TCHAR('a'+J)):
                FString::Printf(TEXT("Feel%s%d"),Label,J));
        }
    if(!Valid)return false;
    Bind=Ref.GetRefBonePose();
    Parent.SetNum(Bind.Num());
    for(int32 I=0;I<Bind.Num();++I)
    {
        Parent[I]=Ref.GetParentIndex(I);
        if(Parent[I]!=INDEX_NONE)Bind[I]*=Bind[Parent[I]];
    }
    // Compensate for FBX axis and unit conversion once, independent of roll.
    const FVector Forward=Bind[Head].GetTranslation()-Bind[Thorax].GetTranslation();
    const FQuat Axis=FRotationMatrix::MakeFromZX(FVector::UpVector,Forward).ToQuat();
    const double Scale=(bSpider?19.712:26.)/FMath::Max(Forward.Size2D(),.01);
    const FVector Center=bSpider?FVector(19.712,0.,23.68643):FVector(10,0,15);
    const FTransform Align(Axis.Inverse(),Center-Axis.UnrotateVector(Bind[Thorax].GetTranslation())*Scale,FVector(Scale));
    for(auto& JointPose:Bind)JointPose*=Align;
    Pose=Bind;
    UE_LOG(LogTemp,Display,TEXT("TD fauna rig=%s joints=%d scale=%.3f toe=%s"),*Asset->GetName(),Bind.Num(),Scale,
        *Bind[Legs[0].Toe].GetTranslation().ToString());
    return true;
}

void ANightFauna::MakeVisuals()
{
    auto* Wolf=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Fauna/SK_Wolf.SK_Wolf"));
    auto* Roach=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Fauna/SK_Roach.SK_Roach"));
    auto* Cocoon=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Fauna/SM_Cocoon.SM_Cocoon"));
    auto* Thread=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Fauna/SM_Silk.SM_Silk"));
    if(!Wolf||!Roach||!Cocoon||!Thread)
    {
        UE_LOG(LogTemp,Error,TEXT("TD fauna asset missing, run Tools/ImportFauna.py"));
        return;
    }
    auto Register=[&](UPrimitiveComponent* Part)
    {
        Part->SetupAttachment(RootComponent);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetVisibility(false);
        Part->RegisterComponent();
    };
    for(int32 I=0;I<Count;++I)
    {
        auto& A=Art[I]=MakeShared<FFaunaVisual>();
        A->bSpider=I<4;
        auto* Shape=A->bSpider?Wolf:Roach;
        if(!A->BindRig(Shape))continue;
        auto* Mesh=NewObject<UPoseableMeshComponent>(this);
        Mesh->SetSkinnedAssetAndUpdate(Shape);
        Mesh->SetBoundsScale(1.65f);
        Mesh->SetCastShadow(true);
        Register(Mesh);
        A->Skin=Mesh;
        if(!A->bSpider)continue;
        auto* Alt=NewObject<UStaticMeshComponent>(this);
        Alt->SetStaticMesh(Cocoon);
        Register(Alt);
        A->Mask=Alt;
        auto* Web=NewObject<UStaticMeshComponent>(this);
        Web->SetStaticMesh(Thread);
        Web->SetCastShadow(false);
        Register(Web);
        A->Silk=Web;
    }
}

void ANightFauna::Animate(double Now,float Delta)
{
    auto* PC=Cast<ATinyController>(GetWorld()->GetFirstPlayerController());
    if(!PC||!PC->PlayerCameraManager)return;
    const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
    for(int32 I=0;I<Tracks.Num()&&I<Count;++I)
    {
        const auto& Track=Tracks[I];
        auto& A=Art[I];
        if(!A||!A->Skin.IsValid())continue;
        const double Distance=FVector::DistSquared(Eye,Track.To);
        const bool Visible=Track.Motion!=EFaunaMotion::Hidden&&Distance<6100.*6100.;
        const bool Simple=A->bSpider&&PC->bSimpleSpider;
        if(A->bSpider)
        {
            A->Mask->SetVisibility(Visible&&Simple);
            const bool ShowSilk=Track.Motion!=EFaunaMotion::Hidden&&FVector::DistSquared(Eye,Track.Nest)<3600.*3600.;
            if(ShowSilk&&!Track.Nest.Equals(A->Silk->GetComponentLocation(),.1))
                A->Silk->SetWorldLocation(Track.Nest);
            A->Silk->SetVisibility(ShowSilk);
        }
        A->Skin->SetVisibility(Visible&&!Simple);
        A->Skin->SetComponentTickEnabled(Visible&&!Simple);
        if(!Visible){A->bLive=false;continue;}
        const bool Close=Distance<1700.*1700.;
        if(A->bLive&&!Close&&Now-A->Last<.061)continue;
        A->Solve(Now,Track,Simple,Close);
    }
}

void FFaunaVisual::Solve(double Now,const FFaunaTrack& Track,bool Simple,bool Near)
{
    using Action=EFaunaMotion;
    auto* Mesh=Skin.Get();
    if(!Mesh||Mesh->BoneSpaceTransforms.Num()!=Bind.Num())return;
    const double Dt=FMath::Clamp(Now-Last,.001,.15);
    const FVector Here=Track.At(Now);
    const bool Moving=bLive&&Now-Last<.26&&FVector::DistSquared(Here,Root)<400.*400.;
    const double Turn=FRotator::DecompressAxisFromByte(Track.Facing);
    const double Swing=Moving?FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw,Turn),-720.*Dt,720.*Dt):0.;
    const FVector Travel=Moving?Here-Root:FVector::ZeroVector;
    const double TargetRear=Track.Motion==Action::Rear?1.:0.;
    Rear=FMath::FInterpTo(Rear,TargetRear,Dt,TargetRear>0.?8.:18.);
    Yaw=Moving?Yaw+Swing:Turn;
    Root=Here;
    Last=Now;
    bLive=!Simple;
    const FTransform Frame(FRotator(0,Yaw,0),Here);
    const double Lunge=Track.Motion==Action::Pounce?FMath::Sin(UE_DOUBLE_PI*FMath::Clamp((Now-Track.Start)/.125,0.,1.)):0.;
    const FVector Raise(0,0,Rear*5.+Lunge*8.);
    if(Simple)
    {
        Mask->SetWorldLocationAndRotation(Here+Raise,FRotator(Rear*15.,Yaw,0));
        return;
    }
    Mesh->SetWorldTransform(Frame);
    const double Stride=bSpider?112.:90.;
    const double Advance=Travel.Size2D()+FMath::Abs(Swing)*(bSpider?1.2:.74);
    const double Cycle=FMath::Min(Advance/Stride,.46);
    Phase=FMath::Fmod(Phase+Cycle,1.);
    const double Effort=FMath::Min(1.,Advance/(Dt*280.));
    const double Wave=Phase*UE_DOUBLE_TWO_PI;
    const FQuat Rock=FRotator(Rear*22.+FMath::Sin(2.*Wave)*Effort*1.6,0.,FMath::Sin(Wave)*Effort*2.2).Quaternion();
    const FVector Pivot=Bind[Thorax].GetLocation();
    const FVector Bob=Raise+FVector(0,0,FMath::Sin(Now*3.4)*.61+Effort*FMath::Cos(Wave*2.)*1.26);
    for(int32 I=0;I<Bind.Num();++I)
    {
        Pose[I]=Bind[I];
        Pose[I].SetRotation(Rock*Bind[I].GetRotation());
        Pose[I].SetLocation(Pivot+Bob+Rock.RotateVector(Bind[I].GetLocation()-Pivot));
    }
    for(int32 Side=0;Side<2;++Side)
    {
        FQuat Orient=Rock;
        FVector Origin=Pose[Feel[Side][0]].GetLocation();
        FVector Base=Bind[Feel[Side][0]].GetLocation();
        for(int32 J=0;J<(bSpider?3:4);++J)
        {
            int32 Bone=Feel[Side][J];
            FVector Ref=Bind[Bone].GetLocation();
            Origin+=Orient.RotateVector(Ref-Base);
            const double S=Side?1.:-1.;
            const double Time=Now*(bSpider?7.:9.)+Side*2.53-J*.46;
            const FQuat Twitch=FRotator((bSpider?4.:2.)*FMath::Sin(Time*.85)+Rear*9.,
                S*(bSpider?3.:4.5)*FMath::Cos(Time)-Swing*.08,0.).Quaternion();
            Orient=Twitch*Orient;
            Pose[Bone].SetLocation(Origin);
            Pose[Bone].SetRotation(Orient*Bind[Bone].GetRotation());
            Base=Ref;
        }
    }
    for(int32 I=0;I<(bSpider?8:6);++I)
    {
        auto& L=Legs[I];
        auto Point=[&](int32 Bone){return Bind[Bone].GetLocation();};
        const FVector Tip=Point(L.Toe);
        // Opposing tripods or tetrapods. During stance the target stays in
        // world space, so feet do not skate when the carapace turns in place.
        const double Fraction=FMath::Fmod(Phase+((I/2+I%2)%2)*.5+(bSpider?.028*(I/2):0.),1.);
        const bool Swinging=Cycle>.0001&&Fraction<.45;
        const FVector Neutral=Frame.TransformPosition(Tip);
        if(!Moving)
        {
            L.Lift=L.Plant=L.Goal=Neutral;
            L.bSwing=false;
        }
        const bool Overreach=FVector::DistSquared(L.Plant,Neutral)>(bSpider?45.*45.:36.*36.);
        if(Moving&&((Swinging&&!L.bSwing)||Overreach))
        {
            const double Reach=FMath::Min(.098,Stride*.46/FMath::Max(Advance/Dt,10.));
            const FVector Ahead=FRotator(0,Yaw+Swing*Reach/Dt,0).RotateVector(Tip);
            L.Lift=L.Plant;
            L.Goal=Here+Ahead+Travel*(Reach/Dt);
            if(Near)
            {
                FHitResult Hit;
                if(Mesh->GetWorld()->LineTraceSingleByObjectType(Hit,L.Goal+FVector(0,0,24),L.Goal-FVector(0,0,24),
                    FCollisionObjectQueryParams(ECC_WorldStatic))&&Hit.ImpactNormal.Z>.8)
                    L.Goal.Z=Hit.ImpactPoint.Z+Tip.Z+.6;
            }
            if(Overreach&&!Swinging)L.Plant=Neutral;
        }
        if(Swinging)
        {
            const double Alpha=Fraction/.45;
            L.Plant=FMath::Lerp(L.Lift,L.Goal,FMath::SmoothStep(0.,1.,Alpha));
            L.Plant.Z+=(bSpider?14.:9.)*FMath::Sin(UE_DOUBLE_PI*Alpha);
        }
        else if(L.bSwing)L.Plant=Cycle>.0001?L.Goal:Neutral;
        L.bSwing=Swinging;

        FVector Goal=Frame.InverseTransformPosition(L.Plant);
        if(bSpider&&I<2)Goal+=FVector(-19,0,65)*Rear;
        Goal.Z+=Lunge*8.;
        const FVector Hip=Pose[L.Hip].GetLocation();
        const double A=FVector::Distance(Point(L.Hip),Point(L.Knee));
        const double B=FVector::Distance(Point(L.Knee),Point(L.Ankle));
        const FVector EndBone=Point(L.Toe)-Point(L.Ankle);
        const FQuat FootTurn=FQuat::FindBetweenNormals((Tip-Point(L.Hip)).GetSafeNormal2D(),(Goal-Hip).GetSafeNormal2D());
        const FVector End=FootTurn.RotateVector(EndBone);
        FVector Ankle=Goal-End;
        const FVector Direction=(Ankle-Hip).GetSafeNormal();
        const double Reach=FMath::Clamp((Ankle-Hip).Size(),FMath::Abs(A-B)+.01,A+B-.01);
        Ankle=Hip+Direction*Reach;
        Goal=Ankle+End;
        const FVector Hint=FootTurn.RotateVector(Point(L.Knee)-Point(L.Hip));
        const FVector Out=(Hint-Direction*FVector::DotProduct(Hint,Direction)).GetSafeNormal();
        const double Along=(Reach*Reach+A*A-B*B)/(2.*Reach);
        const FVector Bend=Hip+Direction*Along+Out*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
        auto Aim=[&](int32 Joint,int32 Next,FVector From,FVector To)
        {
            Pose[Joint].SetLocation(From);
            Pose[Joint].SetRotation(FQuat::FindBetweenVectors(Point(Next)-Point(Joint),To-From)*Bind[Joint].GetRotation());
        };
        Aim(L.Hip,L.Knee,Hip,Bend);
        Aim(L.Knee,L.Ankle,Bend,Ankle);
        Aim(L.Ankle,L.Toe,Ankle,Goal);
        Pose[L.Toe].SetLocation(Goal);
        Pose[L.Toe].SetRotation(FootTurn*Bind[L.Toe].GetRotation());
    }
    for(int32 I=0;I<Pose.Num();++I)
        Mesh->BoneSpaceTransforms[I]=Parent[I]==INDEX_NONE?Pose[I]:Pose[I].GetRelativeTransform(Pose[Parent[I]]);
    Mesh->MarkRefreshTransformDirty();
}
