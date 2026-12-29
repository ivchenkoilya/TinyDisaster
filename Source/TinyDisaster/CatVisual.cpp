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
    Jaw=Ref.FindBoneIndex(FName(TEXT("Jaw")));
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
            if(Jaw!=INDEX_NONE)
            {
                Limb.Cover=Id(FString(TEXT("Cover"))+Side);
                Limb.Eye=Id(FString(TEXT("Eye"))+Side);
                Limb.Whisker=Id(FString(TEXT("Whisker"))+Side);
            }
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
    // The visual root eases towards each network target. Integrate the motion
    // actually drawn, including short corrections and the final part of a stop.
    const FTransform& World=Mesh->GetComponentTransform();
    const FVector Root=World.GetLocation();
    const double Yaw=World.Rotator().Yaw;
    const double Distance=FVector::Dist2D(Root,PreviousRoot);
    const bool Continuous=bStarted&&Dt>0.f&&Delta<.17f&&Distance<580.;
    const float TurnDelta=Continuous?float(FMath::FindDeltaAngleDegrees(PreviousYaw,Yaw)):0.f;
    const float Travelled=Continuous?float(Distance):0.f;
    PreviousRoot=Root;
    PreviousYaw=Yaw;
    const float InvDt=1.f/FMath::Max(.001f,Dt);
    const bool Moving=(Pose==1||Pose==5||Pose==8)&&Phase<1.f;
    const float Progress=Moving?(Continuous?FMath::Min(Speed,Travelled*InvDt):Speed):0.f;
    const float Before=Stride;
    Ease(Stride,FMath::SmoothStep(12.f,420.f,Progress),Pose==6?22.f:(Moving?14.f:10.f));
    Ease(Load,FMath::Clamp((Stride-Before)*InvDt*.165f,-1.f,1.f),11.f);
    Ease(Bank,FMath::Clamp(TurnDelta*InvDt/220.f,-1.f,1.f),13.f);
    Ease(Trail,Bank,5.4f);
    Ease(PivotStep,FMath::SmoothStep(20.f,148.f,FMath::Abs(TurnDelta)*InvDt),10.f);
    Ease(Gallop,Pose==5||Pose==10?1.f:0.f,8.f);
    Ease(Rest,Pose==2||Pose==3?1.f:0.f,Pose==2||Pose==3?3.1f:7.f);
    Ease(Sleep,Pose==2?1.f:0.f,3.5f);
    Ease(Watch,Pose==4?1.f:0.f,5.f);
    Ease(Sniff,Pose==8?1.f-.69f*Stride:0.f,5.f);
    Ease(Turn,Pose==9?1.f:0.f,4.5f);
    // Sample the server clock directly. Filtering the strike would put the paw
    // behind the impact on slower clients. A miss cuts from 6 straight to 9.
    constexpr float Impact=.76f;
    if(Pose==6||Pose==7)
    {
        StrikeAt=Target;
        StrikePhase=Pose==6?FMath::Min(Phase,Impact):Impact;
        Recovery=Pose==6?0.f:Phase;
    }
    else if(Recovery<1.f)
    {
        if(Pose==9&&StrikePhase>.60f)StrikePhase=Impact;
        Recovery=FMath::Min(1.f,Recovery+Dt*2.7f);
    }
    const bool InFlight=Pose==10&&Phase<1.f;
    if(bLeaping&&!InFlight&&Continuous)LandingAge=0.f;
    LandingAge=Continuous?FMath::Min(1.f,LandingAge+Dt):1.f;
    bLeaping=InFlight;
    bStarted=true;
    const float Return=FMath::SmoothStep(.15f,.90f,Recovery);
    const float Action=FMath::SmoothStep(.01f,.26f,StrikePhase)*(1.f-Return);
    const float Cock=FMath::SmoothStep(.06f,.42f,StrikePhase);
    const float Drive=FMath::Square(FMath::Clamp((StrikePhase-.50f)/(Impact-.50f),0.f,1.f));
    const float FollowThrough=1.f-FMath::Square(1.f-FMath::Min(1.f,Recovery/.27f));
    const float Reach=Action*Drive;
    const float Windup=Action*Cock*(1.f-Drive);
    const float Twist=5.f*Windup-Reach*(5.f+5.f*FollowThrough);
    const float Span=710.f+365.f*Gallop;
    const float PivotTravel=FMath::DegreesToRadians(FMath::Abs(TurnDelta))*350.f;
    if(!bLeaping&&Action<.01f&&Rest<.25f)
        Cycle=FMath::Frac(Cycle+FMath::Min(.34f,FMath::Max(Travelled,PivotTravel)/Span));
    constexpr float Circle=2.f*PI;
    const float Trot=Cycle*Circle;
    const float Breath=FMath::Sin(Time*2.35f);
    const float Side=FMath::Sin(Trot);
    const float Bob=FMath::Cos(Trot*2.f);
    const float Sweep=FMath::Sin(Time*.93f)+.35f*FMath::Sin(Time*1.73f);
    const float Low=297.f*Rest+73.f*Sleep;
    const float FrontDrop=Low+106.f*Watch+Action*(129.f+91.f*Reach)+261.f*Sniff;
    const float RearDrop=Low+79.f*Watch+54.f*Action+41.f*Sniff;
    const float Curve=Bank*(1.f-Action)*(1.f-Rest);
    const float Roll=Stride*Side*2.6f-4.6f*Curve;
    // Pose 10 already supplies a ballistic root arc. Draw one gathered leap,
    // then let the shoulders take the landing a fraction before the pelvis.
    const float Air=bLeaping?FMath::Square(FMath::Sin(PI*Phase)):0.f;
    const float Extension=Air*(1.f-2.f*Phase);
    auto Absorb=[&](float Delay)
    {
        const float Age=LandingAge-Delay;
        return FMath::SmoothStep(0.f,.085f,Age)*(1.f-FMath::SmoothStep(.085f,.34f,Age));
    };
    const float LandFront=Absorb(0.f),LandRear=Absorb(.058f);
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
    const FQuat ChestQ=Tilt(-3.f*Watch-8.f*Action-11.f*Sniff+18.f*Extension-3.f*LandFront,
                            -2.f*Side*Stride+Twist+4.f*Curve,Roll-5.f*Action);
    const FQuat RearQ=Tilt(3.f*Action-11.f*Extension,2.7f*Side*Stride-.25f*Twist-6.f*Curve,-2.6f*Stride*Side-1.7f*Curve);
    const double Bounce=Stride*(Bob*(9.f+11.f*Gallop)-21.f);
    const float Flex=Gallop*Stride*(1.f-Action)*FMath::Sin(2.f*Trot-.46f);
    const FVector FrontMotion(14.f*Stride*FMath::Sin(2.f*Trot)+(108.f+24.f*FollowThrough)*Reach-46.f*Windup+14.f*Flex-20.f*Load+32.f*Air,
                              16.f*Side*Stride-53.f*Action+12.f*Reach+18.f*Curve,Bounce-FrontDrop+6.*Breath-54.*LandFront-15.*FMath::Abs(Load));
    const FVector RearMotion(-17.f*Stride*Bob-14.f*Flex-23.f*Air, -17.f*Side*Stride-12.f*Curve,
                             -16.*Stride-Bob*Stride*10.-RearDrop+2.*Breath-39.*LandRear);
    Set(Chest,Point(Chest)+FrontMotion,ChestQ);
    Set(Croup,Point(Croup)+RearMotion,RearQ);
    Set(Spine,Point(Spine)+.5*(FrontMotion+RearMotion)+FVector(0.,-18.*Curve,12.*Air-13.*Flex),FQuat::Slerp(RearQ,ChestQ,.5));

    const float Scan=(8.f*Sweep+6.f*Turn)*(1.f-.68f*Stride)*(1.f-Action)*(1.f-Watch)*(1.f-Sleep);
    const double Upward=Watch*FMath::Clamp((Target.Z-345.)/FMath::Max(860.,Target.Size2D()),0.,.90);
    const bool Seeing=!Focus.IsNearlyZero()&&Focus.X>300.;
    const FVector LookRay=Focus-Local(Chest)-FVector(295.,0.,245.);
    const float Bearing=Seeing?float(LookRay.Rotation().Yaw):0.f;
    const float Declination=Seeing?float(LookRay.Rotation().Pitch):0.f;
    const float Track=(1.f-Sleep)*(1.f-Sniff);
    Ease(FocusYaw,FMath::Clamp(Bearing,-26.f,26.f)*Track*(1.f-.6f*Action),8.2f);
    const float Down=Seeing?FMath::Clamp(Declination+12.f+22.f*Watch+36.f*Action,-19.f,12.f):0.f;
    Ease(FocusPitch,Down*Track,7.4f);
    const FQuat NeckQ=Tilt(-10.+FocusPitch*.48+56.*Upward-28.*Watch-41.*Action-53.*Sniff-43.*Sleep-10.*Gallop+Breath*1.3,
                           Scan*.5+FocusYaw*.53+16.*Turn+23.*Sleep+6.*Curve,Roll*.45);
    const FQuat FaceQ=Tilt(-8.+FocusPitch+80.*Upward-33.*Watch-42.*Action-49.*Sniff-24.*Sleep-11.*Gallop+Breath*2.2+Side*Stride*2.1,
                           Scan+FocusYaw+46.*Turn+51.*Sleep+Sniff*6.*FMath::Sin(Time*4.8f)+10.*Curve,Roll*.35+4.*Watch-15.*Sleep);
    Set(Neck,Follow(Chest,Neck,ChestQ),NeckQ);
    Set(Face,Follow(Neck,Face,NeckQ)+FVector(0.,0.,Sniff*12.*FMath::Sin(Time*5.9f)-133.*Sleep),FaceQ);
    // Fast fixation followed by a slower neck turn. At rest the small eye
    // movements hold briefly between saccades instead of sweeping constantly.
    const float Beat=FMath::Fmod(Time,13.4f);
    auto Pulse=[](float X,float A,float B,float C,float D)
    {
        return FMath::SmoothStep(A,B,X)*(1.f-FMath::SmoothStep(C,D,X));
    };
    const float BlinkCycle=FMath::Max3(Pulse(Beat,1.26f,1.35f,1.39f,1.55f),
        Pulse(Beat,5.81f,5.91f,5.95f,6.13f),Pulse(Beat,10.54f,10.69f,10.76f,10.97f));
    const float Blink=FMath::Max(Sleep,BlinkCycle*(1.f-Action)*(1.f-.86f*Air));
    const float Peek=Pulse(Beat,.72f,.84f,2.01f,2.13f)-Pulse(Beat,3.4f,3.49f,5.04f,5.17f)
        +Pulse(Beat,7.26f,7.4f,8.57f,8.76f)-.81f*Pulse(Beat,10.81f,10.95f,12.79f,12.92f);
    const FVector LocalSight=FaceQ.UnrotateVector(Focus-Local(Face))-FVector(194.,0.,35.);
    const float EyeH=Seeing?FMath::Clamp(float(LocalSight.Y/FMath::Max(255.,LocalSight.X))*16.f,-6.f,6.f):
        4.7f*Peek+1.2f*Curve;
    const float EyeV=Seeing?FMath::Clamp(float(LocalSight.Z/FMath::Max(355.,LocalSight.X))*7.f,-4.f,4.f):
        .8f*Breath+1.25f*Peek-1.9f*Sniff;
    Ease(EyeY,EyeH,25.f);
    Ease(EyeZ,EyeV,21.f);
    const float Chirp=.89f*Pulse(Beat,3.51f,3.69f,3.79f,4.07f)*(1.f-Stride)
        +.83f*Watch*Pulse(Phase,.13f,.38f,.53f,.92f);
    Ease(Mouth,FMath::Clamp(Chirp+.12f*Sniff+.23f*Gallop+.40f*Windup+.056f*Gallop*Breath,
        0.f,1.f)*(1.f-Sleep),14.f);
    if(Jaw!=INDEX_NONE)Set(Jaw,Follow(Face,Jaw,FaceQ),FaceQ*Tilt(-9.*Mouth));
    for(int32 I=0;I<2;++I)
    {
        const FLimb& L=Legs[I];
        const int32 Ear=L.Ear,Lid=L.Lid;
        const float Sign=Point(Ear).Y>0.?1.f:-1.f;
        const float Flick=Pulse(Beat,I?8.3f:2.03f,I?8.37f:2.11f,I?8.42f:2.16f,I?8.68f:2.39f)
            +.65f*Pulse(Beat,6.11f+.14f*I,6.20f+.14f*I,6.24f+.14f*I,6.44f+.14f*I);
        Ease(EarAim[I],FMath::Clamp(.34f*Bearing,-14.f,14.f)+Sign*(18.f*Flick+16.f*Turn-
            5.f*Watch+5.f*Curve+1.25f*FMath::Sin(Time*3.6f+.62f*I)),15.f-I*3.f);
        Set(Ear,Follow(Face,Ear,FaceQ),FaceQ*Tilt(7.*Flick-5.*Air-4.*LandFront,
            EarAim[I],Sign*(15.*Action+8.*Flick+11.*Sleep+7.*Gallop)));
        auto CloseLid=[&](int32 Bone,float Squash)
        {
            const FVector Axis=Bind[Bone].GetRotation().UnrotateVector(FVector::UpVector).GetAbs();
            FVector Scale=Bind[Bone].GetScale3D();
            const int32 Vertical=Axis.Z>=Axis.X&&Axis.Z>=Axis.Y?2:(Axis.X>=Axis.Y?0:1);
            Scale[Vertical]*=Squash;
            Posed[Bone].SetScale3D(Scale);
        };
        Set(Lid,Follow(Face,Lid,FaceQ),FaceQ);
        const float Aperture=1.f-.996f*Blink;
        CloseLid(Lid,Aperture);
        if(L.Eye!=INDEX_NONE)
        {
            Set(L.Eye,Follow(Face,L.Eye,FaceQ)+FaceQ.RotateVector(FVector(0.,EyeY,EyeZ)*double(1.f-Blink)),FaceQ);
            Set(L.Cover,Follow(Face,L.Cover,FaceQ)+FaceQ.RotateVector(FVector(24.*(1.-Aperture*Aperture),0.,0.)),FaceQ);
            CloseLid(L.Cover,Aperture);
            const float Forward=FMath::Clamp(.13f*Breath+.78f*Sniff+.58f*Watch+.86f*Windup-
                .46f*Gallop-.29f*Reach,-.65f,1.f);
            const float Droop=.48f*Sleep+.28f*Mouth+.18f*Breath-.35f*Load+.3f*LandFront;
            Set(L.Whisker,Follow(Face,L.Whisker,FaceQ),FaceQ*Tilt(0.,-Sign*Forward*10.,Sign*Droop*5.));
        }
    }

    // The tip follows a slower turn signal and adds a small independent curl.
    TailPhase=FMath::Fmod(TailPhase+Dt*(1.58f+1.42f*Watch+.54f*Stride+.73f*Action),Circle);
    FVector Base=Follow(Croup,Tail[0],RearQ);
    for(int32 I=0;I<8;++I)
    {
        const float U=I/7.f;
        const float Wag=FMath::Sin(TailPhase-2.08f*U)+.17f*FMath::Sin(2.f*TailPhase-3.4f*U);
        const float Curl=FMath::SmoothStep(.48f,1.f,U)*FMath::Sin(3.f*TailPhase-4.1f*U);
        const double Lift=19.+24.*Stride-10.*Gallop+21.*Watch+5.*Rest+9.*Action+19.*Air;
        const double Lag=FMath::Lerp(Bank,Trail,U)*(1.-Rest);
        const FQuat Q=Tilt(-Lift*(1.-.34*U)+5.*Wag*U+5.*Curl-8.*LandRear*U,
                           (9.+U*29.)*Wag*(1.-Sleep*.84-Gallop*.39)+65.*Rest*U
                           -(8.+22.*U)*Lag+(5.+9.*Watch)*Curl*(1.-Sleep));
        Set(Tail[I],Base,Q);
        if(I<7)Base+=Q.RotateVector(Point(Tail[I+1])-Point(Tail[I]));
    }

    // Two-bone elbow/knee solve. Phase runs on distance, so paws travel back
    // at walking speed throughout stance. The hock is a second lever behind the ankle.
    for(int32 I=0;I<4;++I)
    {
        FLimb& L=Legs[I];
        const bool Front=I<2,Right=Point(L.Foot).Y>0.;
        const int32 End=Front?L.Wrist:L.Hock;
        const float Sign=Right?1.f:-1.f;
        const float Contact=.605f-.18f*Gallop;
        // Four separate walking beats converge on diagonal pairs in pursuit.
        const float Gait=FMath::Frac(Cycle+(Right?0.f:.5f)+(Front?0.f:.255f+.245f*Gallop));
        const float U=FMath::Clamp((Gait-Contact)/(1.f-Contact),0.f,1.f);
        const float Arc=FMath::Square(FMath::Sin(U*PI));
        const float Travel=Stride*(1.f-Action)*(1.f-Air);
        const float TurnStep=PivotStep*(1.f-Travel)*(1.f-Action)*(1.f-Rest)*(1.f-Air);
        const float ReachPhase=.5f*Contact-Gait+FMath::SmoothStep(0.f,1.f,U);
        const float X=Span*ReachPhase*Travel;
        const float Raise=(Front?95.f:84.f)*(1.f+.56f*Gallop)*Arc*Travel+61.f*Arc*TurnStep;
        const float Across=(Front?1.f:-1.f)*Curve*ReachPhase*(73.f*Travel+167.f*TurnStep);
        const FVector Step(X+(Front?171.:103.)*Rest+(Front?141.:-113.)*Air,
                           Sign*Arc*16.*Travel+Across,Raise+(Front?83.:146.)*Air);
        FVector Paw=Point(L.Foot)+Step;
        // Lock the sole in world XY throughout support. Limit drift at abrupt
        // reversals and release the offset smoothly during the first half of swing.
        const bool Support=Continuous&&Action<.01f&&!bLeaping&&Rest<.12f&&
                           (Travel>.22f||TurnStep>.25f);
        if(!Continuous)L.PlantCorrection=FVector::ZeroVector;
        if(Support&&U<=0.f)
        {
            FVector Offset=L.bOnGround?World.InverseTransformPosition(L.Plant)-Paw:FVector::ZeroVector;
            Offset.Z=0.;
            Offset.Y=FMath::Clamp(Offset.Y,-50.,50.);
            L.PlantCorrection=Offset.GetClampedToMaxSize(106.);
            Paw+=L.PlantCorrection;
            L.Plant=World.TransformPosition(Paw);
            L.bOnGround=true;
        }
        else
        {
            L.bOnGround=false;
            if(!Support)L.PlantCorrection*=FMath::Exp(-18.f*Dt);
            if(U>=.53f)L.PlantCorrection=FVector::ZeroVector;
            Paw+=L.PlantCorrection*double(1.f-FMath::SmoothStep(0.f,.53f,U));
        }
        const float Fold=Arc*Travel;
        FQuat PawQ=Tilt(-25.*Fold*FMath::Sin(Circle*U+.54f)-Air*(Front?13.:29.),
                        (Front?1.:-1.)*Curve*(4.+11.*Arc),Sign*4.*Fold);
        FVector Pivot=Front?Follow(Chest,L.Upper,ChestQ):Follow(Croup,L.Upper,RearQ);
        Pivot.X+=(Front?.33:.21)*X;
        Pivot.Z+=(Front?33.:19.)*Fold;
        if(Front&&Right&&Action>0.f)
        {
            // The wrist comes up outside the shoulder, then cuts across the
            // target along +X/-Y. The quadratic ends with speed at contact.
            const FVector Peak=FMath::Lerp(Point(L.Foot),FVector(517.,282.,415.),double(Cock));
            // Aim the leading toes at the chest. The ankle pivot sits well
            // behind the tip of the paw, especially at the scale of the explorer.
            FVector Touch=StrikeAt+FVector(-114.,30.,6.);
            Touch.Z=FMath::Max(Touch.Z,76.);
            const FVector Control=Touch+FVector(-124.,163.,93.);
            const FVector SwingStart=FMath::Lerp(Peak,Control,double(Drive));
            const FVector SwingEnd=FMath::Lerp(Control,Touch,double(Drive));
            FVector Swing=FMath::Lerp(SwingStart,SwingEnd,double(Drive));
            Swing+=FVector(64.,-126.,-10.)*double(Drive*FollowThrough);
            Swing.Z+=118.*FMath::Sin(Return*PI);
            Paw=FMath::Lerp(Paw,Swing,double(Action));
            PawQ=FQuat::Slerp(PawQ,Tilt(-23.*Cock+20.*Drive-18.*Return,
                9.*Cock-31.*Drive-13.*Drive*FollowThrough,10.*Cock-19.*Drive),double(Action));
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
