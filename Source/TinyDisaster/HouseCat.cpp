#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "TinyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

bool UHouseLife::CatPath(const FVector& A,const FVector& B) const
{
    if(ATinyState::AtBase(B)||B.Z>210||
        (!KitchenVisit::OnRoute(B)&&(B.X<-32400||B.X>5350||FMath::Abs(B.Y)>6860)))return false;
    const FVector Up(0,0,530);
    if((A.X< -34000.||B.X< -34000.)&&FurnitureInWay(A+Up,B+Up,328.))return false;
    if(GetWorld()->SweepTestByObjectType(A+Up,B+Up,FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),
        FCollisionShape::MakeBox(FVector(328,328,455))))return false;
    if(Props.Num()&&FMath::PointDistToSegment(Props[0]->GetComponentLocation(),A,B)<960.)return false;
    return FMath::PointDistToSegment(Fan(),A,B)>990.;
}
void UHouseLife::Hear(const FVector& Where,bool bThrown)
{
    if(!bEnabled||!GetOwner()->HasAuthority()||ATinyState::AtBase(Where))return;
    if(!bForced)ResidentNoise(Where);
    if(Pinned)return;
    const double T=Now();
    if(FVector::Dist2D(Where,Cat.Point(T))>(bThrown?7100.:3800.)||(!bThrown&&NoiseUntil>T&&bLure))return;
    Noise=Where;Noise.Z=0;
    NoiseUntil=T+(bThrown?4.5:1.8);
    bLure=bThrown;
    if(bThrown)
    {
        Prey.Reset();MarkThreat(nullptr,true,0);
        if(Cat.Pose==6)SetCat(4,Cat.Point(T),.33f,Cat.Yaw);
        SafeUntil=NextCuriosity=T+6.;
        NextSense=0;
    }
}
void UHouseLife::SetCat(uint8 Pose,const FVector& Target,float Duration,float Yaw)
{
    const double T=Now();
    Cat.From=Cat.Point(T);
    Cat.To=Target;
    Cat.Start=T;Cat.Seconds=Duration;Cat.Pose=Pose;Cat.Yaw=Yaw;
    Sync();
}
bool UHouseLife::Help(const ATinyCharacter* Hero) const
{
    if(!IsValid(Pinned)||!Hero)return false;
    const FVector Reach=HandPoint;
    return !Robot()->IsTrapped(Hero)&&Hero!=Pinned&&Hero->CanAct()&&!Hero->Carry&&!Hero->Casualty&&
        FVector::DistSquared(Hero->GetActorLocation(),Reach)<565.*565.&&
        !GetWorld()->LineTraceTestByObjectType(Hero->GetActorLocation(),Reach,
            FCollisionObjectQueryParams(ECC_WorldStatic));
}
void UHouseLife::ReleaseHold(double T)
{
    if(!GetOwner()->HasAuthority())return;
    if(IsValid(Pinned))
    {
        auto* Move=Pinned->GetCharacterMovement();
        Move->ClearAccumulatedForces();
        Move->StopMovementImmediately();
        Move->SetMovementMode(MOVE_Falling);
        if(!Pinned->IsLocallyControlled()&&Pinned->GetController())Pinned->ClientVacuumSeat(INDEX_NONE,Pinned->GetActorLocation());
        Protection.Add(Pinned.Get(),T+16.);
        Pinned->ForceNetUpdate();
    }
    Pinned=nullptr;Escapes=0;
    if(OwnerTrip.Pose==16)FinishChase(T);
}
bool UHouseLife::Rescue(ATinyCharacter* Hero)
{
    if(!GetOwner()->HasAuthority()||!Hero||!Pinned)return false;
    if(Help(Hero))
    {
        Protection.Add(Hero,Now()+10.);
        LowerHand(Now());
        return true;
    }
    if(Pinned!=Hero)return false;
    BreakHold(Hero,0);
    return true;
}
int UHouseLife::NextGrip() const
{
    if(Escapes>=3)return 0;
    return ((Escapes+PawSeed)&1)?1:-1;
}
void UHouseLife::BreakHold(ATinyCharacter* Hero,int Key)
{
    if(!GetOwner()->HasAuthority()||!Hero||Pinned!=Hero||Escapes>=4||Now()-LastEscape<.13)return;
    LastEscape=Now();
    if(Key==NextGrip())
    {
        Hero->Tremor(4);
        if(Escapes<3)++Escapes;
        else LowerHand(Now());
    }
    else if(Escapes>0)--Escapes;
    Sync();
}
void UHouseLife::YieldToVacuum(FVector Center)
{
    const double T=Now();
    if(Pinned||(T<Cat.End()&&Cat.Pose==1))return;
    const FVector P=Cat.Point(T);
    const FVector R=(P-Center).GetSafeNormal2D();
    for(float A:{0.f,50.f,-50.f,95.f,-95.f,130.f,-130.f})
    {
        const FVector Dest=P+R.RotateAngleAxis(A,FVector::UpVector)*1970.;
        if(!CatPath(P,Dest))continue;
        Prey.Reset();MarkThreat(nullptr,true,0);SafeUntil=T+3.;
        SetCat(1,Dest,1.04f,(Dest-P).Rotation().Yaw);return;
    }
}
void UHouseLife::SwatPlayer(ATinyCharacter* Hero,double T)
{
    // The right forepaw sweeps forward and across the cat. Probe with the
    // player's capsule, favouring a clear arc over a throw into a chair leg.
    // CharacterMovement still resolves all actual contacts during flight.
    const FVector At=Hero->GetActorLocation();
    const FVector Origin=Cat.Point(T);
    const FVector Away=(At-Origin).GetSafeNormal2D(UE_SMALL_NUMBER,FRotator(0,Cat.Yaw,0).Vector());
    const auto* Body=Hero->GetCapsuleComponent();
    const FCollisionShape Shape=FCollisionShape::MakeCapsule(Body->GetScaledCapsuleRadius(),Body->GetScaledCapsuleHalfHeight()-1.f);
    FCollisionQueryParams Filter(SCENE_QUERY_STAT(PawArc),false,Hero);
    if(Hero->Carry)Filter.AddIgnoredActor(Hero->Carry.Get());
    constexpr double Speed=1120.,LiftSpeed=405.;
    const double Gravity=FMath::Max(1.,-double(Hero->GetCharacterMovement()->GetGravityZ()));
    const double Flight=FMath::Min(1.,2.*LiftSpeed/Gravity);
    FVector Launch=Away*Speed+FVector(0,0,LiftSpeed);
    double Best=-1.;
    for(float SwatYaw:{-24.f,-10.f,-43.f,7.f,29.f,-60.f,55.f})
    {
        const FVector Velocity=Away.RotateAngleAxis(SwatYaw,FVector::UpVector)*Speed+FVector(0,0,LiftSpeed);
        FVector From=At;
        double Clearance=1.;
        constexpr int32 Steps=6;
        for(int32 I=1;I<=Steps;++I)
        {
            const double Time=Flight*I/Steps;
            const FVector To=At+Velocity*Time-FVector(0,0,.5*Gravity*Time*Time);
            FHitResult Hit;
            if(GetWorld()->SweepSingleByChannel(Hit,From,To,FQuat::Identity,ECC_Pawn,Shape,Filter))
            {
                Clearance=(I-1.+Hit.Time)/Steps;
                break;
            }
            From=To;
        }
        if(Clearance>Best){Best=Clearance;Launch=Velocity;}
        if(Best>.96)break;
    }

    Hero->Drop(false);
    Hero->Harm(9.f);
    Hero->PawLaunch(Launch,T);
    NextSwat=T+2.;
    // Keep tracking the moving toy without granting a second hit on landing.
    // This cooldown only gates the paw. Protection would also hide the hero.
    PressTime=FMath::Max(PressTime,T+1.95);
    LastAnimalSight=At;
    NextAnimalScan=T+3.1;
    MarkThreat(Hero,true,1);
    SetCat(7,Origin,.50f,Cat.Yaw);
    Cue(10,At);
    UE_LOG(LogTemp,Display,TEXT("TD paw hit seat=%d launch=%s clearance=%.2f"),Hero->Seat,*Launch.ToString(),Best);
}

void UHouseLife::Animal(double T)
{
    if(Cat.Pose==7&&T<Cat.End())return;
    // Poll sight at the usual rate, but resolve the brief contact on the first
    // game frame crossing .76 so the visible paw and the launch stay together.
    if(Cat.Pose!=6&&T<NextSense)return;
    NextSense=T+.105;
    const FVector P=Cat.Point(T);
    const bool Alerted=Active(EHouseEvent::Alert);
    auto Withdraw=[&]()
    {
        MarkThreat(nullptr,true,0);
        Prey.Reset();
        SafeUntil=T+3.8;
        SetCat(9,P,1.65f,Cat.Yaw+34);
    };
    if(Cat.Pose==6)
    {
        if(Cat.Alpha(T)<.76f)return;
        auto* Hero=Prey.Get();
        if(!Pinned&&T>=NextSwat&&Suspect(Hero,true)&&Hero->CanAct()&&!Hero->Casualty&&
            Hero->GetActorLocation().Z<=365.&&FVector::Dist(PawPoint,Hero->GetActorLocation())<213.&&
            ClearReach(P+FVector(0,0,510),Hero->GetActorLocation(),28.))
        {
            SwatPlayer(Hero,T);
            return;
        }
        Withdraw();return;
    }
    if(NoiseUntil>T&&(bLure||(!Prey.IsValid()&&Cat.Pose!=5)))
    {
        const FVector D=Noise-P;
        const float Yaw=D.Rotation().Yaw;
        const FVector Goal=Noise-D.GetSafeNormal2D()*880.;
        const bool Travel=D.Size2D()>1120.&&CatPath(P,Goal);
        NoiseUntil=0;
        Prey.Reset();
        MarkThreat(nullptr,true,0);
        SetCat(8,Travel?Goal:P,Travel?float(FVector::Dist2D(P,Goal)/1550.):2.2f,Yaw);
        bLure=false;
        return;
    }
    if(AnimalThreat)
    {
        auto* Hero=Prey.Get();
        if(!IsValid(Hero)||!Hero->GetController()||Hero->IsDown()||Pinned||T>PressTime)
        {Withdraw();return;}
        const bool Visible=Suspect(Hero,true);
        if(Visible)
        {
            NextAnimalScan=T+3.1;
            LastAnimalSight=Hero->GetActorLocation();
        }
        else if(T>=NextAnimalScan){Withdraw();return;}
        MarkThreat(Hero,true,Visible?1:3);
        if(T<Cat.End())return;
        const FVector D=LastAnimalSight-P;
        const FVector Dir=D.GetSafeNormal2D(UE_SMALL_NUMBER,FRotator(0,Cat.Yaw,0).Vector());
        const float Yaw=float(Dir.Rotation().Yaw);
        const bool Reachable=Visible&&LastAnimalSight.Z<=365.&&Hero->CanAct()&&!Hero->Casualty;
        if(Reachable&&T>=NextSwat&&D.Size2D()>=375.&&D.Size2D()<=1050.&&
            ClearReach(P+FVector(0,0,510),LastAnimalSight,28.))
        {
            PawPoint=LastAnimalSight;
            SetCat(6,P,Alerted?.91f:1.06f,Yaw);
            MarkThreat(Hero,true,2);
            Cue(5,P);return;
        }
        FVector Goal=LastAnimalSight-Dir*(Visible&&!Reachable?1190.:855.);
        Goal.Z=P.Z;
        if(Reachable&&D.Size2D()>1590.&&D.Size2D()<2520.&&Cat.Pose==4&&CatPath(P,Goal))
        {
            // Pose 10 is a committed pounce. Running steps never bounce
            // just because their path happened to be short.
            SetCat(10,Goal,.54f,Yaw);
            Cue(3,P);return;
        }
        FVector Dest;
        if((Visible||D.Size2D()>1120.)&&MakeStep(P,Goal,true,Dest))
        {
            SetCat(Visible?5:8,Dest,FMath::Max(.18f,float(FVector::Dist2D(P,Dest)/(Visible?2370.:1150.))),Yaw);
        }
        else if(Visible)
        {
            // Wait below the ledge, watching the landing zone.
            PawPoint=LastAnimalSight;
            SetCat(4,P,.36f,Yaw);
        }
        else SetCat(8,P,.69f,Yaw+FMath::FRandRange(-24.f,24.f));
        return;
    }
    // The cat's reaction depends on the immediate danger to this player.
    // A distant vacuum, a seated owner or a running fan cannot freeze it.
    if(T>=SafeUntil&&!Pinned&&!bStageRoutine)
    {
        double Best=DBL_MAX;
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
        {
            if(Quarry.Get()==*It||Awareness(*It,true)<1.f||!Suspect(*It,true))continue;
            if(Robot()->Phase==EDisasterPhase::Cleaning&&FVector::Dist2D(It->GetActorLocation(),Robot()->GetActorLocation())<1530.)continue;
            const double D=FVector::DistSquared2D(It->GetActorLocation(),P);
            if(D<Best){Best=D;Prey=*It;}
        }
        if(auto* Target=Prey.Get())
        {
            LastAnimalSight=Target->GetActorLocation();
            NextAnimalScan=T+3.1;
            PressTime=T+(Alerted?10.:8.);
            PawPoint=LastAnimalSight;
            SetCat(4,P,Alerted?.45f:.67f,(LastAnimalSight-P).Rotation().Yaw);
            MarkThreat(Target,true,1);
            Cue(5,P);
            UE_LOG(LogTemp,Display,TEXT("TD cat pursues seat=%d awake=1"),Target->Seat);
            return;
        }
    }
    if(auto* Subject=CatFocus.Get();Subject&&T>=NextCuriosity&&Awareness(Subject,true)>.30f&&
       Robot()->Phase!=EDisasterPhase::Cleaning)
    {
        const float Turn=float((Subject->GetActorLocation()-P).Rotation().Yaw);
        if(Cat.Pose!=4||T>=Cat.End()||FMath::Abs(FMath::FindDeltaAngleDegrees(Cat.Yaw,Turn))>16.f)
        {
            if(Cat.Pose==2)Cue(5,P);
            PawPoint=Subject->GetActorLocation();
            SetCat(4,P,1.8f,Turn);
        }
        NextCuriosity=T+.42;
        return;
    }
    if(T<Cat.End())return;
    if(Cat.Pose==9||Cat.Pose==8)
    {
        SetCat(3,P,FMath::FRandRange(2.f,5.f),Cat.Yaw);return;
    }
    if(!bStageRoutine&&PatrolKitchen(P,T))return;
    if(!Alerted&&Cat.Pose==1&&FMath::FRand()<.54f)
    {
        SetCat(FMath::RandBool()?2:3,P,FMath::FRandRange(6.f,15.f),Cat.Yaw);return;
    }
    static const FVector Spots[]={{-4400,-2060,0},{-4960,2000,0},{-8850,540,0},{-6900,-2230,0},{-2750,1860,33},
        {-11800,-830,0},{-15220,90,0},{-2560,-2770,33},{700,1770,33},{-18540,-480,0}};
    const int First=FMath::RandHelper(UE_ARRAY_COUNT(Spots));
    for(int I=0;I<int(UE_ARRAY_COUNT(Spots));++I)
    {
        const auto& B=Spots[(First+I)%UE_ARRAY_COUNT(Spots)];
        const double D=FVector::Dist2D(B,P);
        if(D<1100||D>10200||!CatPath(P,B))continue;
        if(Present()&&FMath::PointDistToSegment(OwnerTrip.Point(T),P,B)<1870.)continue;
        if(Robot()->Phase!=EDisasterPhase::Docked&&FMath::PointDistToSegment(Robot()->GetActorLocation(),P,B)<1480.)continue;
        SetCat(1,B,float(D/(Alerted?1640.:1120.)),(B-P).Rotation().Yaw);return;
    }
    SetCat(0,P,2.5f,Cat.Yaw+30);
}

bool UHouseLife::PatrolKitchen(const FVector& P,double T)
{
    using namespace KitchenVisit;
    // Noise, hunting and the vacuum can interrupt any leg. Re-enter the
    // corridor at a currently visible waypoint instead of replaying a path.
    if(!bKitchenBound&&P.X> -22500.)
    {
        if(T<NextPatrol)return false;
        NextPatrol=T+FMath::FRandRange(46.f,86.f);
        bool Interested=WantsMeal()||FMath::FRand()<.19f;
        for(TActorIterator<ATinyCharacter> It(GetWorld());It&&!Interested;++It)
            Interested=It->GetController()&&InRoom(It->GetActorLocation());
        if(!Interested)return false;
        bKitchenBound=true;
    }
    if(bKitchenBound&&P.X< -45400.)
    {
        bKitchenBound=false;
        NextPatrol=T+FMath::FRandRange(91.f,135.f);
        SetCat(3,P,FMath::FRandRange(9.f,24.f),Cat.Yaw+55.f);
        return true;
    }
    static const FVector Route[]={{-4770,260,0},{-10240,0,0},{-15500,0,0},{-21600,0,0},
        {-26700,0,0},Landing,Entry,Tile,Aisle,{-40700,-7370,0},{-46500,-7320,0}};
    constexpr int Count=UE_ARRAY_COUNT(Route);
    int Nearest=0;
    for(int I=1;I<Count;++I)
        if(FVector::DistSquared2D(P,Route[I])<FVector::DistSquared2D(P,Route[Nearest]))Nearest=I;
    const int Direction=bKitchenBound?1:-1;
    const bool Nearby=FVector::DistSquared2D(Route[Nearest],P)<440.*440.;
    const int First=Nearest+(Nearby?Direction:0);
    const int End=bKitchenBound?Count-1:0;
    for(int I=End;(I-First)*Direction>=0;I-=Direction)
    {
        const FVector& B=Route[I];
        const double D=FVector::Dist2D(B,P);
        if(D>9400.||D<75.||!CatPath(P,B))continue;
        if(Present()&&FMath::PointDistToSegment(OwnerTrip.Point(T),P,B)<1850.)continue;
        if(Robot()->Phase!=EDisasterPhase::Docked&&
            FMath::PointDistToSegment(Robot()->GetActorLocation(),P,B)<1500.)continue;
        SetCat(1,B,float(D/1540.),float((B-P).Rotation().Yaw));
        return true;
    }
    if(P.X> -22500.)return false;
    // An occupied doorway is temporary. Wait off the threshold.
    SetCat(0,P,1.6f,Cat.Yaw+18);
    return true;
}
