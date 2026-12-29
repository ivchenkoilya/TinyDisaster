#include "TinyClimb.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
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
        FVector RailTop;
        int32 Count;
        double Phase;
        double Offset;
    };
    // Endpoints are measured from the exported climbing props in metres.
    static FVector Room(double X,double Y,double Z) { return FVector(Y,X,Z)*3600.; }
    static const FLadder Ladders[]={
        // Rail end, lashing count and offset from Art/Kit/kit.py and
        // Art/Wide/room.py. The visible ends differ from the landing pads.
        {Room(-.475,-.267,.009),Room(-.475,-.2011,.375),Room(-.475,-.156,.375),Room(-.475,-.2041,.375),22,.62,14.22},
        {Room(1.765,-.307,0),Room(1.850,-.307,.549),Room(1.898,-.307,.549),Room(1.847,-.307,.549),33,.62,14.22},
        {Room(1.05,-4.39,0),Room(1.34,-4.39,.7875),Room(1.39,-4.39,.7875),Room(1.34,-4.39,.7875),24,.60,17.28},
        // Cloth folds, authored in Art/Kitchen/kitchen.py. The endpoints stop beyond the hem.
        {{-37800,-9650,0},{-37800,-9870,3240},{-37800,-10115,3240},{-37800,-9870,3240},46,.6,4.},
        {{-40960,-3100,0},{-41140,-3100,2700},{-41380,-3100,2700},{-41140,-3100,2700},39,.6,4.}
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
    DOREPLIFETIME(UTinyClimb,Drive);
}

double UTinyClimb::Clock() const
{
    const auto* State=GetWorld()->GetGameState();
    return State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}

float UTinyClimb::GetPhase() const
{
    if(!IsClimbing())return 0.f;
    const float A=Progress();
    if(IsHanging())return 0.f;
    if(IsOnLine())
    {
        return (Route.Mode==5?1.f-A:A)*float((Route.Crest-Route.Align).Size()/207.);
    }
    if(IsMantling())return A;
    const auto& L=TinyTraversal::Ladders[Route.Ladder];
    const double Height=(L.RailTop.Z-L.Base.Z)/L.Count;
    return float((GetOwner()->GetActorLocation().Z-L.Base.Z)/(Height*2.));
}

// Rung centres are fixed in world space. On each transfer the trailing
// hand stays planted while the leading hand peels away and locks higher.
// Deriving this from position also plays the same motion backwards on S.
FVector UTinyClimb::LadderContact(int32 Arm,float& Open) const
{
    const auto& L=TinyTraversal::Ladders[Route.Ladder];
    const FVector At=GetOwner()->GetActorLocation();
    const FVector Rail=L.RailTop-L.Base;
    const FVector Along=Rail.GetSafeNormal2D();
    const bool Desk=Route.Ladder>=2;
    const FVector Offset=Desk?-Along*L.Offset:
        FVector::CrossProduct(Rail,FVector::CrossProduct(FVector::UpVector,Along)).GetSafeNormal()*L.Offset;
    const double Pitch=Rail.Z/L.Count;
    const double Level=FMath::Clamp((At.Z+(Desk?37.:47.)-L.Base.Z-Offset.Z)/Pitch-L.Phase,0.,double(L.Count-1));
    const int32 Low=FMath::FloorToInt(Level);
    const bool Leading=Arm==(Low&1);
    const double Start=Leading?.06:(Desk?.44:.50);
    const double End=Leading?(Desk?.56:.50):.94;
    const double Step=FMath::SmoothStep(Start,End,Level-Low);
    const double Swing=FMath::Sin(UE_DOUBLE_PI*Step);
    Open=float(Swing);
    const FVector Target=L.Base+Offset+Rail*((Low+Step+L.Phase)/L.Count);
    FVector Local=FRotator(0.,Route.Yaw,0.).UnrotateVector(Target-At);
    // The rungs are 12–16 cm thick at avatar scale. Only the bent
    // fingers wrap over them, so the palm rests above the near quadrant.
    Local.X-=3.7+13.*Swing;
    Local.Z+=3.8+5.*Swing;
    Local.Y+=(Arm?1.:-1.)*(23.+5.*Swing);
    return Local;
}

float UTinyClimb::GripStrength() const
{
    if(IsOnLadder())
    {
        const auto& L=TinyTraversal::Ladders[Route.Ladder];
        const float Above=float(GetOwner()->GetActorLocation().Z-L.RailTop.Z);
        const float U=Route.Mode==1?Progress():1.f-Progress();
        return FMath::SmoothStep(.02f,.12f,U)*(1.f-FMath::SmoothStep(-16.f,45.f,Above));
    }
    if(AtLip()&&IsMantling())return 1.f-FMath::SmoothStep(.18f,.32f,Progress());
    return 1.f;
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
            Out.Ladder=uint8(&L-TinyTraversal::Ladders);
            Out.Yaw=Aim.Rotation().Yaw;
            if(!Clear(Start,Out.Align))continue;
            if(!Clear(Out.Align,Out.Crest)||!Clear(Out.Crest,Out.Exit))continue;
            // Follow the incline inside the broad unoccupied path unless
            // the inset would catch a shelf or the back of a rung.
            const FVector A=Out.Align+Aim*31.;
            const FVector B=Out.Crest+Aim*31.;
            if(Clear(Start,A)&&Clear(A,B)&&Clear(B,Out.Exit)){Out.Align=A;Out.Crest=B;}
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
        Out.Anchor=Hit.ImpactPoint;
        Out.Mode=3;
        Out.Duration=.36f+float(Rise)/850.f;
        Out.Yaw=Aim.Rotation().Yaw;
        return true;
    }
    return false;
}

bool UTinyClimb::CanClimb() const { FTinyTraversal Next; return Prepare(false,Next); }
bool UTinyClimb::CanMantle() const { FTinyTraversal Next; return Prepare(true,Next); }
bool UTinyClimb::CanMount(int32 Axis) const
{
    FTinyTraversal Next;
    return Prepare(false,Next)&&(Next.Mode==1?Axis>0:Axis<0);
}

void UTinyClimb::ServerDrive_Implementation(int32 Axis)
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby||State->DeliveredMask==7||Axis< -1||Axis>1)return;
    if(!IsClimbing())
    {
        if(!Axis||Clock()<NextCatchTime)return;
        FTinyTraversal Next;
        if(!Prepare(false,Next)||(Next.Mode==1?Axis<0:Axis>0))return;
        Commit(Next);
    }
    if(!IsManual()||Axis==Drive.Axis)return;
    Drive.Position=Progress();
    Drive.ChangedAt=Clock();
    Drive.Axis=Axis;
    GetOwner()->ForceNetUpdate();
}

bool UTinyClimb::TryMantle()
{
    FTinyTraversal Next;
    return GetOwner()->HasAuthority()&&Prepare(true,Next)&&Commit(Next);
}

bool UTinyClimb::Commit(FTinyTraversal& Next)
{
    Next.Start=Clock();
    Route=Next;
    NextSightCheck=Next.Start+ThrowTime;
    Drive.Position=Route.Initial;
    Drive.ChangedAt=Next.Start;
    Drive.Axis=0;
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
        if(Lead)Lead->SetVisibility(false);
        if(Tail)Tail->SetVisibility(false);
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
    const float T=Progress();
    AActor* Hero=GetOwner();
    const bool Authority=Hero->HasAuthority();
    FHitResult Hit;
    // Sweep even on a predicting client. Otherwise a late server stop lets
    // the local camera pass through a wall at high reel speed.
    Hero->SetActorLocationAndRotation(PathTarget(T),FRotator(0,Route.Yaw,0),Authority||IsOnLine(),&Hit,ETeleportType::TeleportPhysics);
    if(Authority&&Route.Mode==4&&Clock()>=NextSightCheck)
    {
        // A book may move, or a door may cross a taut line mid-pull.
        // Recheck the actual anchor, without sampling every render frame.
        NextSightCheck=Clock()+.08;
        const FVector N=Route.SurfaceNormal;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(LiveHook),true,Hero);
        if(auto* Held=CastChecked<ATinyCharacter>(Hero)->Carry.Get())Q.AddIgnoredActor(Held);
        const FVector Near=Route.Anchor+N*6.,Beyond=Route.Anchor-N*8.;
        const FVector Eye=CastChecked<ATinyCharacter>(Hero)->GetPawnViewLocation();
        const bool Blocked=FVector::DistSquared(Eye,Route.Anchor)>FMath::Square(295.)&&
            GetWorld()->LineTraceTestByChannel(Eye,Near,ECC_Visibility,Q);
        if(Blocked||(!GetWorld()->LineTraceTestByChannel(Near,Beyond,ECC_Visibility,Q)&&
            !GetWorld()->LineTraceTestByChannel(Near,Beyond,ECC_Pawn,Q)))
        {
            Cancel();return;
        }
    }
    if(IsOnLine()&&Hero->GetNetMode()!=NM_DedicatedServer)UpdateRope(T);
    if(!Authority)return;
    const int32 Beat=(IsHanging()||IsMantling())?0:FMath::FloorToInt(GetPhase());
    if(Beat!=LastBeat){LastBeat=Beat;RungSound();}
    if(IsHanging())
    {
        auto* H=CastChecked<ATinyCharacter>(Hero);
        H->WindEffort(DeltaTime*6.f);
        if(H->Stamina<=0.f){Dismount();return;}
    }
    if(IsManual())
    {
        // Air catches and fresh hooks wait for a command. Reversing from
        // anywhere on the line takes the same swept path back to the start.
        const int32 Step=Drive.Axis*UpSign();
        if(Hit.bBlockingHit||(T<=0.f&&Step<0)||(T>=1.f&&Step>0&&!Route.bHoldEnd))
        {
            NextCatchTime=float(Clock()+.28);
            Cancel();
        }
        return;
    }
    if(T>=1.f||Hit.bBlockingHit)Cancel();
}

void UTinyClimb::RungSound_Implementation()
{
    TinyAudio::At(GetOwner(),TEXT("Climb"),IsOnLine()?.16f:.26f);
    if(IsOnLine()&&FMath::FloorToInt(GetPhase())%3==0)TinyAudio::At(GetOwner(),TEXT("Tension"),.31f);
}

float UTinyClimb::Progress() const
{
    if(IsManual())
    {
        const double Start=FMath::Max(Drive.ChangedAt,Route.Start+(Route.Mode==4?double(ThrowTime):0.));
        const double Elapsed=FMath::Max(0.,Clock()-Start);
        const float Speed=float(Drive.Axis*UpSign())/FMath::Max(.01f,Route.Duration);
        return FMath::Clamp(Drive.Position+float(Elapsed)*Speed,0.f,1.f);
    }
    return IsClimbing()?FMath::Clamp(float((Clock()-Route.Start)/FMath::Max(.01f,Route.Duration)),0.f,1.f):0.f;
}

FVector UTinyClimb::PathTarget(float T)
{
    if(IsOnLine())return SolveLine(T);
    if(IsHanging())return FMath::Lerp(Route.Origin,Route.Align,FMath::SmoothStep(0.f,.14f,T*Route.Duration));
    return TinyTraversal::Position(Route,T);
}

bool UTinyClimb::Dismount()
{
    auto* Hero=CastChecked<ATinyCharacter>(GetOwner());
    if(!Hero->HasAuthority()||(!IsOnLadder()&&!IsOnLine()&&!IsHanging()))return false;
    const FVector Normal=-FRotator(0,Route.Yaw,0).Vector();
    const FVector Kick=IsHanging()?Normal*75.:Normal*295.+FVector(0,0,328.);
    NextCatchTime=float(Clock()+.55);
    Cancel();
    Hero->LaunchCharacter(Kick,true,true);
    return true;
}

bool UTinyClimb::TryCatch()
{
    auto* H=CastChecked<ATinyCharacter>(GetOwner());
    if(!H->HasAuthority()||!H->CanAct()||H->Casualty||H->bIsCrouched||H->Stamina<3.f||
       H->bGliding||H->Carry||!H->GetCharacterMovement()->IsFalling()||Clock()<NextCatchTime)return false;
    return TryAirLadder()||TryEdge();
}

bool UTinyClimb::TryAirLadder()
{
    auto* H=CastChecked<ATinyCharacter>(GetOwner());
    const FVector Start=H->GetActorLocation();
    const auto* Capsule=H->GetCapsuleComponent();
    const double Height=Capsule->GetScaledCapsuleHalfHeight();
    const double R=Capsule->GetScaledCapsuleRadius();
    const auto Shape=FCollisionShape::MakeCapsule(R-.8,Height-1.);
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(JumpToRung),false,H);
    for(const auto& L:TinyTraversal::Ladders)
    {
        const FVector In=(L.Edge-L.Base).GetSafeNormal2D();
        const double Z=Start.Z-Height;
        if(Z<L.Base.Z+8.||Z>L.Edge.Z-102.)continue;
        const FVector Side=FVector::CrossProduct(FVector::UpVector,In);
        const FVector Delta=Start-FMath::Lerp(L.Base,L.Edge,(Z-L.Base.Z)/(L.Edge.Z-L.Base.Z));
        const double Front=-FVector::DotProduct(Delta,In);
        if(Front<0.||Front>131.||FMath::Abs(FVector::DotProduct(Delta,Side))>88.)continue;
        if(FVector::DotProduct(H->GetBaseAimRotation().Vector(),In)<.15&&FVector::DotProduct(H->GetVelocity(),In)<100.)continue;
        auto Clear=[&](FVector A,FVector B){return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Q);};
        for(double Offset:{55.,86.})
        {
            FTinyTraversal Next;
            Next.Mode=1;
            Next.Ladder=uint8(&L-TinyTraversal::Ladders);
            Next.Yaw=In.Rotation().Yaw;
            Next.Align=L.Base-In*Offset+FVector(0,0,Height+12.);
            Next.Origin=Next.Align;
            // Catch the rung at the current height, leaving the full
            // ladder below the player available to S.
            Next.Initial=.12f+.76f*float(FMath::Clamp((Z-L.Base.Z-12.)/(L.Edge.Z-L.Base.Z+40.),0.,1.));
            Next.Crest=L.Edge-In*Offset+FVector(0,0,Height+52.);
            Next.Exit=L.Landing+FVector(0,0,Height+5.);
            Next.Duration=.65f+float(Next.Crest.Z-Next.Align.Z)/410.f;
            if(Clear(Start,TinyTraversal::Position(Next,Next.Initial))&&Clear(Next.Align,Next.Crest)&&Clear(Next.Crest,Next.Exit))
                return Commit(Next);
        }
    }
    return false;
}

bool UTinyClimb::ClearLedge(const FTinyTraversal& Next) const
{
    const auto* H=CastChecked<ATinyCharacter>(GetOwner());
    const auto* Capsule=H->GetCapsuleComponent();
    const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius()-.8,Capsule->GetScaledCapsuleHalfHeight()-1.);
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(LedgeClear),false,H);
    auto Clear=[&](FVector A,FVector B){return !GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,Shape,Q);};
    return Clear(Next.Origin,Next.Align)&&Clear(Next.Align,Next.Crest)&&Clear(Next.Crest,Next.Exit);
}

bool UTinyClimb::TryEdge()
{
    auto* H=CastChecked<ATinyCharacter>(GetOwner());
    if(H->GetVelocity().Z< -760.)return false;
    const FVector Start=H->GetActorLocation();
    const FVector Forward=FRotator(0,H->GetBaseAimRotation().Yaw,0).Vector();
    const FVector Up=FVector::UpVector;
    const FCollisionObjectQueryParams Fixed(ECC_WorldStatic);
    const FCollisionQueryParams Q(SCENE_QUERY_STAT(LeapCatch),false,H);
    const FVector Probe=Start+Up*29.;
    FHitResult Wall,Top;
    if(!GetWorld()->LineTraceSingleByObjectType(Wall,Probe,Probe+Forward*90.,Fixed,Q)||
        FMath::Abs(Wall.ImpactNormal.Z)>.3)return false;
    const FVector In=-Wall.ImpactNormal.GetSafeNormal2D();
    const FVector P=Wall.ImpactPoint+In*44.;
    if(!GetWorld()->LineTraceSingleByObjectType(Top,P+Up*77.,P,Fixed,Q)||
        Top.bStartPenetrating||!H->GetCharacterMovement()->IsWalkable(Top))return false;
    const FVector Lip=Top.ImpactPoint-In*44.;
    const double Height=H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FTinyTraversal Next;
    Next.Mode=7;
    Next.bLip=true;
    Next.Origin=Start;
    Next.Align=Lip-In*43.-Up*73.;
    Next.Crest=Lip-In*43.+Up*(Height+23.);
    Next.Exit=Top.ImpactPoint+Up*(Height+5.);
    Next.Anchor=Lip;
    Next.Yaw=In.Rotation().Yaw;
    Next.Duration=8.f;
    return ClearLedge(Next)&&Commit(Next);
}

bool UTinyClimb::PullUp()
{
    if(!GetOwner()->HasAuthority()||!IsHanging())return false;
    FTinyTraversal Next=Route;
    Next.Mode=3;
    Next.Origin=GetOwner()->GetActorLocation();
    Next.Align=Route.Crest;
    Next.Crest=Route.Exit+FVector(0,0,18.);
    Next.Duration=.86f;
    return ClearLedge(Next)&&Commit(Next);
}
