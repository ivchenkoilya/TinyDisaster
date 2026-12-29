#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "FieldPack.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

bool ATinyCharacter::CanAct() const
{
    return !IsDown()&&!IsStunned()&&!Carrier&&Climb&&!Climb->IsClimbing()&&GetCharacterMovement()->MovementMode!=MOVE_None;
}

void ATinyCharacter::WindEffort(float Cost)
{
    if(!HasAuthority())return;
    Stamina=FMath::Max(0.f,Stamina-Cost);
    RegenAfter=FMath::Max(RegenAfter,GetWorld()->GetTimeSeconds()+.25);
}

void ATinyCharacter::UpdatePace()
{
    auto* Move=GetCharacterMovement();
    float Pace=bRunning&&!bExhausted?740.f:420.f;
    if(bBalancing)Pace=FMath::Min(Pace,245.f);
    if(bGliding)Pace=565.f;
    if(Casualty)Pace=225.f;
    if(Carry&&Carry->IsHeavy())Pace=FMath::Min(Pace,Carry->Assistant?330.f:Pack->HaulSpeed());
    if(IsDown()||IsStunned())Pace=0.f;
    Move->MaxWalkSpeed=Pace;
    Move->MaxWalkSpeedCrouched=FMath::Min(215.f,Pace);
}

bool ATinyCharacter::UseGear(uint8 Id)
{
    const double Now=GetWorld()->GetTimeSeconds();
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!HasAuthority()||!State||State->bLobby||State->DeliveredMask==7||Now<NextGear||
       !CanAct()||Casualty||(!Pack->Has(Id)&&!(Id==3&&bGliding)))return false;
    switch(Id)
    {
    case 1:
    case 5:
    {
        const float Cost=Id==1?24.f:12.f;
        if(Stamina<Cost||bExhausted||!Climb->TryLine(Id==5))return false;
        Pack->Wear(Id,Id==1?8-2*Pack->Rank(1):4);
        Stamina-=Cost;
        RegenAfter=Now+1.;
        break;
    }
    case 3:
        if(!CanDeployGlider())return false;
        bGliding=!bGliding;
        if(bGliding)Pack->Wear(3,6);
        CatchUntil=0.;
        break;
    case 4:
        if(Health>=100.f)return false;
        Health=FMath::Min(100.f,Health+Pack->Healing());
        break;
    default:
        return false;
    }
    NextGear=Now+.3;
    ForceNetUpdate();
    return true;
}

bool ATinyCharacter::CanDeployGlider() const
{
    if(!Pack||!CanAct()||Casualty||(Carry&&Carry->IsHeavy()))return false;
    const auto* Move=GetCharacterMovement();
    if(!Move->IsFalling())return false;
    if(bGliding)return true;
    if(!Pack->Has(3)||Move->Velocity.Z>=-45.)return false;
    // Clearance for both deployment and the full dome. A short hop, a low
    // shelf or a jump under a chair must not create a canopy through wood.
    const FVector P=GetActorLocation();
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
    if(GetWorld()->LineTraceTestByObjectType(P,P-FVector(0,0,242.),Solid))return false;
    return !GetWorld()->SweepTestByObjectType(P+FVector(0,0,210),P+FVector(0,0,276),
        FQuat::Identity,Solid,FCollisionShape::MakeBox(FVector(116+3*Pack->Rank(3),116+3*Pack->Rank(3),46)));
}

FVector ATinyCharacter::GliderHandle(int32 Arm) const
{
    // These are the two leather toggles in Art/Gear/gear.py, in cm. The
    // transform already includes deployment, air banking and suspension sway.
    if(!Canopy)return FVector(16.,Arm?44.:-44.,93.);
    return Canopy->GetRelativeTransform().TransformPosition(FVector(0.,Arm?44.:-44.,1.33));
}

void ATinyCharacter::TickGlider(float Dt)
{
    auto* Move=GetCharacterMovement();
    // Wear applies when the canopy opens. The final deployment remains
    // load-bearing until touchdown or an explicit fold, even at zero wear.
    if(HasAuthority()&&bGliding&&(!Move->IsFalling()||!CanAct()||!Pack->Cells.Contains(3)))
    {
        bGliding=false;
        ForceNetUpdate();
    }
    GliderSpread=FMath::FInterpConstantTo(GliderSpread,bGliding?1.f:0.f,Dt,bGliding?2.45f:4.8f);
    const float Open=FMath::SmoothStep(0.f,1.f,GliderSpread);
    const float Area=bGliding?Open*Open:0.f;
    Move->AirControl=FMath::Lerp(.46f,.87f+.06f*Pack->Rank(3),Area);
    if(Area>0.f&&Move->IsFalling()&&Move->Velocity.Z<0.)
    {
        // Exact drag-only integration for dv/dt = -k v². Gravity remains on
        // CharacterMovement; the opening shock depends on speed and cloth area.
        const double Rate=FMath::Abs(Move->GetGravityZ())*Area/FMath::Square(double(Pack->SinkRate()));
        Move->Velocity.Z/=1.+Rate*FMath::Abs(Move->Velocity.Z)*Dt;
    }
    if(GetNetMode()==NM_DedicatedServer||(!Canopy&&!bGliding))return;
    if(!Canopy)
    {
        Canopy=NewObject<UStaticMeshComponent>(this);
        Canopy->SetupAttachment(RootComponent);
        Canopy->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Gear/SM_Chute.SM_Chute")));
        Canopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Canopy->SetGenerateOverlapEvents(false);
        Canopy->SetCanEverAffectNavigation(false);
        Canopy->RegisterComponent();
    }
    Canopy->SetVisibility(GliderSpread>.01f);
    if(GliderSpread<.01f)return;
    const float Sway=FMath::Sin(GetWorld()->GetTimeSeconds()*2.6);
    const float Roll=FMath::Clamp(float(FVector::DotProduct(GetActorRightVector(),GetVelocity())*.018),-8.f,8.f);
    const float Stretch=FMath::SmoothStep(0.f,.62f,GliderSpread);
    const float Fill=FMath::SmoothStep(.21f,1.f,GliderSpread);
    // Pull the folded risers over the hat before they separate laterally.
    const float Lift=31.f*FMath::Sin(Stretch*UE_PI);
    Canopy->SetRelativeLocationAndRotation(FVector(-30.+47.*Stretch,0,42.+46.*Stretch+Lift),
        FRotator(2.+Sway,0,(Roll+Sway*2.)*Fill));
    const double Span=1.+.025*Pack->Rank(3);
    Canopy->SetRelativeScale3D(FVector((.10+.90*Fill)*Span,(.12+.88*Fill)*Span,.27+.73*Stretch));
}

void ATinyCharacter::TickSurvival(float Dt)
{
    auto* Move=GetCharacterMovement();
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(HasAuthority()&&Match&&Match->Round!=LastRound)
    {
        if(LastRound>0)
        {
            SetDown(true);
            Recover(true);
        }
        LastRound=Match->Round;
    }
    if(IsValid(Carrier))
    {
        // Local view and proxies use the carrier's smoothed transform.
        if(Move->MovementMode!=MOVE_None)Move->DisableMovement();
        SetActorLocationAndRotation(Carrier->GetActorLocation()+FVector(0,0,49.)+Carrier->GetActorForwardVector()*9.,
            Carrier->GetActorRotation(),false,nullptr,ETeleportType::TeleportPhysics);
    }
    TickGlider(Dt);
    UpdatePace();
    if(!HasAuthority()||!Match||Match->bLobby||Match->Round==0)return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(StunUntil>0.&&Now>=StunUntil)StunUntil=0.;
    if(GetActorLocation().Z<-240.){Recover(true);return;}
    if(IsDead())
    {
        if(Now>=RespawnAt)Recover(true);
        return;
    }
    if(IsDown())
    {
        if(Match->RescueCargo.Get()==this)return;
        if(Carrier&&ATinyState::AtBase(Carrier->GetActorLocation())&&Carrier->SetDown())
        {
            if(auto* S=GetWorld()->GetGameState<ATinyState>();S&&S->DeliveredMask!=7&&Seat<4)
                ++S->RunPlan.Rescues;
            Recover(false);
        }
        else if(Now>=WakeAt)Die();
        return;
    }
    if(Match->DeliveredMask==7)return;
    const bool Grounded=Move->IsMovingOnGround();
    if(!Grounded)bBalancing=false;
    if(Grounded&&Now>=NextBalanceCheck)
    {
        NextBalanceCheck=Now+.13;
        // Both lateral probes must miss support. A single open side is
        // a normal edge and should never take sprint control away.
        const FVector Foot=GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        const FVector Forward=GetVelocity().SizeSquared2D()>625.?GetVelocity().GetSafeNormal2D():GetActorForwardVector();
        const FVector Side=FVector::CrossProduct(FVector::UpVector,Forward)*63.;
        auto Support=[&](FVector P)
        {
            return GetWorld()->LineTraceTestByObjectType(P+FVector(0,0,17.),P-FVector(0,0,47.),FCollisionObjectQueryParams(ECC_WorldStatic));
        };
        bBalancing=Support(Foot)&&!Support(Foot+Side)&&!Support(Foot-Side);
    }
    const bool Running=bRunning&&!bExhausted&&Grounded&&GetVelocity().SizeSquared2D()>FMath::Square(435.);
    if(Running)
    {
        Stamina=FMath::Max(0.f,Stamina-12.5f*Dt);
        RegenAfter=Now+.85;
    }
    else if(Now>RegenAfter&&Grounded&&Stamina<100.f)
        Stamina=FMath::Min(100.f,Stamina+17.f*Dt);
    if(Stamina<=0.f)bExhausted=true;
    else if(Stamina>=20.f)bExhausted=false;
    if(Now-LastHurt>6.&&Health<100.f&&Grounded)
    {
        const bool Safe=ATinyState::AtBase(GetActorLocation());
        const float Limit=Safe?100.f:40.f;
        if(Health<Limit)Health=FMath::Min(Limit,Health+(Safe?15.f:2.f)*Dt);
    }
}

void ATinyCharacter::Struck(UPrimitiveComponent*,AActor*,UPrimitiveComponent* OtherBody,FVector Impulse,const FHitResult& Hit)
{
    if(!HasAuthority()||!CanAct()||!OtherBody||!OtherBody->IsSimulatingPhysics()||Hit.ImpactNormal.Z>.65)return;
    const double Mass=FMath::Clamp(double(OtherBody->GetMass()),.5,35.);
    const FVector In=OtherBody->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint);
    const double Speed=FMath::Max(FVector::DotProduct(In,Hit.ImpactNormal),Impulse.Size()/Mass);
    if(Speed<540.||GetWorld()->GetTimeSeconds()-LastHurt<.7)return;
    const float Damage=FMath::Clamp(float((Speed-420.)*FMath::Sqrt(Mass)*.014),3.f,70.f);
    Harm(Damage,Hit.ImpactNormal*FMath::Min(585.,Speed*.37)+FVector(0,0,115.));
}

void ATinyCharacter::Harm(float Damage,FVector Impact)
{
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(!HasAuthority()||!Match||Match->bLobby||Match->DeliveredMask==7||Match->Round==0||Damage<=0.f||IsDown())return;
    LastHurt=GetWorld()->GetTimeSeconds();
    Damage=Pack->Absorb(Damage)*(1.f-.09f*Pack->Rank(5));
    Health=FMath::Max(0.f,Health-Damage);
    const bool Fallen=Health<=0.f;
    if(Fallen||(!Impact.IsNearlyZero()&&(Damage>=35.f||bBalancing||Impact.Size2D()>405.)))
    {
        Knockback=Impact.GetClampedToMaxSize(550.);
        Climb->Cancel();
        StopJumping();
        bGliding=false;
        SetDown(true);
        Drop(false);
        if(Fallen){WakeAt=LastHurt+18.;StunUntil=0.;}
        else StunUntil=LastHurt+1.65;
    }
    if(Impact.Size2D()>100.&&Impact.Z>0.)
        GetCharacterMovement()->AddImpulse(Impact.GetClampedToMaxSize(550.),true);
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD harm seat=%d damage=%.1f hp=%.1f down=%d"),Seat,Damage,Health,int(IsDown()));
}

void ATinyCharacter::PlaceHero(FVector Position)
{
    auto* Move=GetCharacterMovement();
    Move->ClearAccumulatedForces();
    Move->StopMovementImmediately();
    SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
    Move->SetMovementMode(MOVE_Falling);
    if(HasAuthority()&&Controller&&!IsLocallyControlled())ClientReseat(Position);
    ForceNetUpdate();
}

void ATinyCharacter::ClientReseat_Implementation(FVector Position)
{
    if(!HasAuthority())PlaceHero(Position);
}

void ATinyCharacter::ServerGetUp_Implementation()
{
    if(IsDown()&&!IsDead()&&!Carrier&&GetWorld()->GetTimeSeconds()>=WakeAt-15.)Die();
}

void ATinyCharacter::Die()
{
    if(!HasAuthority()||!IsDown()||IsDead())return;
    if(IsValid(Carrier)&&!Carrier->SetDown())return;
    SetDown(true);
    Drop(false);
    StopJumping();
    GetCharacterMovement()->StopMovementImmediately();
    if(auto* S=GetWorld()->GetGameState<ATinyState>();S&&S->DeliveredMask!=7&&Seat<4)
        ++S->RunPlan.Deaths;
    RespawnAt=GetWorld()->GetTimeSeconds()+3.;
    Health=Stamina=0.f;
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD death seat=%d"),Seat);
}

void ATinyCharacter::Recover(bool bRespawn)
{
    if(!HasAuthority()||(IsDead()&&!bRespawn))return;
    // Fast recovery while being carried doesn't need space for a second
    // capsule next to the carrier. Avoid recursive SetDown/Recover calls
    // when both players are in a cramped space.
    if(IsValid(Carrier))
    {
        if(!bRespawn){if(!Carrier->SetDown())return;}
        else
        {
            Carrier->Casualty=nullptr;
            Carrier->ForceNetUpdate();
            Carrier=nullptr;
            OnRep_Carrier();
        }
    }
    if(bRespawn)
    {
        SetDown(true);
        Drop(false);
        Climb->Cancel();
        UnCrouch();
        static const double Beds[]={-2980,-2740,-2500,-3189};
        FVector Destination(Beds[FMath::Min(int(Seat),3)],-5162,112);
        FRotator Facing(0,-62.,0);
        for(int I=0;I<4;++I)
        {
            FVector Candidate(Beds[(Seat+I)%4],-5162,112);
            if(GetWorld()->FindTeleportSpot(this,Candidate,Facing)){Destination=Candidate;break;}
        }
        PlaceHero(Destination);
        if(Controller)Controller->SetControlRotation(Facing);
    }
    bGliding=false;
    bBalancing=false;
    JumpBuffer=0.f;
    StopJumping();
    WakeAt=StunUntil=RespawnAt=CatchUntil=0.;
    Health=bRespawn?100.f:45.f;
    Stamina=bRespawn?100.f:55.f;
    bExhausted=false;
    UpdatePace();
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD recovered seat=%d base=%d"),Seat,int(bRespawn));
}

ATinyCharacter* ATinyCharacter::RescueTarget() const
{
    const bool Afloat=Pack&&Pack->Afloat();
    if(!CanAct()||Carry||Casualty||(!Afloat&&!GetCharacterMovement()->IsMovingOnGround()))return nullptr;
    ATinyCharacter* Best=nullptr;
    double Score=-1.;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        ATinyCharacter* Hero=*It;
        if(Hero==this||Hero->IsDead()||Hero->Carrier||Hero->Casualty||Hero->Climb->IsClimbing())continue;
        const FVector D=Hero->GetActorLocation()-GetActorLocation();
        if(D.SizeSquared2D()>345.*345.||D.Z< -440.||D.Z>105.)continue;
        const bool Injured=Hero->IsDown()||Hero->IsStunned();
        if(Afloat&&!Injured)continue;
        if(!Injured&&(!Hero->CanAct()||D.Z> -70.||Hero->bIsCrouched||(Hero->Carry&&Hero->Carry->IsHeavy())))continue;
        const double Aim=FVector::DotProduct(GetBaseAimRotation().Vector().GetSafeNormal2D(),D.GetSafeNormal2D());
        if(Aim<.30)continue;
        const FVector From=GetPawnViewLocation();
        const FVector To=Hero->GetActorLocation()+FVector(0,0,68.);
        const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
        if(Injured&&(D.Size()>(Afloat?340.:285.)||GetWorld()->LineTraceTestByObjectType(From,To,Solid)))continue;
        const double Rank=Aim-.001*D.Size()+(Injured?2.:0.);
        if(Rank>Score){Score=Rank;Best=Hero;}
    }
    return Best;
}

bool ATinyCharacter::HelpTeammate()
{
    ATinyCharacter* TargetHero=RescueTarget();
    if(!TargetHero||!HasAuthority())return false;
    if(TargetHero->IsDown())
    {
        if(auto* S=GetWorld()->GetGameState<ATinyState>();S&&S->DeliveredMask!=7&&TargetHero->Seat<4)
            ++S->RunPlan.Rescues;
        TargetHero->Recover(false);
    }
    else if(TargetHero->IsStunned()){TargetHero->StunUntil=0.; TargetHero->ForceNetUpdate();}
    else if(!TargetHero->Climb->TryPull(this))return false;
    AssistUntil=GetWorld()->GetTimeSeconds()+1.1;
    ForceNetUpdate();
    return true;
}

void ATinyCharacter::Shoulder(){if(Playing())ServerShoulder();}
void ATinyCharacter::ServerShoulder_Implementation()
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby||State->DeliveredMask==7||!CanAct())return;
    if(Casualty){SetDown();return;}
    ATinyCharacter* Patient=RescueTarget();
    if(!Patient||!Patient->IsDown()||bIsCrouched||(!Pack->Afloat()&&!Patient->GetCharacterMovement()->IsMovingOnGround()))return;
    Casualty=Patient;
    Patient->Carrier=this;
    Patient->OnRep_Carrier();
    Patient->ForceNetUpdate();
    ForceNetUpdate();
}

void ATinyCharacter::OnRep_Carrier()
{
    GetCapsuleComponent()->SetCollisionEnabled(Carrier?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
    auto* Move=GetCharacterMovement();
    Move->StopMovementImmediately();
    if(Carrier)Move->DisableMovement();
    else Move->SetMovementMode(MOVE_Falling);
}

bool ATinyCharacter::SetDown(bool bForce)
{
    if(!HasAuthority())return false;
    auto* Patient=Casualty.Get();
    if(!IsValid(Patient)||Patient->Carrier!=this){Casualty=nullptr;return false;}
    const FVector Origin=GetActorLocation();
    const auto* Capsule=Patient->GetCapsuleComponent();
    const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SetDown),false,this);
    Params.AddIgnoredActor(Patient);
    for(double Angle:{0.,65.,-65.,125.,-125.,180.})
    {
        const FVector Edge=Origin+FRotator(0,GetActorRotation().Yaw+Angle,0).Vector()*107.;
        FHitResult Ground;
        if(!GetWorld()->LineTraceSingleByObjectType(Ground,Edge+FVector(0,0,26.),Edge-FVector(0,0,134.),
            FCollisionObjectQueryParams(ECC_WorldStatic),Params)||!GetCharacterMovement()->IsWalkable(Ground))continue;
        const FVector At=Ground.ImpactPoint+FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+4.);
        if(GetWorld()->SweepTestByChannel(Origin,At,FQuat::Identity,ECC_Pawn,Shape,Params))continue;
        Casualty=nullptr;
        Patient->Carrier=nullptr;
        Patient->OnRep_Carrier();
        Patient->PlaceHero(At);
        ForceNetUpdate();
        return true;
    }
    if(!bForce)return false;
    Casualty=nullptr;
    Patient->Carrier=nullptr;
    Patient->OnRep_Carrier();
    if(Patient->Seat!=253)Patient->Recover(true);
    ForceNetUpdate();
    return true;
}
