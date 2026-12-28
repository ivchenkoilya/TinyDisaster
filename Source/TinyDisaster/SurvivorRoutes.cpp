#include "TinyClimb.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "FieldPack.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

// Only a camera ray is sent. The server resolves its first blocking hit,
// checks range from the player, then independently tests the line of sight
// from the character. A shoulder camera cannot shoot around a corner.
void UTinyClimb::FireHook(uint8 Cell)
{
    auto* Hero=CastChecked<ATinyCharacter>(GetOwner());
    if(!Hero->IsLocallyControlled()||!Hero->Camera)return;
    ServerFire(Cell,Hero->Camera->GetComponentLocation(),Hero->Camera->GetForwardVector());
}

void UTinyClimb::ServerFire_Implementation(uint8 Cell,FVector_NetQuantize Camera,FVector_NetQuantizeNormal Sight)
{
    auto* Hero=CastChecked<ATinyCharacter>(GetOwner());
    const FVector Eye=Hero->GetPawnViewLocation();
    const FVector Aim=Sight.GetSafeNormal();
    if(Camera.ContainsNaN()||Sight.ContainsNaN()||FVector::DistSquared(Eye,Camera)>FMath::Square(650.)||
       FVector::DotProduct(Aim,Hero->GetBaseAimRotation().Vector())<.8||
       FVector::VectorPlaneProject(Camera-Eye,Aim).SizeSquared()>FMath::Square(170.))return;
    ShotEye=Camera;
    ShotAim=Aim;
    TGuardValue<bool> ShotScope(bUseShot,true);
    Hero->Pack->ServerUse(Cell,1);
}

bool UTinyClimb::AimAtSurface(FTinyTraversal& Out) const
{
    const auto* Hero=CastChecked<ATinyCharacter>(GetOwner());
    const FVector Eye=Hero->GetPawnViewLocation();
    const bool Local=Hero->IsLocallyControlled()&&Hero->Camera;
    const FVector Ray=bUseShot?ShotEye:(Local?Hero->Camera->GetComponentLocation():Eye);
    const FVector Aim=bUseShot?ShotAim:(Local?Hero->Camera->GetForwardVector():Hero->GetBaseAimRotation().Vector());
    constexpr double Reach=7200.; // apartment scale 36:1, two metres
    FCollisionQueryParams Q(SCENE_QUERY_STAT(GrappleSight),false,Hero);
    if(Hero->Carry)Q.AddIgnoredActor(Hero->Carry.Get());
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,Ray,Ray+Aim*(Reach+650.),ECC_Visibility,Q)
        ||Hit.bStartPenetrating||!Hit.GetComponent()||Cast<APawn>(Hit.GetActor()))return false;
    const FVector Start=Hero->GetActorLocation();
    const FVector Anchor=Hit.ImpactPoint;
    const FVector Normal=Hit.ImpactNormal;
    const double Distance=FVector::Distance(Start,Anchor);
    if(Distance>Reach||Distance<43.||FVector::DotProduct(Anchor-Eye,Aim)<0.)return false;
    if(GetWorld()->LineTraceTestByChannel(Eye,Anchor+(Eye-Anchor).GetSafeNormal()*2.,ECC_Visibility,Q))return false;

    const auto* Capsule=Hero->GetCapsuleComponent();
    const double R=Capsule->GetScaledCapsuleRadius();
    const double H=Capsule->GetScaledCapsuleHalfHeight();
    const FVector Up=FVector::UpVector;
    const FVector In=(Anchor-Start).GetSafeNormal2D(UE_SMALL_NUMBER,Hero->GetActorForwardVector());
    Out.Origin=Out.Align=Start;
    Out.Yaw=In.Rotation().Yaw;
    Out.Mode=4;
    Out.Anchor=Anchor;
    // On a solid wall or ceiling, stop a body length short of the target.
    // Hold the last position until reverse input or an explicit detach.
    const bool Walkable=Hero->GetCharacterMovement()->IsWalkable(Hit);
    const double Clearance=R+9.+(H-R)*FMath::Abs(Normal.Z);
    Out.Crest=Out.Exit=Anchor+Normal*Clearance;
    Out.bHoldEnd=!Walkable;
    if(!Walkable)
    {
        if(Anchor.Z>Start.Z&&Normal.Z>=-.05)Out.Crest.Z=Out.Exit.Z=Anchor.Z-83.;
        else if(Normal.Z<-.05)Out.Crest.Z=Out.Exit.Z=FMath::Min(Out.Exit.Z,Anchor.Z-H-15.);
    }
    // A grippable lip close above a wall hit also permits a step onto the
    // surface. This is optional, never a requirement for planting the hook.
    if(!Walkable&&FMath::Abs(Normal.Z)<.45&&Anchor.Z>Start.Z+60.)
    {
        const FVector Probe=Anchor-Normal.GetSafeNormal2D()*86.;
        FHitResult Top;
        if(GetWorld()->LineTraceSingleByChannel(Top,Probe+Up*228.,Probe-Up*6.,ECC_Visibility,Q)
            &&!Top.bStartPenetrating&&Hero->GetCharacterMovement()->IsWalkable(Top))
        {
            const auto Body=FCollisionShape::MakeCapsule(R-.55,H-.55);
            const FVector Stand=Top.ImpactPoint+Up*(H+6.);
            FVector Edge=Anchor+Normal.GetSafeNormal2D()*76.;
            Edge.Z=Stand.Z+28.;
            if(!GetWorld()->SweepTestByChannel(Start,Edge,FQuat::Identity,ECC_Pawn,Body,Q)&&
               !GetWorld()->SweepTestByChannel(Edge,Stand,FQuat::Identity,ECC_Pawn,Body,Q))
            {
                Out.Crest=Edge;
                Out.Exit=Stand;
                Out.bHoldEnd=false;
            }
        }
    }
    Out.Duration=float(FMath::Max(.48,((Out.Crest-Start).Size()+(Out.Exit-Out.Crest).Size())/420.));
    return true;
}

bool UTinyClimb::PrepareLine(bool bDown,FTinyTraversal& Out) const
{
    const auto* Hero=Cast<ATinyCharacter>(GetOwner());
    if(!Hero||!Hero->CanAct()||Hero->Casualty||Hero->bIsCrouched||(Hero->Carry&&Hero->Carry->IsHeavy()))return false;
    const auto* Move=Hero->GetCharacterMovement();
    if(!bDown)return !Hero->bGliding&&(Move->IsMovingOnGround()||Move->IsFalling())&&AimAtSurface(Out);
    if(!Move->IsMovingOnGround())return false;
    const auto* Capsule=Hero->GetCapsuleComponent();
    const double H=Capsule->GetScaledCapsuleHalfHeight();
    const double R=Capsule->GetScaledCapsuleRadius();
    const FVector Origin=Hero->GetActorLocation();
    const FVector Up=FVector::UpVector;
    const FVector Foot=Origin-Up*H;
    const FVector Look=FRotator(0,Hero->GetBaseAimRotation().Yaw,0).Vector();
    const FVector In=-Look;
    const auto Shape=FCollisionShape::MakeCapsule(R-.55,H-.55);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyLine),false,Hero);
    if(Hero->Carry)Params.AddIgnoredActor(Hero->Carry.Get());
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
    const auto Clear=[&](const FVector& A,const FVector& B)
    {
        return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Params);
    };
    constexpr double Limit=3200.;
    for(double Distance:{115.,195.,285.,380.,490.})
    {
        const FVector P=Foot+Look*Distance;
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByObjectType(Floor,P+Up*40.,P-Up*Limit,Solid,Params))continue;
        if(Floor.bStartPenetrating||!Move->IsWalkable(Floor))continue;
        const double Rise=FMath::Abs(Floor.ImpactPoint.Z-Foot.Z);
        if(Rise<220.||Rise>Limit)continue;
        const FVector High=Foot;
        const FVector Low=Floor.ImpactPoint;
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
        Out.Origin=Origin;
        Out.Align=Crest;
        Out.Crest=Low+Up*(H+5.);
        Out.Exit=Low+Look*16.+Up*(H+4.);
        if(!Clear(Out.Origin,Out.Align)||!Clear(Out.Align,Out.Crest)||!Clear(Out.Crest,Out.Exit))continue;
        // The inner tine of SM_Hook ends 4.2 cm above its origin.
        Out.Anchor=Lip-In*7.-Up*4.2;
        Out.Yaw=In.Rotation().Yaw;
        Out.Mode=5;
        Out.Duration=float(1.25+Rise/590.);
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

// Position is a reversible function of paid-out rope. Holding either key
// changes the length, releasing both holds the pose without a timed auto-winch.
FVector UTinyClimb::SolveLine(double T) const
{
    if(Route.Mode==5)
    {
        if(T<.12)return FMath::Lerp(Route.Origin,Route.Align,FMath::SmoothStep(0.,.12,T));
        if(T>.93)return FMath::Lerp(Route.Crest,Route.Exit,FMath::SmoothStep(.93,1.,T));
        return FMath::Lerp(Route.Align,Route.Crest,(T-.12)/.81);
    }
    const double Over=(Route.Exit-Route.Crest).Size();
    const double Reach=(Route.Crest-Route.Origin).Size();
    const double Span=T*(Reach+Over);
    if(Over>.1&&Span>Reach)return FMath::Lerp(Route.Crest,Route.Exit,FMath::SmoothStep(0.,Over,Span-Reach));
    return FMath::Lerp(Route.Origin,Route.Crest,Span/FMath::Max(Reach,.01));
}

// Only the advancing hand loosens. On rappel the hand moving down first
// slides over the other grip, so the release phase has the opposite sign.
float UTinyClimb::ReleaseWeight(int32 Arm) const
{
    const float Stroke=FMath::Sin(GetPhase()*2.f*UE_PI);
    const float Advance=Stroke*(Arm?-1.f:1.f)*(Drive.Axis<0?-1.f:1.f);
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
        const double T=(Clock()-Route.Start)*.62;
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
    const float Travel=Route.Mode==4?FMath::SmoothStep(0.f,.22f,float(Clock()-Route.Start)):1.f;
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
    const double Slack=FMath::Sin(double(Travel)*UE_DOUBLE_PI)+
        (Drive.Axis?.02:.045)*FMath::Sin(double(T)*UE_DOUBLE_PI);
    const FVector Sag=FVector(0,0,-64.)*Slack-In*(29.*Slack);
    const FVector A=Start+Span*.28+Sag;
    const FVector B=Start+Span*.68+Sag*.85;
    auto Segment=[&](UStaticMeshComponent* Mesh,FVector From,FVector To)
    {
        const FVector D=To-From;
        const bool Draw=D.SizeSquared()>1.;
        Mesh->SetVisibility(Draw);
        if(!Draw)return;
        Mesh->SetWorldLocationAndRotation((From+To)*.5,FRotationMatrix::MakeFromZ(D).Rotator());
        Mesh->SetWorldScale3D(FVector(1.25,1.25,(D.Size()+.25)*.01));
    };
    Segment(Lead,Start,A);
    Segment(Cord,A,B);
    Segment(Tail,B,Eye);
}
