#include "CatVisual.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"

void FCatVisual::Setup(AActor* Owner,USceneComponent* Root)
{
    if(!Owner||!Root||Skin.IsValid()||Owner->GetNetMode()==NM_DedicatedServer)return;
    USkeletalMesh* Asset=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Cat/SK_Bengal.SK_Bengal"));
    if(!Asset)
    {
        UE_LOG(LogTemp,Error,TEXT("TD missing /Game/Cat/SK_Bengal. Run Tools/ImportCat.py"));
        return;
    }
    const auto& Ref=Asset->GetRefSkeleton();
    bool Valid=true;
    auto Id=[&](const FString& Name)
    {
        int32 Index=Ref.FindBoneIndex(FName(*Name));
        if(Index==INDEX_NONE)
        {
            UE_LOG(LogTemp,Error,TEXT("TD Bengal missing bone %s"),*Name);
            Valid=false;
        }
        return Index;
    };
    Spine=Id(TEXT("Spine"));
    Chest=Id(TEXT("Chest"));
    Croup=Id(TEXT("Croup"));
    Neck=Id(TEXT("Neck"));
    Face=Id(TEXT("Face"));
    for(int32 I=0;I<8;++I)Tail[I]=Id(FString::Printf(TEXT("Tail%d"),I));
    for(int32 I=0;I<4;++I)
    {
        FLimb& Limb=Legs[I];
        const FString Side=(I%2)?TEXT("L"):TEXT("R");
        const bool Front=I<2;
        Limb.Upper=Id(FString(Front?TEXT("Shoulder"):TEXT("Hip"))+Side);
        Limb.Lower=Id(FString(Front?TEXT("Elbow"):TEXT("Knee"))+Side);
        if(!Front)Limb.Hock=Id(FString(TEXT("Hock"))+Side);
        Limb.Wrist=Id(FString(Front?TEXT("Wrist"):TEXT("Ankle"))+Side);
        Limb.Foot=Id(FString(Front?TEXT("Paw"):TEXT("Pad"))+Side);
        if(Front)
        {
            Limb.Ear=Id(FString(TEXT("Ear"))+Side);
            Limb.Lid=Id(FString(TEXT("Lid"))+Side);
        }
    }
    if(!Valid)return;

    Bind=Ref.GetRefBonePose();
    Parents.SetNum(Bind.Num());
    for(int32 I=0;I<Bind.Num();++I)
    {
        Parents[I]=Ref.GetParentIndex(I);
        if(Parents[I]!=INDEX_NONE)Bind[I]*=Bind[Parents[I]];
    }
    // Derive the import basis once. FBX readers may choose different bone rolls.
    const FVector Heading=Bind[Chest].GetLocation()-Bind[Croup].GetLocation();
    const FQuat Basis=FRotationMatrix::MakeFromZX(FVector::UpVector,Heading).ToQuat();
    const double Scale=719./FMath::Max(.1,Heading.Size2D());
    const FVector Center=FVector(400.,0.,670.)-Basis.UnrotateVector(Bind[Chest].GetLocation())*Scale;
    const FTransform ToLocal(Basis.Inverse(),Center,FVector(Scale));
    for(FTransform& Bone:Bind)Bone*=ToLocal;
    Posed=Bind;
    UE_LOG(LogTemp,Display,TEXT("TD Bengal bones=%d scale=%.3f face=%s paw=%s"),
           Bind.Num(),Scale,*Bind[Face].GetLocation().ToString(),*Bind[Legs[0].Foot].GetLocation().ToString());

    auto* Mesh=NewObject<UPoseableMeshComponent>(Owner);
    Mesh->SetupAttachment(Root);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetSkinnedAssetAndUpdate(Asset);
    Mesh->SetCastShadow(true);
    Mesh->SetBoundsScale(1.7f);
    Mesh->RegisterComponent();
    Skin=Mesh;
    Animate(0.f,0.f,0.f,0,0.f);
    bStarted=false;
}

void FCatVisual::Animate(float Delta,float Time,float Speed,int32 Pose,float Phase)
{
    auto* Mesh=Skin.Get();
    if(!Mesh||Bind.Num()!=Mesh->BoneSpaceTransforms.Num())return;
    const float Dt=FMath::Clamp(Delta,0.f,.1f);
    auto Ease=[&](float& Value,float Target,float Rate)
    {
        Value=bStarted?FMath::Lerp(Value,Target,1.f-FMath::Exp(-Dt*Rate)):Target;
    };
    const bool Moving=(Pose==1||Pose==5||Pose==8||Pose==10);
    Ease(Stride,Moving?FMath::Clamp(Speed/330.f,0.f,1.f):0.f,10.f);
    Ease(Gallop,Pose==5||Pose==10?1.f:0.f,8.f);
    Ease(Rest,Pose==2||Pose==3?1.f:0.f,Pose==2||Pose==3?3.1f:7.f);
    Ease(Sleep,Pose==2?1.f:0.f,3.5f);
    Ease(Watch,Pose==4?1.f:0.f,5.f);
    Ease(Swat,Pose==6?1.f:0.f,14.f);
    Ease(Hold,Pose==7?1.f:0.f,10.f);
    Ease(Sniff,Pose==8?1.f-.69f*Stride:0.f,5.f);
    Ease(Turn,Pose==9?1.f:0.f,4.5f);
    // Rock onto the left paw, cock the right wrist, then reach down.
    // Contact coincides with the authoritative impact at phase .76.
    const float Strike=Pose==6?FMath::SmoothStep(.47f,.76f,Phase):Pose==7?1.f:0.f;
    Ease(Reach,Strike,42.f);
    bStarted=true;
    const float Action=FMath::Min(1.f,Swat+Hold);
    const float Windup=Swat*(1.f-Reach);
    const float Span=710.f+365.f*Gallop;
    Cycle=FMath::Frac(Cycle+Dt*FMath::Clamp(Speed/Span,0.f,3.9f));
    constexpr float Circle=2.f*PI;
    const float Trot=Cycle*Circle;
    const float Breath=FMath::Sin(Time*2.35f);
    const float Side=FMath::Sin(Trot);
    const float Bob=FMath::Cos(Trot*2.f);
    const float Sweep=FMath::Sin(Time*.93f)+.35f*FMath::Sin(Time*1.73f);
    const float Low=297.f*Rest+73.f*Sleep;
    const float FrontDrop=Low+106.f*Watch+Action*(129.f+91.f*Reach)+261.f*Sniff;
    const float RearDrop=Low+79.f*Watch+54.f*Action+41.f*Sniff;
    const float Roll=Stride*Side*2.6f;
    auto Set=[&](int32 Joint,const FVector& At,const FQuat& Rotation)
    {
        Posed[Joint].SetTranslation(At);
        Posed[Joint].SetRotation((Rotation*Bind[Joint].GetRotation()).GetNormalized());
    };
    auto Point=[&](int32 I){return Bind[I].GetLocation();};
    auto Local=[&](int32 I){return Posed[I].GetLocation();};
    auto Follow=[&](int32 Parent,int32 I,const FQuat& Q)->FVector
    {
        return Local(Parent)+Q.RotateVector(Point(I)-Point(Parent));
    };
    auto Tilt=[](double P,double Y=0.,double R=0.){return FRotator(P,Y,R).Quaternion();};
    const FQuat ChestQ=Tilt(-3.f*Watch-8.f*Action-11.f*Sniff,-2.f*Side*Stride,Roll-5.f*Swat);
    const FQuat RearQ=Tilt(3.f*Action,2.7f*Side*Stride,-Roll);
    const double Bounce=Stride*(Bob*(9.f+11.f*Gallop)-21.f);
    const FVector FrontMotion(14.f*Stride*FMath::Sin(2.f*Trot)+101.f*Reach-46.f*Windup,
                              16.f*Side*Stride-48.f*Windup,Bounce-FrontDrop+6.*Breath);
    const FVector RearMotion(-17.f*Stride*Bob, -17.f*Side*Stride,
                             -16.*Stride-Bob*Stride*10.-RearDrop+2.*Breath);
    Set(Chest,Point(Chest)+FrontMotion,ChestQ);
    Set(Croup,Point(Croup)+RearMotion,RearQ);
    Set(Spine,Point(Spine)+.5*(FrontMotion+RearMotion),FQuat::Slerp(RearQ,ChestQ,.5));

    const float Scan=(8.f*Sweep+6.f*Turn)*(1.f-.68f*Stride)*(1.f-Action)*(1.f-Watch)*(1.f-Sleep);
    const double Upward=Watch*FMath::Clamp((Target.Z-345.)/FMath::Max(860.,Target.Size2D()),0.,.90);
    const FQuat NeckQ=Tilt(-10.+56.*Upward-28.*Watch-41.*Action-53.*Sniff-43.*Sleep-10.*Gallop+Breath*1.3,
                           Scan*.5+16.*Turn+23.*Sleep,Roll*.45);
    const FQuat FaceQ=Tilt(-8.+80.*Upward-33.*Watch-42.*Action-49.*Sniff-24.*Sleep-11.*Gallop+Breath*2.2+Side*Stride*2.1,
                           Scan+46.*Turn+51.*Sleep+Sniff*6.*FMath::Sin(Time*4.8f),Roll*.5+4.*Watch-15.*Sleep);
    Set(Neck,Follow(Chest,Neck,ChestQ),NeckQ);
    Set(Face,Follow(Neck,Face,NeckQ)+FVector(0.,0.,Sniff*12.*FMath::Sin(Time*5.9f)-133.*Sleep),FaceQ);
    const float Blink=FMath::Max(Sleep,.94f*FMath::SmoothStep(.983f,1.f,FMath::Cos(1.58f*Time+.33f*Breath)));
    for(int32 I=0;I<2;++I)
    {
        const int32 Ear=Legs[I].Ear,Lid=Legs[I].Lid;
        const float Sign=Point(Ear).Y>0.?1.f:-1.f;
        const float Twitch=FMath::SmoothStep(.92f,1.f,FMath::Sin(2.2f*Time+I*2.9f));
        Set(Ear,Follow(Face,Ear,FaceQ),FaceQ*Tilt(5.*Twitch,Sign*(17.*Turn+8.*Twitch),Sign*(15.*Action+9.*Twitch+12.*Sleep)));
        Set(Lid,Follow(Face,Lid,FaceQ),FaceQ);
        const FVector Axis=Bind[Lid].GetRotation().UnrotateVector(FVector::UpVector).GetAbs();
        FVector Scale=Bind[Lid].GetScale3D();
        const int32 Vertical=Axis.Z>=Axis.X&&Axis.Z>=Axis.Y?2:(Axis.X>=Axis.Y?0:1);
        Scale[Vertical]*=1.-.975*Blink;
        Posed[Lid].SetScale3D(Scale);
    }

    // Tail follows the moving pelvis. The wave reaches the tip after the base.
    FVector Base=Follow(Croup,Tail[0],RearQ);
    for(int32 I=0;I<8;++I)
    {
        const float U=I/7.f;
        const float Wag=FMath::Sin(Time*(1.85f+1.7f*Watch)-1.9f*U);
        const double Lift=17.+25.*Stride-10.*Gallop+21.*Watch+2.*Rest+9.*Action;
        const FQuat Q=Tilt(-Lift*(1.-.34*U)+5.*Wag*U,
                           (9.+U*30.)*Wag*(1.-Sleep*.84)+64.*Rest*U);
        Set(Tail[I],Base,Q);
        if(I<7)Base+=Q.RotateVector(Point(Tail[I+1])-Point(Tail[I]));
    }

    // Two-bone elbow/knee solve. Phase runs on distance, so paws travel back
    // at walking speed throughout stance. The hock is a second lever behind the ankle.
    for(int32 I=0;I<4;++I)
    {
        const FLimb& L=Legs[I];
        const bool Front=I<2,Right=Point(L.Foot).Y>0.;
        const int32 End=Front?L.Wrist:L.Hock;
        const float Sign=Right?1.f:-1.f;
        const float Contact=.59f-.18f*Gallop;
        const float Gait=FMath::Frac(Cycle+(Right?0.f:.5f)+(Front?0.f:.36f+.14f*Gallop));
        const float U=FMath::Clamp((Gait-Contact)/(1.f-Contact),0.f,1.f);
        const float Arc=FMath::Square(FMath::Sin(U*PI));
        const float X=Span*(.5f*Contact-Gait+FMath::SmoothStep(0.f,1.f,U))*Stride;
        const float Raise=(Front?102.f:89.f)*(1.f+.64f*Gallop)*Arc*Stride;
        const FVector Step(X+(Front?171.:103.)*Rest,Sign*Arc*16.*Stride,Raise);
        FVector Paw=Point(L.Foot)+Step;
        FQuat PawQ=Tilt(-18.*Arc*Stride*FMath::Sin(Circle*U));
        FVector Pivot=Front?Follow(Chest,L.Upper,ChestQ):Follow(Croup,L.Upper,RearQ);
        Pivot.X+=.29*X;
        if(Front&&Right)
        {
            const double Cock=Pose==6?FMath::SmoothStep(.04,.39,double(Phase)):1.;
            const FVector Peak(579.,203.,445.);
            const FVector Above=FMath::Lerp(Point(L.Foot),Peak,Cock);
            const FVector Touch=Target+FVector(0.,0.,90.);
            FVector Swing=FMath::Lerp(Above,Touch,double(Reach));
            Swing.Z+=FMath::Sin(Reach*PI)*114.;
            Swing.Y+=FMath::Sin(Reach*PI)*67.;
            Paw=FMath::Lerp(Paw,Swing,double(Action));
            PawQ=FQuat::Slerp(PawQ,Tilt(-4.-19.*Cock*(1.-Reach),-13.*Windup,9.*Windup),double(Action));
        }
        FVector Wrist=Paw+PawQ.RotateVector(Point(L.Wrist)-Point(L.Foot));
        FVector Goal=Front?Wrist:Wrist+Tilt(58.*Rest+10.*Stride*Arc).RotateVector(Point(End)-Point(L.Wrist));
        const double A=FVector::Distance(Point(L.Lower),Point(L.Upper));
        const double B=FVector::Distance(Point(End),Point(L.Lower));
        const FVector Axis=(Goal-Pivot).GetSafeNormal();
        const double Length=FMath::Clamp(FVector::Distance(Pivot,Goal),FMath::Abs(A-B)+1.,A+B-1.);
        // Protract the scapula a little for a long reach, but never detach
        // the shoulder from the ribcage to force a missed swing to connect.
        const FVector Correction=Goal-Axis*Length-Pivot;
        if(Front&&Right&&Action>.05f)
        {
            Pivot+=Correction.GetClampedToMaxSize(78.);
            const FVector Residual=Goal-(Pivot+Axis*Length);
            Paw-=Residual;Wrist-=Residual;Goal-=Residual;
        }
        else Pivot+=Correction;
        const FVector Pole(Front?-1.:1.,Sign*(.04+.18*Rest),Front&&Right?.02-.98*Action:.02);
        const FVector Out=(Pole-Axis*FVector::DotProduct(Pole,Axis)).GetSafeNormal();
        const double Along=(Length*Length+A*A-B*B)/(2.*Length);
        const FVector Joint=Pivot+Axis*Along+Out*FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
        auto Aim=[&](int32 AIndex,int32 BIndex,const FVector& Start,const FVector& Finish)
        {
            Set(AIndex,Start,FQuat::FindBetweenVectors(Point(BIndex)-Point(AIndex),Finish-Start));
        };
        Aim(L.Upper,L.Lower,Pivot,Joint);
        Aim(L.Lower,End,Joint,Goal);
        if(!Front)Aim(L.Hock,L.Wrist,Goal,Wrist);
        Set(L.Wrist,Wrist,PawQ);
        Set(L.Foot,Paw,PawQ);
    }
    for(int32 I=0;I<Posed.Num();++I)
    {
        const int32 Parent=Parents[I];
        Mesh->BoneSpaceTransforms[I]=Parent==INDEX_NONE?Posed[I]:Posed[I].GetRelativeTransform(Posed[Parent]);
    }
    Mesh->MarkRefreshTransformDirty();
}
