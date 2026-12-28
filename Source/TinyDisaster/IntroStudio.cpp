#include "IntroStudio.h"
#include "TinyItem.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace TDStudio
{
#include "../../Art/Explorer/ExplorerPose.inl"
    static float Ramp(float Time,float Start,float End){return FMath::SmoothStep(Start,End,Time);}
    static float Scale(float Time)
    {
        return FMath::Pow(1.f/36.f,Ramp(Time,15.f,17.9f));
    }
    const FVector Emitter(122,-22,119);
    const FVector Button(41,26,102);
}

AIntroStudio::AIntroStudio()
{
    bReplicates=false;
    PrimaryActorTick.bCanEverTick=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("StudioStage")));
    SetActorEnableCollision(false);
}

void AIntroStudio::BeginPlay()
{
    Super::BeginPlay();
    if(GetNetMode()==NM_DedicatedServer)return;
    SetActorLocation(FVector(85000,0,0));
    auto Mount=[this](USceneComponent* Component,const FVector& Location)
    {
        Component->SetupAttachment(GetRootComponent());
        Component->SetRelativeLocation(Location);
        Component->SetCanEverAffectNavigation(false);
        Component->RegisterComponent();
    };
    auto Mesh=[&](const TCHAR* Name,const FVector& Location,FRotator Heading=FRotator::ZeroRotator)
    {
        auto* C=NewObject<UStaticMeshComponent>(this);
        const FString Path=FString::Printf(TEXT("/Game/Pop/SM_%s.SM_%s"),Name,Name);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetRelativeRotation(Heading);
        Mount(C,Location);
        return C;
    };
    Mesh(TEXT("Lab"),FVector::ZeroVector);
    Cap=Mesh(TEXT("Start"),TDStudio::Button);
    Rotor=Mesh(TEXT("Iris"),TDStudio::Emitter,FRotator(0,90,0));
    Rotor->SetRelativeScale3D(FVector(1.22));
    for(int32 I=0;I<5;++I)
    {
        auto* C=Mesh(TEXT("Wave"),TDStudio::Emitter);
        C->SetCastShadow(false);
        Wave.Add(C);
    }
    auto Light=[&](FVector P,FLinearColor Color,float Power,float Radius,bool bShadow)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetAttenuationRadius(Radius);
        L->SetLightColor(Color);
        L->SetSourceRadius(12.f);
        L->SetCastShadows(bShadow);
        L->SetIntensity(Power);
        Mount(L,P);
        return L;
    };
    Light({-90,100,283},{1.f,.82f,.63f},87,580,true);
    Light({-118,-192,163},{.37f,.54f,1.f},65,536,false);
    Light({204,241,218},{.87f,.48f,.26f},91,461,false);
    Field=Light({90,-17,157},{.27f,.66f,1.f},23,451,true);
    Warning=Light({43,17,120},{1.f,.115f,.035f},0,209,false);
    auto* Skin=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Explorer/SK_Explorer.SK_Explorer"));
    if(!Skin)return;
    const auto& Ref=Skin->GetRefSkeleton();
    const int32 Hips=Ref.FindBoneIndex(TEXT("Hips")),Head=Ref.FindBoneIndex(TEXT("Head"));
    const int32 Right=Ref.FindBoneIndex(TEXT("RightArm")),Left=Ref.FindBoneIndex(TEXT("LeftArm"));
    if(Hips<0||Head<0||Right<0||Left<0)return;
    Bind=Ref.GetRefBonePose();
    for(int32 I=0;I<Bind.Num();++I)
    {
        const int32 Parent=Ref.GetParentIndex(I);
        if(Parent!=INDEX_NONE)Bind[I]*=Bind[Parent];
        int32 Joint=INDEX_NONE;
        for(int32 J=0;J<TDStudio::NumJoints;++J)
            if(TDStudio::Joints[J]==Ref.GetBoneName(I)){Joint=J;break;}
        Joints.Add(Joint);
    }
    Basis=FRotationMatrix::MakeFromZY(FVector::UpVector,Bind[Right].GetLocation()-Bind[Left].GetLocation()).ToQuat();
    RigScale=55.9162/FMath::Max(.01,Bind[Head].GetLocation().Z-Bind[Hips].GetLocation().Z);
    Origin=Basis.UnrotateVector(Bind[Hips].GetLocation())*RigScale;
    Explorer=NewObject<UPoseableMeshComponent>(this);
    Explorer->SetSkinnedAssetAndUpdate(Skin);
    Explorer->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Explorer/M_Explorer_0.M_Explorer_0")));
    Explorer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Explorer->SetRelativeRotation(Basis.Inverse());
    Explorer->SetBoundsScale(1.6f);
    Mount(Explorer,FVector::ZeroVector);
    Present(0);
}

void AIntroStudio::Present(float Elapsed)
{
    using namespace TDStudio;
    if(!Rotor||!Cap||!Field||!Warning)return;
    auto Cue=[&](float At,const TCHAR* Clip,float Volume,float Pitch)
    {
        if(Seconds<At&&Elapsed>=At&&Elapsed-At<.4f)
            if(auto* Waveform=TinyAudio::Find(Clip))UGameplayStatics::PlaySound2D(this,Waveform,Volume,Pitch);
    };
    Cue(5.93f,TEXT("HouseCloth"),.34f,1.02f);
    Cue(8.99f,TEXT("SwitchOn"),.55f,.89f);
    Cue(11.45f,TEXT("VacuumAlert"),.18f,1.35f);
    Cue(10.17f,TEXT("HouseRumble"),.43f,1.28f);
    Cue(14.86f,TEXT("HouseRumble"),.54f,.74f);
    Seconds=Elapsed;
    const float T=Seconds;
    const float Press=Ramp(T,8.8f,9.08f)*(1.f-Ramp(T,9.4f,9.77f));
    Cap->SetRelativeLocation(Button-FVector(0,0,1.4*Press));
    const float Charge=Ramp(T,9.f,14.7f);
    Rotor->SetRelativeRotation(FRotator(0,90.,T*8.+Charge*(T-9.)*106.));
    Field->SetIntensity(19+Charge*55+320*Ramp(T,14.72f,15.f)*(1-Ramp(T,15.f,15.45f)));
    Warning->SetIntensity(Ramp(T,10.7f,11.2f)*(8.f+7.f*FMath::Cos(T*6.3f)));
    for(int32 I=0;I<Wave.Num();++I)
    {
        const float Phase=Ramp(T,12.1f+I*.63f,15.2f+I*.63f);
        Wave[I]->SetVisibility(Phase>.001f&&Phase<.998f);
        Wave[I]->SetRelativeLocation(FMath::Lerp(Emitter,FVector(0,0,62),Phase));
        Wave[I]->SetRelativeRotation(FRotator(-90.*Phase,I*13.,0));
        Wave[I]->SetRelativeScale3D(FVector((1.-Phase)*.89+Phase*Scale(T)*.33));
    }
    PoseExplorer(T,Press);
}

void AIntroStudio::PoseExplorer(float T,float Press)
{
    using namespace TDStudio;
    if(!Explorer||Explorer->BoneSpaceTransforms.Num()!=Bind.Num())return;
    const auto& Ref=Explorer->GetSkinnedAsset()->GetRefSkeleton();
    const float S=Scale(T),Breath=FMath::Sin(T*2.3f);
    const float Reach=Ramp(T,6.25f,8.38f)*(1.f-Ramp(T,9.95f,11.43f));
    const float Shock=Ramp(T,11.f,12.8f);
    const FVector Offset=FVector(0,0,Idle.Z*.01+.4*Breath)-Origin;
    Explorer->SetRelativeScale3D(FVector(S*RigScale));
    Explorer->SetRelativeLocation(Offset*S);
    TArray<FQuat,TInlineAllocator<32>> Rotations;
    TArray<FVector,TInlineAllocator<32>> Points;
    for(int32 I=0;I<Bind.Num();++I)
    {
        const int32 Joint=Joints[I],Parent=Ref.GetParentIndex(I);
        auto& Bone=Explorer->BoneSpaceTransforms[I];
        const FQuat P=Parent<0?FQuat::Identity:Rotations[Parent];
        const auto V=Bone.GetLocation();
        Points.Add(Parent<0?V:Points[Parent]+P.RotateVector(V*Bind[Parent].GetScale3D()));
        if(Joint==INDEX_NONE){Rotations.Add(P*Bone.GetRotation());continue;}
        const auto& Q=Idle.Q[Joint];
        FQuat Delta=FQuat(Q[0],Q[1],Q[2],Q[3]).GetNormalized();
        if((Joint>=9&&Joint<=12)||Joint==16||Joint==20)
            Delta=FRotator(-8.*Reach+7.*Shock+.5*Breath,-6.*Shock,0).Quaternion()*Delta;
        if(Joint==17)
            Delta=FRotator(-4.-27.*Ramp(T,3.f,5.7f)+39.*Shock-25.*Ramp(T,15.f,17.f),17.*Reach-16.*Shock,0).Quaternion()*Delta;
        if((Joint>=13&&Joint<=15)||Joint>=21)
        {
            const float Side=Joint>=21?1.f:-1.f;
            Delta=FRotator(22.*Shock+Breath,0,Side*(13.*Shock+Breath)).Quaternion()*Delta;
        }
        const FQuat World=Basis*Delta*Basis.Inverse()*Bind[I].GetRotation();
        Rotations.Add(World);
        Bone.SetRotation((P.Inverse()*World).GetNormalized());
    }
    // Place the fingertips on the actuator. The wrist follows spring travel,
    // leaving shoulder and forearm lengths fixed throughout the approach.
    const int32 U=Ref.FindBoneIndex(TEXT("RightArm")),F=Ref.FindBoneIndex(TEXT("RightForeArm")),W=Ref.FindBoneIndex(TEXT("RightHand"));
    if(Reach>0&&U>=0&&F>=0&&W>=0)
    {
        const FVector Upper=Basis.UnrotateVector(Bind[F].GetLocation()-Bind[U].GetLocation())*RigScale;
        const FVector Lower=Basis.UnrotateVector(Bind[W].GetLocation()-Bind[F].GetLocation())*RigScale;
        const FVector Pivot=Basis.UnrotateVector(Points[U])*RigScale+Offset;
        // A fixed pronated hand tracks the lowest index/middle fingertip
        // on SK_Explorer. Solving for the palm centre instead clips the cap.
        const FQuat Hand=FRotator(-37,-7,0).Quaternion()*
            FRotationMatrix::MakeFromXY(FVector(0,-1,0),FVector(0,0,1)).ToQuat();
        const FVector TipFromWrist(18.72,-8.33,-9.45);
        const FVector Contact=Button+FVector(0,0,3.12-1.4*Press+8.*(1.-Ramp(T,8.23f,8.8f)));
        const FVector Desired=Contact-TipFromWrist-Pivot;
        const double A=Upper.Size(),B=Lower.Size(),D=FMath::Clamp(Desired.Size(),FMath::Abs(A-B)+.1,A+B-.05);
        const FVector Axis=Desired.GetSafeNormal();
        const FVector Pole=FVector::VectorPlaneProject(FVector(-.82,.48,-1.),Axis).GetSafeNormal();
        const double Along=(A*A-B*B+D*D)/(2.*D);
        const FVector Joint=Axis*Along+Pole*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
        const auto Fore=FQuat::FindBetweenVectors(Lower,Axis*D-Joint);
        auto Set=[&](int32 I,FQuat Delta)
        {
            const FQuat Goal=Basis*Delta*Basis.Inverse()*Bind[I].GetRotation();
            Rotations[I]=FQuat::Slerp(Rotations[I],Goal,Reach);
            Explorer->BoneSpaceTransforms[I].SetRotation((Rotations[Ref.GetParentIndex(I)].Inverse()*Rotations[I]).GetNormalized());
        };
        Set(U,FQuat::FindBetweenVectors(Upper,Joint));
        Set(F,Fore);
        Set(W,Hand);
    }
    Explorer->MarkRefreshTransformDirty();
}

void AIntroStudio::View(FVector& Eye,FVector& Focus,float& Lens) const
{
    using namespace TDStudio;
    const float T=Seconds;
    Lens=57;
    if(T<6)
    {
        const double U=Ramp(T,0,6);
        Eye=FMath::Lerp(FVector(90,306,216),FVector(39,263,180),U);
        Lens=64;
        Focus=FMath::Lerp(FVector(122,-22,89),FVector(86,-14,114),U);
    }
    else if(T<10)
    {
        Eye=FMath::Lerp(FVector(92,98,158),FVector(76,93,131),Ramp(T,6,10));
        Focus=FMath::Lerp(FVector(16,18,129),Button,Ramp(T,6,9));
        Lens=47;
    }
    else if(T<15)
    {
        Eye=FMath::Lerp(FVector(44,255,125),FVector(-112,164,92),Ramp(T,10,15));
        Focus=FVector(56,-9,118);
        Lens=65;
    }
    else
    {
        const float U=Ramp(T,15,18.7f);
        Eye=FMath::Lerp(FVector(-152,-171,92),FVector(7,-37,8),U);
        Focus=FVector(0,0,89*Scale(T));
        Lens=53;
    }
    Eye+=GetActorLocation();
    Focus+=GetActorLocation();
}
