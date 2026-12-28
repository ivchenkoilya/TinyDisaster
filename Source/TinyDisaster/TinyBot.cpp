#include "TinyBot.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "TinyClimb.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"

ATinyBot::ATinyBot()
{
    bWantsPlayerState=true;
    bSetControlRotationFromPawnOrientation=false;
    PrimaryActorTick.bCanEverTick=true;
}

void ATinyBot::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if(auto* Identity=GetPlayerState<APlayerState>())Identity->SetIsABot(true);
}

void ATinyBot::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(!HasAuthority()||!H)return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now>=ThinkAt)
    {
        ThinkAt=Now+.10;
        Direction=FVector::ZeroVector;
        Think(H,Now);
    }
    if(H->CanAct()&&!Direction.IsNearlyZero())H->AddMovementInput(Direction);
}

// The level has no baked navigation mesh. Follow recent footsteps and test
// the actual blocking geometry for turns, small obstacles and drop-offs.
void ATinyBot::Approach(ATinyCharacter* H,FVector Goal,double Radius,bool Urgent)
{
    const FVector Start=H->GetActorLocation();
    const FVector Offset=Goal-Start;
    const double Gap=Offset.Size2D();
    SetControlRotation(Offset.Rotation());
    H->Sprint(!H->Carry&&H->Stamina>18.f&&(Gap>910.||Urgent));
    if(Gap<=Radius)return;
    const FVector Ahead=Offset.GetSafeNormal2D();
    const double Now=GetWorld()->GetTimeSeconds();
    FCollisionQueryParams Q(SCENE_QUERY_STAT(BotPath),false,H);
    const auto Body=FCollisionShape::MakeCapsule(35.f,64.f);
    const FVector At=Start+FVector(0,0,19.);
    const double Look=FMath::Clamp(Gap-Radius,60.,216.);
    if(Now>DetourUntil)TurnSign=H->Seat%2?1.f:-1.f;
    for(double Angle:{0.,42.,-42.,86.,-86.,135.,-135.})
    {
        const FVector Way=Ahead.RotateAngleAxis(Angle*TurnSign,FVector::UpVector);
        const FVector End=At+Way*Look;
        if(GetWorld()->SweepTestByChannel(At,End,FQuat::Identity,ECC_Pawn,Body,Q))continue;
        if(!GetWorld()->LineTraceTestByChannel(End,End-FVector(0,0,310.),ECC_Pawn,Q))continue;
        if(Angle!=0.)
        {
            if(Angle<0.)TurnSign=-TurnSign;
            DetourUntil=Now+.68;
        }
        Direction=Way;
        return;
    }
    if(Now>=NextEffort&&!H->Carry)
    {
        NextEffort=Now+1.;
        H->Climb->TryMantle();
    }
}

void ATinyBot::Think(ATinyCharacter* H,double Now)
{
    auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(!Match||Match->bLobby||Match->DeliveredMask==7||H->IsDown()||H->IsStunned())return;
    auto* Robot=ADisasterManager::Find(GetWorld());
    auto* Life=Robot?Robot->Life.Get():nullptr;
    if(Life&&Life->Pinned==H)
    {
        if(Now>=NextEffort){NextEffort=Now+.72;Life->BreakHold(H,Life->NextGrip());}
        return;
    }
    if(!H->CanAct())return;
    const FVector P=H->GetActorLocation();
    if(Robot&&Robot->IsTrapped(H))
    {
        H->Sprint(false);
        Direction=Robot->ChamberDirection(H);
        if(!Direction.IsNearlyZero())SetControlRotation(Direction.Rotation());
        return;
    }
    if(H->Carry&&IsValid(H->Carry->Holder)&&H->Carry->Assistant==H)
    {
        auto* Bearer=H->Carry->Holder.Get();
        const FVector Side=Bearer->GetActorRightVector()*(H->Seat%2?152.:-152.);
        Approach(H,Bearer->GetActorLocation()+Side+Bearer->GetVelocity()*.23,32.,false);
        SetControlRotation(Bearer->GetControlRotation());
        return;
    }
    if(Robot&&Robot->Intervene(H))return;
    ATinyCharacter* Leader=nullptr;
    ATinyCharacter* Patient=nullptr;
    ATinyCharacter* Freight=nullptr;
    bool Trapped=false,HumanReady=false;
    double Nearest=UE_BIG_NUMBER;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        auto* Mate=*It;
        if(Mate==H||!Mate->GetController()||Mate->IsDead()||Mate->Carrier)continue;
        if(Robot&&Robot->IsTrapped(Mate)){Trapped=true;continue;}
        const double D=FVector::DistSquared(P,Mate->GetActorLocation());
        if((Mate->IsDown()||Mate->IsStunned())&&D<FMath::Square(5300.))
        {
            if(!Patient||Mate->IsPlayerControlled())Patient=Mate;
            continue;
        }
        if(!Mate->IsPlayerControlled())continue;
        if(D<Nearest){Leader=Mate;Nearest=D;}
        if(Match->Armed()&&(Match->ReadyBits&(1<<Mate->Seat))&&Match->AtCrate(Mate->GetActorLocation())&&Mate->CanAct())
            HumanReady=true;
        if(Mate->Carry&&Mate->Carry->IsHeavy()&&!Mate->Carry->Assistant&&D<FMath::Square(2100.))Freight=Mate;
    }
    if(Life&&IsValid(Life->Pinned)){Approach(H,Life->Pinned->GetActorLocation(),140.,true);return;}
    if(Patient)
    {
        Approach(H,Patient->GetActorLocation(),132.,true);
        if(H->RescueTarget()==Patient)H->HelpTeammate();
        return;
    }
    if(Trapped&&Robot){Approach(H,Robot->PassengerPosition(H->Seat),130.,true);return;}
    if(Match->Calibrating())
    {
        auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
        if(Match->AtCrate(P))
        {
            if(Mode&&HumanReady&&Now<=Mode->WaitUntil&&!(Match->ReadyBits&(1<<H->Seat)))Mode->Deposit(H);
            return;
        }
        Approach(H,Match->Crate()+FVector(-83.*H->Seat,193.,-90.),75.,false);
        return;
    }
    if(Freight)
    {
        if(!Freight->Carry->Pair(H))Approach(H,Freight->GetActorLocation(),145.,true);
        return;
    }
    if(!Leader)return;
    if(Guide.Get()!=Leader){Guide=Leader;Breadcrumbs.Reset();}
    const FVector Goal=Leader->GetActorLocation();
    // Returning from a rescue or changing floors invalidates the old
    // footsteps. Never route back via a distant pre-respawn location.
    if(!Breadcrumbs.IsEmpty()&&FVector::Dist(Breadcrumbs.Last(),Goal)>1350.)Breadcrumbs.Reset();
    if(Breadcrumbs.IsEmpty()||FVector::Dist2D(Breadcrumbs.Last(),Goal)>180.)
    {
        Breadcrumbs.Add(Goal);
        if(Breadcrumbs.Num()>55)Breadcrumbs.RemoveAt(0);
    }
    while(Breadcrumbs.Num()&&FVector::Dist2D(P,Breadcrumbs[0])<235.)Breadcrumbs.RemoveAt(0);
    if(!Match->AtBase(P))
    {
        auto Dodge=[&](FVector Obstacle,double Margin)
        {
            if(FVector::Dist2D(P,Obstacle)>=Margin)return false;
            Approach(H,P+(P-Obstacle).GetSafeNormal2D()*1100.,80.,true);
            return true;
        };
        if(Robot&&Robot->Phase==EDisasterPhase::Cleaning&&Dodge(Robot->GetActorLocation(),1430.))return;
        if(Life&&Life->Present()&&Dodge(Life->OwnerTrip.Point(Now),730.))return;
        if(Life&&Life->Cat.Pose!=255&&Life->Awareness(H,true)>.35f&&Dodge(Life->Cat.Point(Now),1160.))return;
    }
    if(FMath::Abs(Goal.Z-P.Z)>520.)
    {
        const int32 Axis=Goal.Z>P.Z?1:-1;
        if(H->Climb->CanMount(Axis)){H->Climb->ServerDrive(Axis);return;}
    }
    if(Breadcrumbs.Num()>1&&Nearest>FMath::Square(565.))
    {
        Approach(H,Breadcrumbs[0],122.,false);
        return;
    }
    const FVector Side=Leader->GetActorRightVector()*(int(H->Seat)-2)*183.;
    const FVector Back=Leader->GetActorForwardVector()*(H->Seat==2?385.:246.);
    Approach(H,Goal-Back+Side,114.,false);
}
