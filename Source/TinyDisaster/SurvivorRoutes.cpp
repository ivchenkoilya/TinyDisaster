#include "TinyClimb.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

// A low edge observed from above and a high edge seen from below share the
// same route. Only static walkable surfaces can support a line. Sweep each
// part of the capsule path both at planning time and during server movement.
bool UTinyClimb::PrepareLine(bool bDown,FTinyTraversal& Out) const
{
    const auto* Hero=Cast<ATinyCharacter>(GetOwner());
    if(!Hero||!Hero->CanAct()||Hero->Casualty||Hero->bIsCrouched||(Hero->Carry&&Hero->Carry->IsHeavy()))return false;
    const auto* Move=Hero->GetCharacterMovement();
    if(!Move->IsMovingOnGround())return false;
    const auto* Capsule=Hero->GetCapsuleComponent();
    const double H=Capsule->GetScaledCapsuleHalfHeight();
    const double R=Capsule->GetScaledCapsuleRadius();
    const FVector Origin=Hero->GetActorLocation();
    const FVector Up=FVector::UpVector;
    const FVector Foot=Origin-Up*H;
    const FVector Look=FRotator(0,Hero->GetBaseAimRotation().Yaw,0).Vector();
    const FVector In=bDown?-Look:Look;
    const auto Shape=FCollisionShape::MakeCapsule(R-.55,H-.55);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyLine),false,Hero);
    if(Hero->Carry)Params.AddIgnoredActor(Hero->Carry.Get());
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
    const auto Clear=[&](const FVector& A,const FVector& B)
    {
        return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Params);
    };
    // Only cast as high as the clear overhead space at the launch point.
    double Limit=3200.;
    FHitResult Roof;
    if(!bDown&&GetWorld()->SweepSingleByObjectType(Roof,Origin,Origin+Up*3300.,FQuat::Identity,Solid,Shape,Params))
        Limit=FMath::Min(Limit,double(Roof.Distance)-48.);
    if(Limit<120.)return false;
    for(double Distance:{115.,195.,285.,380.,490.,610.,735.})
    {
        if(bDown&&Distance>490.)break;
        const FVector P=Foot+Look*Distance;
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByObjectType(Floor,P+Up*(bDown?40.:Limit+2.),P-Up*(bDown?3200.:-100.),Solid,Params))continue;
        if(Floor.bStartPenetrating||!Move->IsWalkable(Floor))continue;
        const double Rise=FMath::Abs(Floor.ImpactPoint.Z-Foot.Z);
        if(Rise<220.||Rise>Limit)continue;
        const FVector High=bDown?Foot:Floor.ImpactPoint;
        const FVector Low=bDown?Floor.ImpactPoint:Foot;
        // Locate the outer edge instead of anchoring to a point far inside
        // the furniture. Normals within the bevel may be unwalkable.
        double Left=0.,Right=Distance;
        for(int I=0;I<7;++I)
        {
            const double Mid=(Left+Right)*.5;
            const FVector Probe=High-In*Mid;
            if(GetWorld()->LineTraceTestByObjectType(Probe+Up*20.,Probe-Up*36.,Solid,Params))Left=Mid;
            else Right=Mid;
        }
        const FVector Lip=High-In*Left;
        if(FVector::Dist2D(Lip,Low)<R+5.)continue;
        const FVector Stance=Lip-In*62.;
        const FVector Crest=Stance+Up*(H+35.);
        FVector Bottom=Low+Up*(H+5.);
        if(!bDown)
        {
            // Pull in to the line at floor level if the gap is clear.
            FHitResult Base;
            if(GetWorld()->LineTraceSingleByObjectType(Base,Stance+Up*(Low.Z-High.Z+32.),
                Stance+Up*(Low.Z-High.Z-32.),Solid,Params)&&Move->IsWalkable(Base))
            {
                const FVector Step=Base.ImpactPoint+Up*(H+8.);
                if(Clear(Origin,Step))Bottom=Step;
            }
        }
        const FVector Landing=High+In*FMath::Max(0.,75.-Left)+Up*(H+6.);
        Out.Origin=Origin;
        Out.Align=bDown?Crest:Bottom;
        Out.Crest=bDown?Bottom:Crest;
        Out.Exit=bDown?Low+Look*16.+Up*(H+4.):Landing;
        if(!Clear(Out.Origin,Out.Align)||!Clear(Out.Align,Out.Crest)||!Clear(Out.Crest,Out.Exit))continue;
        // The inner tine of SM_Hook ends 4.2 cm above its origin.
        Out.Anchor=Lip-In*7.-Up*4.2;
        Out.Yaw=In.Rotation().Yaw;
        Out.Mode=bDown?5:4;
        Out.Duration=float(1.25+Rise/(bDown?590.:420.));
        return true;
    }
    return false;
}

bool UTinyClimb::CanUseLine(bool bDown) const
{
    // Limit HUD sampling. TryLine always validates the current aim again.
    const int32 Index=bDown?1:0;
    const double Now=Clock();
    if(Now-CheckedAt[Index]>.15||CheckedAt[Index]>Now)
    {
        CheckedAt[Index]=Now;
        FTinyTraversal Candidate;
        bAvailable[Index]=PrepareLine(bDown,Candidate);
    }
    return !IsClimbing()&&bAvailable[Index];
}

bool UTinyClimb::TryLine(bool bDown)
{
    FTinyTraversal Next;
    return GetOwner()->HasAuthority()&&PrepareLine(bDown,Next)&&Commit(Next);
}

bool UTinyClimb::TryPull(const ATinyCharacter* Helper)
{
    const auto* Hero=Cast<ATinyCharacter>(GetOwner());
    if(!Hero||!Hero->HasAuthority()||!Hero->CanAct()||Hero->Casualty||Hero->bIsCrouched||!Helper||!Helper->CanAct())return false;
    if(Hero->Carry&&Hero->Carry->IsHeavy())return false;
    const FVector Origin=Hero->GetActorLocation();
    const FVector Aim=Helper->GetActorLocation()-Origin;
    if(Aim.Z<70.||Aim.Z>440.||Aim.Size2D()>345.)return false;
    const FVector In=Aim.GetSafeNormal2D();
    const auto* Capsule=Hero->GetCapsuleComponent();
    const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius()-.55f,Capsule->GetScaledCapsuleHalfHeight()-.55f);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyPull),false,Hero);
    if(Hero->Carry)Params.AddIgnoredActor(Hero->Carry.Get());
    auto Clear=[&](const FVector& A,const FVector& B)
    {
        return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Params);
    };
    for(double Turn:{0.,60.,-60.,90.,-90.})
    {
        const FVector P=Helper->GetActorLocation()-In.RotateAngleAxis(Turn,FVector::UpVector)*92.;
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByObjectType(Floor,P,P-FVector(0,0,137.),FCollisionObjectQueryParams(ECC_WorldStatic),Params)
            ||!Hero->GetCharacterMovement()->IsWalkable(Floor))continue;
        FTinyTraversal Next;
        Next.Origin=Origin;
        Next.Exit=Floor.ImpactPoint+FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+4.);
        Next.Crest=Next.Exit+FVector(0,0,23);
        Next.Align=FVector(Origin.X,Origin.Y,Next.Crest.Z);
        if(!Clear(Origin,Next.Align)||!Clear(Next.Align,Next.Crest)||!Clear(Next.Crest,Next.Exit))continue;
        Next.Mode=6;
        Next.Yaw=In.Rotation().Yaw;
        Next.Duration=1.1f;
        return Commit(Next);
    }
    return false;
}

FVector UTinyClimb::HookEye() const
{
    return Route.Anchor-FVector(0.,0.,22.);
}

FVector UTinyClimb::Harness() const
{
    return GetOwner()->GetActorLocation()+FRotator(0.,Route.Yaw,0.).RotateVector(FVector(30.,0.,7.));
}

void UTinyClimb::StartLine()
{
    const bool Down=Route.Mode==5;
    const FVector Bottom=Down?Route.Crest:Route.Align;
    FVector Top=Down?Route.Align:Route.Crest;
    Top.Z=FMath::Max(Bottom.Z+1.,HookEye().Z-92.);
    const FVector Pivot=HookEye()-FRotator(0.,Route.Yaw,0.).RotateVector(FVector(30.,0.,7.));
    LineBase=(Bottom-Pivot).Size();
    LineTop=(Top-Pivot).Size();
    SimAge=0.;
    LinePoint=Down?Top:Bottom;
    LineVelocity=FVector::ZeroVector;
    LineLength=Down?LineTop:LineBase;
}

// Fixed-step winch. The cable can arrest a fall but cannot push the climber
// down on rappel. Replicate the anchor, endpoints and clock once, then replay
// the constraint locally. Only server sweeps may terminate a blocked route.
FVector UTinyClimb::SolveLine(double Age)
{
    const double T=Age/Route.Duration;
    const bool Down=Route.Mode==5;
    const FVector Bottom=Down?Route.Crest:Route.Align;
    const FVector Rail=Down?Route.Align:Route.Crest;
    FVector Top=Rail;
    Top.Z=FMath::Max(Bottom.Z+1.,HookEye().Z-92.);
    if(T<.16)
    {
        if(!Down)return FMath::Lerp(Route.Origin,Bottom,FMath::SmoothStep(.085,.16,T));
        if(T<.075)return FMath::Lerp(Route.Origin,Rail,FMath::SmoothStep(0.,.075,T));
        return FMath::Lerp(Rail,Top,FMath::SmoothStep(.075,.16,T));
    }
    if(T>=.8)
    {
        if(Down)return FMath::Lerp(Bottom,Route.Exit,FMath::SmoothStep(.8,1.,T));
        if(T<.905)return FMath::Lerp(Top,Rail,FMath::SmoothStep(.8,.905,T));
        return FMath::Lerp(Rail,Route.Exit,FMath::SmoothStep(.905,1.,T));
    }
    const FRotator Heading(0.,Route.Yaw,0.);
    const FVector In=Heading.Vector();
    const FVector Side=FVector::CrossProduct(FVector::UpVector,In);
    const FVector Pivot=HookEye()-In*30.-FVector(0,0,7.);
    const double Loaded=Age-.16*Route.Duration;
    constexpr double Dt=1./120.;
    if(Loaded+Dt<SimAge)StartLine();
    while(SimAge+Dt<=Loaded)
    {
        SimAge+=Dt;
        const double P=FMath::SmoothStep(0.,.64*Route.Duration,SimAge);
        const double U=Down?1.-P:P;
        const double Beat=U*(Top.Z-Bottom.Z)*UE_DOUBLE_PI/118.;
        LineLength=FMath::Lerp(LineBase,LineTop,U);
        const FVector Guide=FMath::Lerp(Bottom,Top,U);
        const FVector Sway=Side*(4.*FMath::Sin(Beat*.5))-In*(3.*FMath::Sin(Beat));
        FVector Force=(Guide+Sway-LinePoint)*136.-LineVelocity*16.;
        Force.Z=-980.;
        LineVelocity+=Force*Dt;
        const FVector Previous=LinePoint;
        LinePoint+=LineVelocity*Dt;
        const FVector Span=LinePoint-Pivot;
        if(Span.SizeSquared()>LineLength*LineLength)
            LinePoint=Pivot+Span.GetSafeNormal()*LineLength;
        LinePoint.Z=FMath::Max(Bottom.Z,LinePoint.Z);
        LineVelocity=(LinePoint-Previous)/Dt;
    }
    const FVector Smoothed=LinePoint+LineVelocity*(Loaded-SimAge);
    return FMath::Lerp(Smoothed,Down?Bottom:Top,FMath::SmoothStep(.755,.8,T));
}

// Only the advancing hand loosens. On rappel the hand moving down first
// slides over the other grip, so the release phase has the opposite sign.
float UTinyClimb::ReleaseWeight(int32 Arm) const
{
    const float Stroke=FMath::Sin(GetPhase()*2.f*UE_PI);
    const float Advance=Stroke*(Arm?-1.f:1.f)*(Route.Mode==5?-1.f:1.f);
    return FMath::SmoothStep(.46f,1.f,Advance);
}

// Hand targets are relative to the capsule center. Sliding one hand while
// the other grips the moving cable keeps both palms on the rendered line.
FVector UTinyClimb::Handhold(int32 Arm) const
{
    const double Side=Arm?1.:-1.;
    const double Cycle=GetPhase()*2.*UE_DOUBLE_PI;
    const FVector At=GetOwner()->GetActorLocation();
    const FRotator Facing(0.,Route.Yaw,0.);
    if(IsOnLine())
    {
        const FVector Cable=Facing.UnrotateVector(HookEye()-Harness());
        const double Height=44.+Side*21.*FMath::Cos(Cycle);
        const double Swap=ReleaseWeight(Arm);
        const FVector Grip=FVector(30.,Side*(.3+7.2*Swap),7.)+Cable*FMath::Clamp(Height/FMath::Max(1.,Cable.Z),0.,.93);
        const FVector Brace(48.,Side*19.,FMath::Clamp(Cable.Z+28.,-11.,58.));
        const FVector Loaded=FMath::Lerp(Brace,Grip,FMath::SmoothStep(28.,78.,Cable.Z));
        if(Route.Mode!=4)return Loaded;
        const double T=Progress();
        if(T>.16)return Loaded;
        const FVector Release=Arm?FVector(28.,22.,81.):FVector(24.,-13.,17.);
        return FMath::Lerp(Release,Loaded,FMath::SmoothStep(.06,.16,T));
    }
    if(IsHanging())return Facing.UnrotateVector(Route.Anchor-At)+FVector(3.,Side*19.,2.);
    return FVector(54.+4.*Side*FMath::Cos(Cycle),Side*20.,52.+Side*23.*FMath::Cos(Cycle));
}

void UTinyClimb::UpdateRope(float T)
{
    auto Part=[&](const TCHAR* Name)
    {
        auto* Mesh=NewObject<UStaticMeshComponent>(GetOwner());
        Mesh->SetupAttachment(GetOwner()->GetRootComponent());
        Mesh->SetAbsolute(true,true,true);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Name));
        Mesh->RegisterComponent();
        return Mesh;
    };
    if(!Cord)Cord=Part(TEXT("/Game/Gear/SM_Line.SM_Line"));
    if(!Lead)Lead=Part(TEXT("/Game/Gear/SM_Line.SM_Line"));
    if(!Tail)Tail=Part(TEXT("/Game/Gear/SM_Line.SM_Line"));
    if(!AnchorMesh)AnchorMesh=Part(TEXT("/Game/Gear/SM_Hook.SM_Hook"));
    if(!Reel)Reel=Part(TEXT("/Game/Gear/SM_Rope.SM_Rope"));
    const FVector In=FRotator(0,Route.Yaw,0).Vector();
    const FVector Start=Harness();
    const float Travel=Route.Mode==4?FMath::SmoothStep(.035f,.125f,T):1.f;
    const FVector Launch=Start+FRotator(0,Route.Yaw,0).RotateVector(FVector(-2.,22.,78.));
    const FVector Hook=FMath::Lerp(Launch,Route.Anchor,double(Travel))+
        FVector(0,0,104.*FMath::Sin(Travel*UE_PI));
    const FRotator Angle(0,Route.Yaw,360.*Travel);
    AnchorMesh->SetWorldLocationAndRotation(Hook,Angle);
    AnchorMesh->SetVisibility(true);
    const FVector Eye=Hook+Angle.RotateVector(FVector(0,0,-22));
    const FVector Span=Eye-Start;
    const auto Spindle=FRotator(0,Route.Yaw,90).Quaternion()*FQuat(FVector::UpVector,Span.Size()/12.);
    Reel->SetWorldLocationAndRotation(Start-In*12.,Spindle);
    Reel->SetVisibility(true);
    const double Slack=FMath::Sin(double(Travel)*UE_DOUBLE_PI);
    const FVector Sag=FVector(0,0,-64.)*Slack-In*(29.*Slack);
    const FVector A=Start+Span*.28+Sag;
    const FVector B=Start+Span*.68+Sag*.85;
    auto Segment=[&](UStaticMeshComponent* Mesh,FVector From,FVector To)
    {
        const FVector D=To-From;
        const bool Draw=D.SizeSquared()>1.&&Span.Z>0.;
        Mesh->SetVisibility(Draw);
        if(!Draw)return;
        Mesh->SetWorldLocationAndRotation((From+To)*.5,FRotationMatrix::MakeFromZ(D).Rotator());
        Mesh->SetWorldScale3D(FVector(1.25,1.25,(D.Size()+.25)*.01));
    };
    Segment(Lead,Start,A);
    Segment(Cord,A,B);
    Segment(Tail,B,Eye);
}
