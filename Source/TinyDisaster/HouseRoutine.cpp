#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "KitchenLife.h"
#include "PopDevices.h"
#include "DisasterManager.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace Home
{
    const FVector Door(-40400,4500,0);
    const FVector Handle(-35500,4480,0);
    const FVector Threshold(-34130,4500,0);
    const FVector WallSwitch(-32160,2910,0);
    const FVector Lobby(-30900,3020,0);
    const FVector Hall(-26850,0,0);
    const FVector Centre(-4840,120,0);
    const FVector HallSeat(-18355,3890,0);
    const FVector Couch(-1760,-5910,0);
    const FVector SeatEdge(-1990,-4190,0);
    const FVector Reach(-1570,-1260,0);
    const FVector Switch(-10200,1640,0);
}

void UHouseLife::Plan(uint8 Routine)
{
    using namespace Home;
    // Authored walking lanes in the existing apartment. The itinerary never samples a player location.
    LastRoutine=Routine;
    if(Routine==KitchenVisit::Routine){PlanMeal();return;}
    FVector At=Home::Door;
    auto Pause=[&](uint8 Pose,float Yaw,float Seconds){Visits.Add({At,Yaw,Pose,Seconds});};
    auto Go=[&](FVector P,uint8 Pose=1,float Speed=3650.f)
    {
        const FVector D=P-At;
        if(D.Size2D()>1.)Visits.Add({P,float(D.Rotation().Yaw),Pose,float(D.Size2D()/Speed)});
        At=P;
    };
    // Choose stops as part of an errand, with a return route from every
    // position. A night visit is quieter and shorter than a working day.
    const bool Late=Night()>.46f;
    const bool Lamps=Routine==1||Routine==2||Night()>.55f;
    // Approach the real switch when the room is dark. A late visitor
    // also turns off the light on departure if it was already on at dusk.
    const bool AlreadyLit=Devices.IsValid()&&Devices->LightOn;
    auto Lighting=[&](bool Leaving)
    {
        if(Lamps&&(!Late||Leaving||!AlreadyLit)){Go(WallSwitch);Pause(10,180,1.65f);Go(Lobby);}
    };
    Go(Handle,1,2750.f);Pause(14,0,1.65f);
    Go(Threshold,1,2220.f);Go(Lobby);Lighting(false);Go(Hall);
    const bool Clean=Routine==3,Rest=Routine==0||Routine==2,FullTour=Routine==5;
    auto Work=[&]()
    {
        Go({-18280,30,0});Go({-18300,2420,0});Pause(0,90,.55f);
        At=HallSeat;
        Pause(4,90,.64f);
        Pause(4,90,FMath::FRandRange(13.f,34.f));
        Pause(0,90,.75f);
        Go({-18300,0,0});
    };
    auto Read=[&]()
    {
        Go({-7600,930,0});Go({-7620,4270,0});Go({-9600,4350,0});
        const int Choice=FMath::RandRange(0,2);
        Pause(uint8(11+Choice),90,FMath::FRandRange(5.5f,8.6f));
        if(FMath::FRand()<.23f)Pause(uint8(11+(Choice+1)%3),90,4.8f);
        Go({-7620,4270,0});Go({-7600,930,0});
    };
    auto Sofa=[&]()
    {
        Go({-4140,-2810,0});Go(SeatEdge);Pause(0,92,.64f);
        At=Couch;Pause(2,90,.64f);
        if(Routine!=2)Pause(2,90,FMath::FRandRange(5.f,19.f));
        if(Routine==2||FMath::FRand()<.54f)Pause(3,90,FMath::FRandRange(9.f,28.f));
        Pause(2,90,1.f);
        At=SeatEdge;Pause(0,90,.67f);
        Go({-4140,-2810,0});Go(Centre);
    };
    const bool Desk=Routine==1||(!FullTour&&!Late&&(Routine==4||Routine==2)&&FMath::FRand()<.28f);
    const bool WorkFirst=Desk&&(Routine==1?FMath::FRand()<.78f:Routine==2);
    if(WorkFirst)Work();
    if(Routine==4||(Clean&&FMath::FRand()<.48f))
    {
        Go({-15880,-520,0});Pause(8,FMath::FRandRange(-124.f,-66.f),FMath::FRandRange(2.4f,4.1f));
    }
    if(Routine!=1||FMath::FRand()<(Late?.18f:.45f))
    {
        Go({-9830,0,0});
        if(Clean||FullTour||(!Late&&Routine!=4&&FMath::FRand()<.23f))
        {
            Go(Switch);Pause(Clean?7:5,65,2.1f);Go({-9830,0,0});
        }
        const bool Books=!FullTour&&(Routine==4||(!Clean&&FMath::FRand()<(Routine==0?.75f:.26f)));
        const bool Before=Books&&FMath::RandBool();
        if(Before)Read();
        Go(Centre);
        if(!FullTour&&(Routine==4||FMath::FRand()<.20f))
        {
            Go({-3820,1460,0});Pause(8,FMath::FRandRange(-30.f,35.f),FMath::FRandRange(3.1f,6.5f));
            Go(Centre);
        }
        if(Rest)Sofa();
        if(Clean||FullTour||Routine==4||(!Late&&FMath::FRand()<.21f))
        {
            Go(Reach);Pause(Routine==4?8:0,0,1.2f);Pause(6,-7,2.95f);
            if(Clean||FullTour||FMath::FRand()<.37f)
            {
                Go({-3890,-2870,0},1,2800);Go({-1980,-3510,0},1,2520);
                Pause(6,-84,3.25f);
                Go({-3970,-2800,0});Go({-5680,-3110,0});
                Pause(7,-164,3.05f);
            }
            Go(Centre);
        }
        if(Books&&!Before)Read();
    }
    if(Desk&&!WorkFirst)Work();
    Go(Hall);Go(Lobby);Lighting(true);Go(Threshold);Go(Home::Door);
    Pause(0,180,1.28f); // stay behind the leaf until it has shut
    UE_LOG(LogTemp,Display,TEXT("TD routine plan=%d nodes=%d"),Routine,Visits.Num());
}
void UHouseLife::Footstep(FVector Where,bool bRight)
{
    if(KitchenVisit::InRoom(Where))
    {
        if(auto* Room=UKitchenLife::Find(GetWorld()))Room->Cue(EKitchenSound::Step,Where);
    }
    else Cue(bRight?0:1,Where);
    const double T=Now();
    const FCollisionObjectQueryParams Fixed(ECC_WorldStatic);
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        const FVector P=It->GetActorLocation();
        const double D=FVector::Dist2D(P,Where);
        if(D>=1510||P.Z>285||!It->CanAct()||Sheltered(P)||StepGrace.FindRef(*It)>T||Protection.FindRef(*It)>T)continue;
        if(GetWorld()->LineTraceTestByObjectType(Where+FVector(0,0,178),P,Fixed))continue;
        const FVector Away=(P-Where).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
        const bool Direct=D<530.;
        const double Scale=It->bIsCrouched&&!Direct?.26:1.;
        const FVector Hit=(Away*(Direct?495.:275.)+FVector(0,0,Direct?143:61))*Scale;
        if(Direct||D<920.)It->Harm(Direct?43.f:float(12.*Scale),Hit);
        else It->GetCharacterMovement()->AddImpulse(Hit,true);
        StepGrace.Add(*It,T+3.8);
    }
    for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
    {
        if(It->Holder||!It->Body->IsSimulatingPhysics())continue;
        const FVector R=It->GetActorLocation()-Where;
        const double D=R.Size();
        if(D>2500||ATinyState::AtBase(It->GetActorLocation()))continue;
        if(GetWorld()->LineTraceTestByObjectType(Where+FVector(0,0,144),It->GetActorLocation(),Fixed))continue;
        It->Body->AddImpulse((R.GetSafeNormal2D()*242.+FVector(0,0,136))*(1.-D/2500.)/FMath::Sqrt(FMath::Max(1.f,It->Mass)),NAME_None,true);
    }
}
void UHouseLife::MoveFurniture(double T)
{
    const auto P=OwnerTrip.To;
    const uint8 Bit=P.Y<-2700?(P.X<-4750?1:4):2;
    Moved^=Bit;
    // Leave furniture where it was placed until moved by another visit or a new expedition.
    Cue(4,P);
    Sync();
}
void UHouseLife::ResidentNoise(const FVector& P)
{
    if(!GetOwner()->HasAuthority()||!Present()||Sheltered(P))return;
    const double T=Now();
    if(T<NextLook||FVector::DistSquared2D(P,OwnerTrip.Point(T))>5400.*5400.)return;
    LastSignal=P;
    AttentionUntil=T+3.5;
}
void UHouseLife::Resident(double T)
{
    bool Scripted=false;
#if !UE_BUILD_SHIPPING
    Scripted=FParse::Param(FCommandLine::Get(),TEXT("TDRoutine"));
#endif
    if(!Present()&&Visits.IsEmpty())
    {
        const bool Meal=WantsMeal();
        if((T<NextVisit&&!Meal)||(Meal&&Robot()->Phase!=EDisasterPhase::Docked))return;
        // The owner works by day, looks for a misplaced object after loud
        // activity or a disturbance, and favours reading or TV after dusk.
        const bool Late=Night()>.48f;
        const int32 DayJobs[]={1,1,1,0,0,2,3,3,4,5};
        const int32 NightJobs[]={2,2,2,0,0,0,1,4,4,0};
        const int32* Jobs=Late?NightJobs:DayJobs;
        int32 Slot=FMath::RandHelper(UE_ARRAY_COUNT(DayJobs));
        for(int I=0;I<10&&Jobs[Slot]==LastRoutine;++I)Slot=(Slot+1)%10;
        uint8 Type=uint8(Jobs[Slot]);
        if(NoiseUntil>T&&LastRoutine!=4)Type=4;
        const uint8 Mission=GetWorld()->GetGameState<ATinyState>()->Mission;
        if(!Meal&&!Scripted&&Mission!=6&&(T<QuietUntil||!MayEscalate()))return;
        if(!Meal&&!Scripted&&Robot()->Phase!=EDisasterPhase::Docked)return;
        AttentionUntil=0.;
        if(Mission==7)Type=3;
        if(Mission==8)Type=5;
        if(Meal)Type=KitchenVisit::Routine;
        Plan(Type);
        OwnerTrip=FHomeTrip();
        OwnerTrip.From=OwnerTrip.To=Home::Door;
        OwnerTrip.Start=T;OwnerTrip.Seconds=.18f;OwnerTrip.Pose=0;
        LastBeat=0.;
        DoorUntil=0.;
        Sync();
        return;
    }
    if(Present())
    {
        const uint8 Pose=OwnerTrip.Pose;
        if(Pose==1||Pose==9)
        {
            const FVector P=OwnerTrip.Point(T);
            if(KitchenVisit::OnRoute(P)&&Cat.Pose!=255&&FVector::DistSquared2D(P,Cat.Point(T))<2250.*2250.)
                YieldToVacuum(P);
            const double Walk=OwnerTrip.Gait+FVector::Dist2D(OwnerTrip.From,OwnerTrip.Point(T));
            if(Walk>=LastBeat)
            {
                const bool Right=FMath::RoundToInt(LastBeat/2657.5)%2==0;
                const auto Heel=OwnerTrip.Point(T)+FRotator(0,Pose==9?MealYaw(T):OwnerTrip.Yaw,0).RotateVector(FVector(1070,Right?345.:-345.,0));
                Footstep(Heel,Right);
                LastBeat+=2657.5;
            }
        }
        const bool Reposition=Pose==6||(Pose==7&&OwnerTrip.To.Y<0.);
        const bool PutDown=Pose==KitchenVisit::SetCounter||Pose==KitchenVisit::SetPan||
            Pose==KitchenVisit::Serve||Pose==KitchenVisit::SetSink||Pose==KitchenVisit::Stow;
        const float ContactPhase=PutDown?.73f:(Reposition||Pose==14||KitchenVisit::Action(Pose)?.28f:.45f);
        if(!bMoved&&OwnerTrip.Alpha(T)>ContactPhase)
        {
            bMoved=true;
            if(KitchenVisit::Action(Pose))UseAppliance(Pose);
            if(Reposition)MoveFurniture(T);
            if(Pose==14){DoorUntil=T+3.55;Cue(2,Home::Threshold);Sync();}
            if(Pose==5||Pose==7)
            {
                const uint8 Route=GetWorld()->GetGameState<ATinyState>()->Mission;
                if(Route==10||Route<4||(Route==7&&Pose==7)||(Route==8&&Pose==5))
                    Announce(Pose==5?EHouseEvent::Wind:EHouseEvent::Cleaning,3.f,Pose==5?22.f:45.f);
                Cue(3,OwnerTrip.To);
            }
            const uint8 CurrentMission=GetWorld()->GetGameState<ATinyState>()->Mission;
            if(Pose==8&&LastRoutine==4&&Alert.Kind==EHouseEvent::Quiet&&(CurrentMission<4||CurrentMission==10))
                Announce(EHouseEvent::Falling,3.4f,6.f);
        }
    }
    if(T<OwnerTrip.End())return;
    if(KitchenVisit::Action(OwnerTrip.Pose))FinishMealStep(OwnerTrip.Pose);
    if(Visits.IsEmpty())
    {
        StopMeal();
        OwnerTrip=FHomeTrip();
        const bool Contact=GetWorld()->GetGameState<ATinyState>()->Mission==6;
        NextVisit=T+(Contact?FMath::FRandRange(20.f,38.f):FMath::FRandRange(46.f,99.f)/EventRate);
        DoorUntil=0.;
        Sync();return;
    }
    // A noise alone earns a glance. A confirmed sighting interrupts the errand.
    if(!Scripted&&T<AttentionUntil&&T>=NextLook&&OwnerTrip.Pose==1&&Visits[0].Pose==1&&
        OwnerTrip.To.X>-30000&&FVector::DistSquared2D(LastSignal,OwnerTrip.To)<6100.*6100.)
    {
        Visits.Insert(FVisit{OwnerTrip.To,float((LastSignal-OwnerTrip.To).Rotation().Yaw),8,2.3f},0);
        AttentionUntil=0.;NextLook=T+18.;
    }
    FVisit Next=Visits[0];
    Visits.RemoveAt(0);
    auto& V=OwnerTrip;
    if(V.Pose==1||V.Pose==9)V.Gait+=float(FVector::Dist2D(V.From,V.To));
    if(KitchenVisit::Serving(Next.Pose))MealFacing=KitchenVisit::Serving(V.Pose)?MealYaw(T):V.Yaw;
    V.From=V.To;
    V.To=Next.Point;
    V.Pose=Next.Pose;V.Seconds=Next.Seconds;V.Start=T;V.Yaw=Next.Yaw;
    bMoved=false;
    if(V.From==Home::Door){LastBeat=0;V.Gait=0;}
    if(Next.Point==Home::Threshold&&V.From==Home::Lobby){DoorUntil=T+1.7;Cue(2,Home::Threshold);}
    if(KitchenVisit::Action(V.Pose))
    {
        UE_LOG(LogTemp,Display,TEXT("TD service pose=%d place=%d duration=%.2f"),V.Pose,DishStop,V.Seconds);
    }
    else if(V.Pose!=1&&V.Pose!=9)Cue(V.Pose>=2&&V.Pose<=4?4:3,V.To);
    Sync();
}
