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
        if(Rise<120.||Rise>Limit)continue;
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
        const FVector Stance=Lip-In*78.;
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
        Out.Anchor=Lip-In*8.+Up*20.;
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
    if(!AnchorMesh)AnchorMesh=Part(TEXT("/Game/Gear/SM_Hook.SM_Hook"));
    if(!Reel)Reel=Part(TEXT("/Game/Gear/SM_Rope.SM_Rope"));
    const FVector In=FRotator(0,Route.Yaw,0).Vector();
    const FVector Harness=GetOwner()->GetActorLocation()+In*43.+FVector(0,0,16.);
    const float Travel=Route.Mode==4?FMath::SmoothStep(0.f,.11f,T):1.f;
    const FVector Hook=FMath::Lerp(Harness,Route.Anchor,double(Travel))+FVector(0,0,75.*FMath::Sin(Travel*UE_PI));
    const FRotator Angle(0,Route.Yaw,270.*(1.-Travel));
    AnchorMesh->SetWorldLocationAndRotation(Hook,Angle);
    AnchorMesh->SetVisibility(true);
    const FVector Eye=Hook+Angle.RotateVector(FVector(0,0,-23));
    const FVector Span=Eye-Harness;
    // The spindle turns with the paid-out length. Its 12-unit radius
    // keeps the string tangent to the winding at the harness.
    const auto Spindle=FRotator(0,Route.Yaw,90).Quaternion()*FQuat(FVector::UpVector,Span.Size()/12.);
    Reel->SetWorldLocationAndRotation(Harness-In*12.,Spindle);
    Reel->SetVisibility(true);
    Cord->SetWorldLocationAndRotation((Eye+Harness)*.5,FRotationMatrix::MakeFromZ(Span.GetSafeNormal()).Rotator());
    Cord->SetWorldScale3D(FVector(1.,1.,FMath::Max(.001,Span.Size()*.01)));
    Cord->SetVisibility(Span.Size()>2.);
}
