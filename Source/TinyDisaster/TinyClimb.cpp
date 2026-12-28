#include "TinyClimb.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

namespace TinyTraversal
{
    struct FLadder
    {
        FVector Base;
        FVector Edge;
        FVector Landing;
    };
    // Endpoints are measured from the exported climbing props in metres.
    static FVector Room(double X,double Y,double Z) { return FVector(Y,X,Z)*3600.; }
    static const FLadder Ladders[]={
        {Room(-.475,-.267,.009),Room(-.475,-.2011,.375),Room(-.475,-.156,.375)},
        {Room(1.765,-.307,0),Room(1.850,-.307,.549),Room(1.898,-.307,.549)},
        {Room(1.05,-4.39,0),Room(1.34,-4.39,.7875),Room(1.39,-4.39,.7875)}
    };
    static FVector Position(const FTinyTraversal& Path,float T)
    {
        const bool Mantle=Path.Mode==3||Path.Mode==6;
        const float In=Mantle?.42f:.12f;
        const float Out=Mantle?.81f:.88f;
        if(T<In)return FMath::Lerp(Path.Origin,Path.Align,FMath::SmoothStep(0.f,In,T));
        if(T>Out)return FMath::Lerp(Path.Crest,Path.Exit,FMath::SmoothStep(Out,1.f,T));
        const float A=(T-In)/(Out-In);
        return FMath::Lerp(Path.Align,Path.Crest,Mantle?FMath::SmoothStep(0.f,1.f,A):A);
    }
}

UTinyClimb::UTinyClimb()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}

void UTinyClimb::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UTinyClimb,Route);
}

double UTinyClimb::Clock() const
{
    const auto* State=GetWorld()->GetGameState();
    return State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}

float UTinyClimb::GetPhase() const
{
    if(!IsClimbing())return 0.f;
    const float A=FMath::Clamp(float((Clock()-Route.Start)/FMath::Max(.01f,Route.Duration)),0.f,1.f);
    if(IsMantling())return A;
    const float Rungs=float(FMath::Abs(Route.Align.Z-Route.Crest.Z)/122.);
    const float T=FMath::Clamp((A-.12f)/.76f,0.f,1.f);
    return (Route.Mode==2||Route.Mode==5?1.f-T:T)*Rungs;
}

bool UTinyClimb::Prepare(bool bMantle,FTinyTraversal& Out) const
{
    const auto* Hero=Cast<ATinyCharacter>(GetOwner());
    if(!Hero||!Hero->CanAct()||Hero->Casualty||Hero->bIsCrouched||(Hero->Carry&&Hero->Carry->IsHeavy()))return false;
    const auto* Move=Hero->GetCharacterMovement();
    if(!Move->IsMovingOnGround())return false;
    const auto* Capsule=Hero->GetCapsuleComponent();
    const double H=Capsule->GetScaledCapsuleHalfHeight();
    const double R=Capsule->GetScaledCapsuleRadius();
    const FVector Start=Hero->GetActorLocation();
    const FVector Foot=Start-FVector(0,0,H);
    const auto Shape=FCollisionShape::MakeCapsule(R-.8,H-1.);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyClimb),false,Hero);
    if(Hero->Carry)Params.AddIgnoredActor(Hero->Carry.Get());
    const auto Clear=[&](const FVector& A,const FVector& B){
        return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Params);
    };
    Out.Origin=Start;
    if(!bMantle)
    {
        for(const auto& L:TinyTraversal::Ladders)
        {
            const FVector Aim=(L.Edge-L.Base).GetSafeNormal2D();
            const FVector Lower=L.Base-Aim*86.;
            const bool Down=FVector::DistSquared2D(Foot,L.Landing)<FMath::Square(239.)
                && FMath::Abs(Foot.Z-L.Landing.Z)<49.;
            if(!Down && (FVector::DistSquared2D(Foot,Lower)>FMath::Square(195.)
                ||FMath::Abs(Foot.Z-L.Base.Z)>55.))continue;
            const FVector Bottom=Lower+FVector(0,0,H+12.);
            const FVector High=L.Edge-Aim*84.+FVector(0,0,H+52.);
            Out.Align=Down?High:Bottom;
            Out.Crest=Down?Bottom:High;
            Out.Exit=(Down?Lower:L.Landing)+FVector(0,0,H+5.);
            Out.Duration=.86f+float(L.Edge.Z-L.Base.Z)/410.f;
            Out.Mode=Down?2:1;
            Out.Yaw=Aim.Rotation().Yaw;
            if(!Clear(Start,Out.Align))continue;
            if(!Clear(Out.Align,Out.Crest)||!Clear(Out.Crest,Out.Exit))continue;
            return true;
        }
        return false;
    }

    const FVector Aim=FRotator(0.,Hero->GetBaseAimRotation().Yaw,0.).Vector();
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
    // Trace the top behind the lip. Sweep the body up and over separately so
    // a low table, shelving or an overhang cannot turn this into a teleport.
    for(double Distance:{79.,111.,145.,235.,280.,315.})
    {
        const FVector Probe=Foot+Aim*Distance;
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByObjectType(Hit,Probe+FVector(0,0,265.),Probe+FVector(0,0,39.),Solid,Params))continue;
        if(Hit.bStartPenetrating||!Move->IsWalkable(Hit))continue;
        const double Rise=Hit.ImpactPoint.Z-Foot.Z;
        if(Rise<=Move->MaxStepHeight||Rise>259.2)continue;
        Out.Align=Start+FVector(0,0,Rise+19.);
        Out.Crest=Out.Align+Aim*Distance;
        Out.Exit=Hit.ImpactPoint+FVector(0,0,H+4.);
        if(!Clear(Start,Out.Align)||!Clear(Out.Align,Out.Crest)||!Clear(Out.Crest,Out.Exit))continue;
        Out.Mode=3;
        Out.Duration=.36f+float(Rise)/850.f;
        Out.Yaw=Aim.Rotation().Yaw;
        return true;
    }
    return false;
}

bool UTinyClimb::CanClimb() const { FTinyTraversal Next; return Prepare(false,Next); }
bool UTinyClimb::CanMantle() const { FTinyTraversal Next; return Prepare(true,Next); }
bool UTinyClimb::TryClimb(){return StartRoute(false);}
bool UTinyClimb::TryMantle(){return StartRoute(true);}
bool UTinyClimb::StartRoute(bool bMantle)
{
    FTinyTraversal Next;
    if(!GetOwner()->HasAuthority()||!Prepare(bMantle,Next))return false;
    return Commit(Next);
}

bool UTinyClimb::Commit(FTinyTraversal& Next)
{
    Next.Start=Clock();
    Route=Next;
    LastBeat=-1;
    OnRep_Route();
    GetOwner()->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD traversal mode=%d start=%s exit=%s"),int32(Route.Mode),*Route.Origin.ToString(),*Route.Exit.ToString());
    return true;
}

void UTinyClimb::OnRep_Route()
{
    auto* Hero=Cast<ATinyCharacter>(GetOwner());
    if(!Hero)return;
    auto* Move=Hero->GetCharacterMovement();
    if(IsClimbing())
    {
        Hero->StopJumping();
        Move->StopMovementImmediately();
        Move->DisableMovement();
    }
    else if(bWasActive)
    {
        if(!Hero->HasAuthority())Hero->SetActorLocation(Route.Exit,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
    }
    bWasActive=IsClimbing();
    if(!IsOnLine())
    {
        if(AnchorMesh)AnchorMesh->SetVisibility(false);
        if(Reel)Reel->SetVisibility(false);
        if(Cord)Cord->SetVisibility(false);
    }
    SetComponentTickEnabled(bWasActive);
}

void UTinyClimb::Cancel()
{
    if(!GetOwner()->HasAuthority()||!IsClimbing())return;
    Route.Exit=GetOwner()->GetActorLocation();
    Route.Mode=0;
    OnRep_Route();
    GetOwner()->ForceNetUpdate();
}

void UTinyClimb::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if(!IsClimbing())return;
    const float T=FMath::Clamp(float((Clock()-Route.Start)/Route.Duration),0.f,1.f);
    AActor* Hero=GetOwner();
    const bool Authority=Hero->HasAuthority();
    FHitResult Hit;
    Hero->SetActorLocationAndRotation(TinyTraversal::Position(Route,T),FRotator(0,Route.Yaw,0),Authority,&Hit,ETeleportType::TeleportPhysics);
    if(IsOnLine()&&Hero->GetNetMode()!=NM_DedicatedServer)UpdateRope(T);
    if(!Authority)return;
    const int32 Beat=IsMantling()?0:FMath::FloorToInt(T*Route.Duration/.42f);
    if(Beat!=LastBeat){LastBeat=Beat;RungSound();}
    if(T>=1.f||Hit.bBlockingHit)Cancel();
}

void UTinyClimb::RungSound_Implementation()
{
    TinyAudio::At(GetOwner(),TEXT("Climb"),.45f);
    if(IsOnLine()&&FMath::FloorToInt(GetPhase())%3==0)TinyAudio::At(GetOwner(),TEXT("Tension"),.55f);
}
