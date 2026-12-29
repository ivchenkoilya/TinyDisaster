#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "DisasterManager.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

// Both hunters commit to a point before the strike. The last visible point
// can guide a search, never a hit through a wall or after the player dodges.
bool UHouseLife::ClearReach(const FVector& From,const FVector& To,double Radius) const
{
    return ClearSight(From,To)&&!GetWorld()->SweepTestByObjectType(From,To,FQuat::Identity,
        FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeSphere(Radius));
}

bool UHouseLife::MakeStep(const FVector& Origin,const FVector& Goal,bool bCat,FVector& Result) const
{
    const FVector Delta(Goal.X-Origin.X,Goal.Y-Origin.Y,0.);
    const FVector Step=Delta.GetClampedToMaxSize(bCat?810.:1270.);
    if(Step.Size2D()<35.)return false;
    const FVector Up(0,0,2540.);
    // Both body sweeps start above the rug. Test a small fan of alternatives
    // at decision rate rather than committing to a long through-wall path.
    for(float Yaw:{0.f,32.f,-32.f,66.f,-66.f})
    {
        const FVector P=Origin+Step.RotateAngleAxis(Yaw,FVector::UpVector);
        if(bCat)
        {
            if(!CatPath(Origin,P))continue;
        }
        else
        {
            if(!KitchenVisit::OnRoute(P)&&(P.X< -31800.||P.X>4670.||FMath::Abs(P.Y)>6200.||ATinyState::AtBase(P)))continue;
            if(GetWorld()->SweepTestByObjectType(Origin+Up,P+Up,FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(480,480,2430))))continue;
            if(FurnitureInWay(Origin,P,465.))continue;
        }
        Result=P;
        return true;
    }
    return false;
}

void UHouseLife::StartHandHold(ATinyCharacter* Hero,double T)
{
    if(Pinned||!GetOwner()->HasAuthority()||!Suspect(Hero,false)||!Hero->CanAct()||
        Hero->Casualty||Hero->GetActorLocation().Z>365.)return;
    Hero->Drop(false);
    Hero->Harm(14.f);
    if(Hero->IsDown())return;
    auto* Move=Hero->GetCharacterMovement();
    Move->StopMovementImmediately();
    Move->ClearAccumulatedForces();
    Move->DisableMovement();
    Pinned=Hero;
    Escapes=0;
    PawSeed=FMath::RandHelper(2);
    LastEscape=T;
    const FVector At=Hero->GetActorLocation();
    // No lateral teleport to a fixed socket. The limb closes on the actual
    // capsule, and only the resident lifts it, vertically along a swept path.
    HandPoint=At;
    OwnerTrip.Pose=16;
    OwnerTrip.Seconds=8.f;
    OwnerTrip.Start=T;
    Cue(4,At);
    if(!Hero->IsLocallyControlled())Hero->ClientVacuumSeat(-2,At);
    MarkThreat(nullptr,false,0);
    Hero->ForceNetUpdate();
    Sync();
    UE_LOG(LogTemp,Display,TEXT("TD capture seat=%d hand=1 at=%s"),Hero->Seat,*At.ToString());
}

float UHouseLife::Lift(double T) const
{
    if(!InHand())return 0.f;
    const float Age=float(FMath::Min(T-OwnerTrip.Start,OwnerTrip.End()-T));
    return FMath::SmoothStep(.04f,1.10f,Age);
}

void UHouseLife::LowerHand(double T)
{
    if(!InHand()||Escapes>=4)return;
    // Reflect the lift curve for an early release. Even an immediate team
    // rescue halfway up starts lowering at the exact current hand height.
    Escapes=4;
    const double Remaining=FMath::Clamp(FMath::Min(T-OwnerTrip.Start,OwnerTrip.End()-T),0.,1.10);
    OwnerTrip.Start=T+Remaining-OwnerTrip.Seconds;
    Sync();
}

void UHouseLife::FinishChase(double T)
{
    const FVector P=OwnerTrip.Point(T);
    const float Facing=OwnerTrip.Yaw;
    if(OwnerTrip.Pose==1)OwnerTrip.Gait+=float(FVector::Dist2D(OwnerTrip.From,P));
    // Walk the collision-checked path in reverse to resume the interrupted
    // errand. Do not cut through the desk or sofa to get back to its start.
    FVector Prev=P;
    int32 Index=0;
    for(int32 I=ReturnPath.Num()-1;I>=0;--I)
    {
        const FVector D=ReturnPath[I]-Prev;
        if(D.Size2D()<24.)continue;
        Visits.Insert(FVisit{ReturnPath[I],float(D.Rotation().Yaw),1,float(D.Size2D()/3150.)},Index++);
        Prev=ReturnPath[I];
    }
    ReturnPath.Reset();
    OwnerTrip.From=OwnerTrip.To=P;
    OwnerTrip.Pose=0;OwnerTrip.Yaw=Facing;
    OwnerTrip.Start=T;OwnerTrip.Seconds=.81f;
    LastBeat=OwnerTrip.Gait+1320.;
    bMoved=false;
    HumanRetry=T+7.5;
    NextLook=HumanRetry;
    bChasing=false;
    Quarry.Reset();
    MarkThreat(nullptr,false,0);
    Sync();
}

bool UHouseLife::HuntResident(double T)
{
    if(OwnerTrip.Pose==16)
    {
        if(!IsValid(Pinned)||!Pinned->GetController()||Pinned->IsDown()||T>=OwnerTrip.End())
        {
            if(IsValid(Pinned)&&Escapes<4)Pinned->Harm(12.f);
            ReleaseHold(T);
            return true;
        }
        const FVector Goal=HandPoint+FVector(0,0,1390.*Lift(T));
        if(!Pinned->GetActorLocation().Equals(Goal,.2))
        {
            FHitResult Hit;
            Pinned->SetActorLocation(Goal,true,&Hit,ETeleportType::TeleportPhysics);
            if(Hit.bBlockingHit)
            {
                if(Escapes==4||T>OwnerTrip.End()-1.1)ReleaseHold(T);
                else LowerHand(T);
            }
        }
        return true;
    }
    if(!bChasing)
    {
        if(!Present()||!IsValid(Watched)||T<HumanRetry||Pinned||OwnerTrip.Pose==10||OwnerTrip.Pose==14||
            KitchenVisit::Hallway(OwnerTrip.Point(T))||KitchenVisit::Serving(OwnerTrip.Pose)||
            DishStop==KitchenVisit::Held||Prey.Get()==Watched.Get()||
            Awareness(Watched,false)<1.f||!Suspect(Watched,false))return false;
        const auto& V=OwnerTrip;
        const FVector Here=V.Point(T);
        const bool Walking=V.Pose==1||V.Pose==9;
        const bool AtSeat=V.Pose>=2&&V.Pose<=4;
        // Interrupted walks resume at their original speed. Unfinished prop
        // interactions have already applied their one-shot effect, so skip
        // replaying them. Seated activities can resume when the coast clears.
        if((Walking||AtSeat)&&V.End()-T>.16)
            Visits.Insert(FVisit{V.To,V.Yaw,V.Pose,float(V.End()-T)},0);
        ReturnPath.Reset();
        if(Walking)OwnerTrip.Gait+=float(FVector::Dist2D(V.From,Here));
        Quarry=Watched.Get();
        LastHumanSight=Watched->GetActorLocation();
        HumanDeadline=T+10.;
        HumanScan=T+1.15;
        NextBeatCue=T+.55;
        bChasing=true;
        OwnerTrip.From=Here;
        // Step clear of the throw hanging off the sofa before starting
        // the 480-unit body sweep. Its lowest fold extends to Y=-4620.
        OwnerTrip.To=AtSeat?(V.Pose==4?FVector(-18300,2420,0):FVector(-1990,-3830,0)):Here;
        OwnerTrip.Pose=AtSeat?0:8;
        OwnerTrip.Seconds=AtSeat?.86f:.48f;
        OwnerTrip.Start=T;
        OwnerTrip.Yaw=float((LastHumanSight-Here).Rotation().Yaw);
        AttentionUntil=0.;
        MarkThreat(Quarry.Get(),false,1);
        Cue(3,Here);
        Sync();
        UE_LOG(LogTemp,Display,TEXT("TD resident pursues seat=%d stood=%d"),Watched->Seat,int(AtSeat));
        return true;
    }
    auto* Hero=Quarry.Get();
    if(!IsValid(Hero)||!Hero->GetController()||Hero->IsDown()||Pinned||T>HumanDeadline)
    {FinishChase(T);return true;}
    if(T<OwnerTrip.End())return true;
    if(OwnerTrip.Pose==15)
    {
        if(Suspect(Hero,false)&&FVector::Dist(HandPoint,Hero->GetActorLocation())<218.&&
            ClearReach(OwnerTrip.To+FVector(0,0,1810),Hero->GetActorLocation(),32.))
        {
            StartHandHold(Hero,T);
            if(InHand())return true;
        }
        FinishChase(T);
        return true;
    }
    const FVector P=OwnerTrip.To;
    if(OwnerTrip.Pose==1)OwnerTrip.Gait+=float(FVector::Dist2D(OwnerTrip.From,P));
    auto Travel=[&](const FVector& Goal,float Yaw,uint8 Pose,float Seconds)
    {
        OwnerTrip.From=P;OwnerTrip.To=Goal;OwnerTrip.Start=T;
        OwnerTrip.Seconds=Seconds;OwnerTrip.Yaw=Yaw;OwnerTrip.Pose=Pose;
        Sync();
    };
    const bool Visible=Suspect(Hero,false);
    if(Visible)
    {
        HumanScan=T+3.25;
        LastHumanSight=Hero->GetActorLocation();
    }
    else if(T>=HumanScan){OwnerTrip.From=P;FinishChase(T);return true;}
    const FVector D=LastHumanSight-P;
    const FVector Dir=D.GetSafeNormal2D(UE_SMALL_NUMBER,FRotator(0,OwnerTrip.Yaw,0).Vector());
    const float Heading=float(Dir.Rotation().Yaw);
    const double Distance=D.Size2D();
    MarkThreat(Hero,false,Visible?1:3);
    const bool Reachable=Visible&&LastHumanSight.Z<=365.&&Hero->CanAct()&&!Hero->Casualty;
    if(Reachable&&Distance>=950.&&Distance<=1590.&&
        ClearReach(P+FVector(0,0,1810.),LastHumanSight,32.)&&
        ClearReach(LastHumanSight+FVector(0,0,140.),LastHumanSight+FVector(0,0,1620.),126.))
    {
        HandPoint=LastHumanSight;
        // The right hand is ~16 cm to the right of the midline.
        Travel(P,Heading-24.f,15,1.08f);
        MarkThreat(Hero,false,2);
        Cue(4,HandPoint);
        return true;
    }
    FVector Dest;
    // Keep sight of a player above the floor from the nearest clear approach.
    // The next decision can intercept a descent without reaching through a desk.
    const FVector Goal=LastHumanSight-Dir*(Visible?(Reachable?1310.:1650.):1080.);
    if((Visible||Distance>1450.)&&MakeStep(P,Goal,false,Dest))
    {
        ReturnPath.Add(P);
        const double Length=FVector::Dist2D(P,Dest);
        Travel(Dest,Heading,1,FMath::Max(.17f,float(Length/3880.)));
        if(T>=NextBeatCue){Cue(FMath::RandHelper(2),Dest);NextBeatCue=T+.55;}
    }
    else
    {
        // Stay at the last clear point when the route is blocked.
        Travel(P,Heading,8,Visible?.42f:1.12f);
    }
    return true;
}
