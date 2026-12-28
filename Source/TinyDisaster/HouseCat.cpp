#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "TinyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

FVector UHouseLife::Paw(const FHomeTrip& Track)
{
    return Track.To+FRotator(0,Track.Yaw,0).Vector()*900.+FVector(0,0,106);
}
bool UHouseLife::CatPath(const FVector& A,const FVector& B) const
{
    if(ATinyState::AtBase(B)||B.Z>210||B.X<-32400||B.X>5350||FMath::Abs(B.Y)>6860)return false;
    const FVector Up(0,0,530);
    if(GetWorld()->SweepTestByObjectType(A+Up,B+Up,FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),
        FCollisionShape::MakeBox(FVector(328,328,455))))return false;
    if(Props.Num()&&FMath::PointDistToSegment(Props[0]->GetComponentLocation(),A,B)<960.)return false;
    return FMath::PointDistToSegment(Fan(),A,B)>990.;
}
bool UHouseLife::Suspect(const ATinyCharacter* Hero,bool bWatch) const
{
    if(!IsValid(Hero)||!Hero->CanAct()||!Hero->GetController()||Hero->Casualty||
       Protection.FindRef(Hero)>Now()||StepGrace.FindRef(Hero)>Now())return false;
    const FVector P=Hero->GetActorLocation();
    if(P.Z>330.||Sheltered(P))return false;
    const FVector Face=Cat.Point(Now())+FVector(0,0,760);
    const FVector R=P-Face;
    const double Radius=Active(EHouseEvent::Alert)?6900.:4200.;
    if(R.Size2D()>Radius)return false;
    // Losing sight immediately cancels a swipe even while the meter decays.
    if(!bWatch&&Awareness(Hero,true)<.85f)return false;
    if(Hero->bIsCrouched&&R.Size2D()>1450.)return false;
    return !GetWorld()->LineTraceTestByObjectType(Face,P,FCollisionObjectQueryParams(ECC_WorldStatic));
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
        Prey.Reset();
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
    return IsValid(Pinned)&&Hero&&Hero!=Pinned&&Hero->CanAct()&&!Hero->Carry&&!Hero->Casualty&&
        FVector::DistSquared(Hero->GetActorLocation(),Pinned->GetActorLocation())<565.*565.&&
        !GetWorld()->LineTraceTestByObjectType(Hero->GetActorLocation(),Pinned->GetActorLocation(),
            FCollisionObjectQueryParams(ECC_WorldStatic));
}
void UHouseLife::FreeCat(double T)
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
    Pinned=nullptr;Escapes=0;Prey.Reset();
    SafeUntil=T+FMath::FRandRange(32.f,53.f);
    SetCat(9,Cat.Point(T),3.4f,Cat.Yaw+34);
}
bool UHouseLife::Rescue(ATinyCharacter* Hero)
{
    if(!GetOwner()->HasAuthority()||!Hero||!Pinned)return false;
    if(Help(Hero))
    {
        Protection.Add(Hero,Now()+10.);
        FreeCat(Now());
        return true;
    }
    if(Pinned!=Hero)return false;
    BreakHold(Hero,0);
    return true;
}
int UHouseLife::NextGrip() const
{
    if(Escapes==3)return 0;
    return ((Escapes+PawSeed)&1)?1:-1;
}
void UHouseLife::BreakHold(ATinyCharacter* Hero,int Key)
{
    if(!GetOwner()->HasAuthority()||!Hero||Pinned!=Hero||Now()-LastEscape<.13)return;
    LastEscape=Now();
    if(Key==NextGrip())
    {
        Hero->Tremor(4);
        if(++Escapes>=4)FreeCat(Now());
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
        Prey.Reset();SafeUntil=T+8.;
        SetCat(1,Dest,1.04f,(Dest-P).Rotation().Yaw);return;
    }
}
void UHouseLife::Animal(double T)
{
    if(Cat.Pose==7)
    {
        if(!IsValid(Pinned)||!Pinned->GetController()||Pinned->IsDown()||T>=Cat.End())FreeCat(T);
        return;
    }
    if(T<NextSense)return;
    NextSense=T+.13;
    const FVector P=Cat.Point(T);
    const bool Alerted=Active(EHouseEvent::Alert);
    if(Cat.Pose==6)
    {
        if(Cat.Alpha(T)<.67f)return;
        auto* Hero=Prey.Get();
        if(Suspect(Hero,true)&&FVector::Dist2D(Paw(Cat),Hero->GetActorLocation())<360.)
        {
            Hero->Drop(false);Hero->Harm(8.f);
            if(!Hero->IsDown())
            {
                auto* Move=Hero->GetCharacterMovement();
                Move->StopMovementImmediately();Move->DisableMovement();Move->ClearAccumulatedForces();
                Pinned=Hero;Escapes=0;LastEscape=T;PawSeed=FMath::RandHelper(2);
                const FVector Spot=Paw(Cat);
                if(!GetWorld()->SweepTestByChannel(Hero->GetActorLocation(),Spot,FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeCapsule(33,87),FCollisionQueryParams(SCENE_QUERY_STAT(PawHold),false,Hero)))
                    Hero->SetActorLocation(Spot,false,nullptr,ETeleportType::TeleportPhysics);
                if(!Hero->IsLocallyControlled())Hero->ClientVacuumSeat(-2,Hero->GetActorLocation());
                Hero->ForceNetUpdate();
                SetCat(7,P,9.f,Cat.Yaw);
                Cue(5,P);
                return;
            }
        }
        FreeCat(T);return;
    }
    if(NoiseUntil>T&&(bLure||(!Prey.IsValid()&&Cat.Pose!=5)))
    {
        const FVector D=Noise-P;
        const float Yaw=D.Rotation().Yaw;
        const FVector Goal=Noise-D.GetSafeNormal2D()*880.;
        const bool Travel=D.Size2D()>1120.&&CatPath(P,Goal);
        NoiseUntil=0;
        Prey.Reset();
        SetCat(8,Travel?Goal:P,Travel?float(FVector::Dist2D(P,Goal)/1550.):2.2f,Yaw);
        bLure=false;
        return;
    }
    if(Prey.IsValid())
    {
        auto* Hero=Prey.Get();
        if(!Suspect(Hero,true)||T>PressTime||Robot()->Phase==EDisasterPhase::Cleaning)
        {
            FreeCat(T);return;
        }
        const FVector D=Hero->GetActorLocation()-P;
        const float Yaw=D.Rotation().Yaw;
        if(T<Cat.End())return;
        if(D.Size2D()>1450.&&D.Size2D()<2600.&&Cat.Pose==4)
        {
            FVector Land=Hero->GetActorLocation()-D.GetSafeNormal2D()*970.;
            Land.Z=0;
            if(CatPath(P,Land))
            {
                SetCat(5,Land,.58f,Yaw);
                Cue(3,P);return;
            }
        }
        if(D.Size2D()<1240.&&D.Size2D()>610.)
        {
            SetCat(6,P,1.04f,Yaw);
            Cue(3,P);
            return;
        }
        FVector B=Hero->GetActorLocation()-D.GetSafeNormal2D()*970.;
        B.Z=0;
        B=P+(B-P).GetClampedToMaxSize(1520.);
        if(!CatPath(P,B)){FreeCat(T);return;}
        SetCat(5,B,FMath::Max(.28f,float(FVector::Dist2D(P,B)/2300.)),Yaw);
        return;
    }
    // Looking and waking are allowed even during the grace window; only
    // physical pursuit spends a hazard slot. A lure always takes precedence.
    const bool QuietRoom=Alert.Kind==EHouseEvent::Quiet||Alerted;
    if(T>=SafeUntil&&QuietRoom&&Robot()->Phase==EDisasterPhase::Docked&&
       (bForced||Alerted||!Present()||FVector::Dist2D(OwnerTrip.Point(T),P)>4700.))
    {
        double Best=DBL_MAX;
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
        {
            if(!Suspect(*It,false)||It->Seat>=4||T-Attention[It->Seat].LastCat>.18)continue;
            const double D=FVector::DistSquared2D(It->GetActorLocation(),P);
            if(D<Best){Best=D;Prey=*It;}
        }
        if(auto* Target=Prey.Get())
        {
            PressTime=T+(Alerted?6.:4.8);
            SetCat(4,P,Alerted?1.25f:1.7f,(Target->GetActorLocation()-P).Rotation().Yaw);
            Cue(5,P);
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
