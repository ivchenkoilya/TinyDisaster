#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace Home
{
    const FVector Door(-38500,4500,0);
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
    FVector At=Home::Door;
    auto Pause=[&](uint8 Pose,float Yaw,float Seconds){Visits.Add({At,Yaw,Pose,Seconds});};
    auto Go=[&](FVector P,uint8 Pose=1,float Speed=3650.f)
    {
        const FVector D=P-At;
        if(D.Size2D()>1.)Visits.Add({P,float(D.Rotation().Yaw),Pose,float(D.Size2D()/Speed)});
        At=P;
    };
    const bool Lamps=Routine==1||Routine==2;
    auto Lighting=[&](){if(Lamps){Go(WallSwitch);Pause(10,180,1.65f);Go(Lobby);}};
    Go(Threshold);Go(Lobby);Lighting();Go(Hall);
    const bool Work=Routine==1;
    const bool Clean=Routine==3;
    if(Work)
    {
        Go({-18280,30,0});
        Go({-18300,2420,0});
        Pause(0,90,.55f);
        At=HallSeat;
        Pause(4,90,.64f);
        Pause(4,90,FMath::FRandRange(17.f,33.f));
        Pause(0,90,.75f);
        Go({-18300,0,0});
    }
    else
    {
        if(Routine==4)
        {
            Go({-15880,-520,0});Pause(8,-100,3.8f);
        }
        Go({-9830,0,0});
        if(Clean||Routine==5||FMath::FRand()<.38f)
        {
            Go(Switch);Pause(Clean?7:5,65,2.1f);Go({-9830,0,0});
        }
        if(Routine==2||Routine==4)
        {
            Go({-7600,930,0});Go({-7620,4270,0});Go({-9080,4330,0});
            Pause(uint8(11+FMath::RandRange(0,2)),90,5.4f);
            Go({-7620,4270,0});Go({-7600,930,0});
        }
        Go(Centre);
        if(Routine==0||Routine==2)
        {
            Go({-4140,-2810,0});Go(SeatEdge);
            Pause(0,92,.64f);
            At=Couch;
            Pause(Routine==0?2:3,90,.64f);
            Pause(Routine==0?2:3,90,FMath::FRandRange(15.f,31.f));
            if(Routine==0)Pause(3,90,FMath::FRandRange(6.f,12.f));
            Pause(2,90,1.f);
            At=SeatEdge;Pause(0,90,.67f);
            Go({-4140,-2810,0});
        }
        else
        {
            Go(Reach);
            Pause(Routine==4?8:0,0,2.2f);
            Pause(6,0,2.3f);
            if(Clean||Routine==5)
            {
                Go({-3890,-2870,0},9,2800);
                Pause(6,-80,2.25f);
                Go({-5430,-2860,0});
                Pause(7,-123,2.5f);
            }
        }
        Go(Centre);
    }
    Go(Hall);Go(Lobby);Lighting();Go(Threshold);Go(Home::Door);
    UE_LOG(LogTemp,Display,TEXT("TD routine plan=%d nodes=%d"),Routine,Visits.Num());
}
void UHouseLife::Footstep(FVector Where,bool bRight)
{
    Cue(bRight?0:1,Where);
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
        if(T<NextVisit)return;
        uint8 Type=FMath::RandRange(0,5);
        const uint8 Mission=GetWorld()->GetGameState<ATinyState>()->Mission;
        if(!Scripted&&Mission!=6&&T<QuietUntil)return;
        AttentionUntil=0.;
        if(Type==LastRoutine)Type=(Type+1)%6;
        if(Mission==7)Type=3;
        if(Mission==8)Type=5;
        Plan(Type);
        OwnerTrip=FHomeTrip();
        OwnerTrip.From=OwnerTrip.To=Home::Door;
        OwnerTrip.Start=T;OwnerTrip.Seconds=2.7f;
        DoorUntil=T+6.25;
        Cue(2,Home::Door);
        Sync();
        return;
    }
    if(Present())
    {
        const uint8 Pose=OwnerTrip.Pose;
        if(!Scripted&&Pose==1&&T>=NextScan&&T>=NextLook)
        {
            NextScan=T+.27;
            const FVector Eye=OwnerTrip.Point(T)+FVector(0,0,5650);
            const FVector Front=FRotator(0,OwnerTrip.Yaw,0).Vector();
            for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
            {
                const FVector P=It->GetActorLocation(),D=P-Eye;
                if(!It->CanAct()||It->bIsCrouched||It->GetVelocity().Size2D()<80.||D.Size2D()>4350.)continue;
                if(FVector::DotProduct(Front,D.GetSafeNormal2D())<.25||Sheltered(P))continue;
                if(GetWorld()->LineTraceTestByObjectType(Eye,P,FCollisionObjectQueryParams(ECC_WorldStatic)))continue;
                LastSignal=P;AttentionUntil=T+3.;break;
            }
        }
        if(Pose==1||Pose==9)
        {
            const double Walk=OwnerTrip.Gait+FVector::Dist2D(OwnerTrip.From,OwnerTrip.Point(T));
            if(Walk>=LastBeat)
            {
                const bool Right=FMath::RoundToInt(LastBeat/2657.5)%2==0;
                const auto Heel=OwnerTrip.Point(T)+FRotator(0,OwnerTrip.Yaw,0).RotateVector(FVector(1070,Right?345.:-345.,0));
                Footstep(Heel,Right);
                LastBeat+=2657.5;
            }
        }
        if(!bMoved&&OwnerTrip.Alpha(T)>.45f)
        {
            bMoved=true;
            if(Pose==6||(Pose==7&&OwnerTrip.To.Y<0))MoveFurniture(T);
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
    if(Visits.IsEmpty())
    {
        OwnerTrip=FHomeTrip();
        const bool Contact=GetWorld()->GetGameState<ATinyState>()->Mission==6;
        NextVisit=T+(Contact?FMath::FRandRange(20.f,38.f):FMath::FRandRange(90.f,180.f));
        DoorUntil=T+.8;
        Sync();return;
    }
    // Notice the disturbance at a natural stop. Never pursue the miniature.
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
    V.From=V.To;
    V.To=Next.Point;
    V.Pose=Next.Pose;V.Seconds=Next.Seconds;V.Start=T;V.Yaw=Next.Yaw;
    bMoved=false;
    if(V.From==Home::Door||V.From==Home::Threshold){LastBeat=0;V.Gait=0;}
    if(Visits.Num()==2){DoorUntil=T+4.;Cue(2,Home::Door);}
    if(V.Pose!=1&&V.Pose!=9)Cue(V.Pose>=2&&V.Pose<=4?4:3,V.To);
    Sync();
}
