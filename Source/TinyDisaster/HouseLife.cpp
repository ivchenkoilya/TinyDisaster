#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "PopSet.h"
#include "KitchenLife.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyClimb.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"

UHouseLife::UHouseLife(){SetIsReplicatedByDefault(true);}
void UHouseLife::BeginPlay()
{
    Super::BeginPlay();
    const auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    bInMenu=Mode&&Mode->IsTitle();
#if !UE_BUILD_SHIPPING
    const TCHAR* Cmd=FCommandLine::Get();
    // Isolate earlier fixtures that require an empty path or a fixed number of props.
    for(const TCHAR* Flag:{TEXT("TDGear"),TEXT("TDTeamGear"),TEXT("TDSurvivorCheck"),TEXT("TDChaos"),
        TEXT("TDNetTest"),TEXT("TDLan"),TEXT("TDVacuum"),TEXT("TDFooting"),TEXT("TDSmoke"),TEXT("TDShots")})
        if(FParse::Param(Cmd,Flag))bEnabled=false;
    if(FParse::Param(Cmd,TEXT("TDShowcase"))&&!GetWorld()->URL.HasOption(TEXT("Solo")))bInMenu=true;
    bForced=FParse::Param(Cmd,TEXT("TDHouse"))||FParse::Param(Cmd,TEXT("TDContracts"));
    bStageRoutine=FParse::Param(Cmd,TEXT("TDRoutine"))||FParse::Param(Cmd,TEXT("TDPop"));
#endif
    SetupRoom();
}
void UHouseLife::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHouseLife,OwnerTrip);
    DOREPLIFETIME(UHouseLife,DishStop);
    DOREPLIFETIME(UHouseLife,DishEmpty);
    DOREPLIFETIME(UHouseLife,MealFacing);
    DOREPLIFETIME(UHouseLife,Cat);
    DOREPLIFETIME(UHouseLife,Alert);
    DOREPLIFETIME(UHouseLife,Pinned);
    DOREPLIFETIME(UHouseLife,Escapes);
    DOREPLIFETIME(UHouseLife,PawSeed);
    DOREPLIFETIME(UHouseLife,Moved);
    DOREPLIFETIME(UHouseLife,DoorUntil);
    DOREPLIFETIME(UHouseLife,Suspicion);
    DOREPLIFETIME(UHouseLife,Watched);
    DOREPLIFETIME(UHouseLife,HandPoint);
    DOREPLIFETIME(UHouseLife,PawPoint);
    DOREPLIFETIME(UHouseLife,HumanThreat);
    DOREPLIFETIME(UHouseLife,AnimalThreat);
}
ADisasterManager* UHouseLife::Robot() const {return CastChecked<ADisasterManager>(GetOwner());}
double UHouseLife::Now() const
{
    auto* State=GetWorld()->GetGameState();
    return State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}
void UHouseLife::Sync(){GetOwner()->ForceNetUpdate();}
bool UHouseLife::Active(EHouseEvent Kind) const
{
    if(Alert.Kind!=Kind)return false;
    const double T=Now();
    return T>=Alert.Start&&T<Alert.End;
}
bool UHouseLife::Window(uint8 Mission) const
{
    switch(Mission)
    {
    case 6:return Present();
    case 7:return Robot()->Phase==EDisasterPhase::Cleaning;
    case 8:return Active(EHouseEvent::Wind);
    case 9:return Active(EHouseEvent::Blackout);
    default:return true;
    }
}
bool UHouseLife::PermitVacuum() const
{
    if(!bEnabled)return true;
    // Reserve the second hazard slot while weather, a blackout or a falling object is active.
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    const bool Required=State&&State->Mission==4&&!bHadIncident&&Robot()->Kitchen->Incident.Kind==EKitchenEvent::Calm;
    return (Required||MayEscalate())&&Now()>=QuietUntil&&!Present()&&Alert.Kind==EHouseEvent::Quiet&&!Pinned&&!Prey.IsValid();
}
FVector UHouseLife::Fan(){return {-9530,3150,0};}
FVector UHouseLife::Gust(){return FVector(.79,-.613,0).GetSafeNormal();}
void UHouseLife::ResetRound(ATinyState* State,double T)
{
    if(Pinned)ReleaseHold(T);
    if(Present())StopMeal();
    CurrentRound=State->Round;
    DishStop=0;DishEmpty=false;MealFacing=0;
    bKitchenBound=false;NextPatrol=T+15.;
    OwnerTrip=FHomeTrip();
    Alert=FHomeAlert();
    DoorUntil=0.;
    Visits.Reset();
    Protection.Reset();
    LastObservation=-1.;
    HumanThreat=AnimalThreat=0;
    HumanDeadline=HumanRetry=HumanScan=NextAnimalScan=NextSwat=0.;
    bChasing=false;
    Quarry.Reset();
    ReturnPath.Reset();
    NextLook=AttentionUntil=NextCuriosity=0.;
    Watched=nullptr;
    CatFocus.Reset();
    for(auto& Entry:Attention)Entry=FAttention{};
    Suspicion.SetNumZeroed(4);
    for(auto& Pair:Suspicion)Pair=0;
    StepGrace.Reset();
    Prey.Reset();
    NoiseUntil=NextSense=NextWind=0;
    bLure=false;
    Moved=0;
    ReturnFurniture=0;
    NextSample=NextDecoy=RecoveryEnd=0.;
    NextCreak=T+FMath::FRandRange(8.f,22.f);
    Stress=0.f;
    bNeedsBreak=bHadIncident=bPreferenceUsed=false;
    Pressure=EPressure::Calm;
    EventRate=1.f+.19f*State->RunPlan.Tempo;
    // Reserve the first interval for preparation, even on nightmare.
    QuietUntil=T+FMath::FRandRange(47.f,72.f)/EventRate;
    SafeUntil=T+3.;
    NextVisit=T+FMath::FRandRange(43.f,84.f)/EventRate;
    NextEvent=T+FMath::FRandRange(83.f,168.f)/EventRate;
    FVector Nest(-13690,1940,0);
    if(State->Mission==5)
    {
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            if(It->MissionPart){Nest=It->GetActorLocation()+FVector(-1390,550,0);Nest.Z=0;break;}
    }
    Cat=FHomeTrip();
    Cat.From=Cat.To=Nest;
    SetCat(2,Nest,FMath::FRandRange(18.f,37.f),-16.f);
    PlanWindow(State,T);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDRoutine")))
    {
        QuietUntil=T;NextVisit=T+5.;NextEvent=T+2.;
        SetCat(2,{-7150,-1850,0},7,-16);
    }
#endif
    Sync();
}
void UHouseLife::PlanWindow(const ATinyState* State,double T)
{
    // A handoff keeps the current weather, patrol and robot. Bring forward
    // only a distant appointment that would block the new delivery.
    CurrentLeg=State->Leg;
    const uint8 M=State->Mission;
    if(M==6&&!Present())
    {
        NextVisit=FMath::Min(NextVisit,T+FMath::FRandRange(18.f,32.f));
        QuietUntil=FMath::Min(QuietUntil,NextVisit);
    }
    if(M>=7&&M<=9)NextEvent=FMath::Min(NextEvent,T+FMath::FRandRange(23.f,37.f));
    if(M==5)NextEvent=FMath::Min(NextEvent,T+FMath::FRandRange(18.f,28.f));
}
bool UHouseLife::Announce(EHouseEvent Kind,float Delay,float Length)
{
    if(!GetOwner()->HasAuthority()||Alert.Kind!=EHouseEvent::Quiet||Pinned||Prey.IsValid())return false;
    if(Robot()->Phase!=EDisasterPhase::Docked)return false;
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(!bForced&&Now()<QuietUntil&&Match&&Match->Mission!=5&&(Match->Mission<7||Match->Mission>9))return false;
    if(!bForced&&Match&&Match->Mission!=5&&(Match->Mission<7||Match->Mission>9)&&
       (bNeedsBreak||InRecovery()||Robot()->Kitchen->Incident.Kind!=EKitchenEvent::Calm))return false;
    Alert.Kind=Kind;
    Alert.Start=Now()+Delay;
    Alert.End=Alert.Start+Length;
    Alert.Strength=FMath::FRandRange(.84f,1.12f)*(Match?1.f+.14f*Match->RunPlan.Tempo:1.f);
    bActivated=false;
    if(Kind==EHouseEvent::Cleaning)Robot()->StartWarning(Delay);
    if(Kind==EHouseEvent::Falling)
    {
        // Find a real tabletop edge below an existing loose object. A desk
        // knock can send it over the edge; there is no spawn or relocation.
        Falling.Reset();
        double Shortest=1900.;
        const FCollisionObjectQueryParams Fixed(ECC_WorldStatic);
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            const FVector P=It->GetActorLocation();
            if(It->Holder||It->MissionPart||It->Mass>5||P.Z<1000.||!It->Body->IsSimulatingPhysics())continue;
            const bool Desk=P.X<-13000&&P.X>-21600&&P.Y>3500;
            if(!Desk&&(P.X<-2000||P.X>3500||P.Y>1300||P.Y<-3300))continue;
            const FVector Direction=Desk?FVector(0,-1,0):FVector(-1,0,0);
            for(double D=110.;D<Shortest;D+=110.)
            {
                const FVector Probe=P+Direction*D;
                if(GetWorld()->LineTraceTestByObjectType(Probe+FVector(0,0,70),Probe-FVector(0,0,200),Fixed))continue;
                Shortest=D;Falling=*It;
                Alert.Focus=Probe+Direction*1190.;
                Alert.Focus.Z=Desk?0.:33.;
                break;
            }
        }
        if(!Falling.IsValid()){Alert=FHomeAlert();NextEvent=Now()+8.;return false;}
        Cue(4,Falling->GetActorLocation());
    }
    if(Kind==EHouseEvent::Wind)Cue(3,Fan()+FVector(0,0,480));
    if(Kind==EHouseEvent::Alert)Cue(5,Cat.Point(Now()));
    if(Kind==EHouseEvent::Blackout)Cue(9,FVector(-4900,-2450,1700));
    Sync();
    UE_LOG(LogTemp,Display,TEXT("TD home event=%d delay=%.1f duration=%.1f intensity=%.2f"),int(Kind),Delay,Length,Alert.Strength);
    return true;
}
void UHouseLife::Schedule(ATinyState* State,double T)
{
    if(Alert.Kind!=EHouseEvent::Quiet)
    {
        if(T>=Alert.Start&&!bActivated)
        {
            bActivated=true;
            if(Alert.Kind==EHouseEvent::Falling)Fall();
            if(Alert.Kind==EHouseEvent::Blackout)Cue(8,OwnerTrip.To);
            if(Alert.Kind==EHouseEvent::Alert&&Cat.Pose<=3&&!Pinned)SetCat(8,Cat.Point(T),1.2f,Cat.Yaw);
        }
        if(Alert.Kind==EHouseEvent::Cleaning&&Robot()->Phase==EDisasterPhase::Cleaning)
        {
            const double Deadline=T+Robot()->Remaining();
            if(FMath::Abs(Deadline-Alert.End)>.15){Alert.End=Deadline;Sync();}
            return;
        }
        if(T>=Alert.End||(Alert.Kind==EHouseEvent::Cleaning&&T>=Alert.Start+1.))
        {
            Alert=FHomeAlert();
            QuietUntil=T+FMath::FRandRange(46.f,86.f)/EventRate;
            SafeUntil=FMath::Max(SafeUntil,T+2.5);
            const bool WindowEvent=State->Mission>=7&&State->Mission<=9;
            NextEvent=T+(WindowEvent?FMath::FRandRange(21.f,36.f):FMath::FRandRange(94.f,193.f)/EventRate);
            Sync();
        }
        return;
    }
    if(T<NextEvent||Pinned||Prey.IsValid()||Robot()->Phase!=EDisasterPhase::Docked||State->Mission==4)return;
    const bool Mandatory=State->Mission>=7&&State->Mission<=9;
    if(!Mandatory&&(T<QuietUntil||Present()||!MayEscalate()))return;
    EHouseEvent Mode=EHouseEvent(FMath::RandRange(1,5));
    if(Mode==PreviousEvent)Mode=EHouseEvent(1+int(Mode)%5);
    if(!bPreferenceUsed&&State->RunPlan.Hazard>=1&&State->RunPlan.Hazard<=5)
        Mode=EHouseEvent(State->RunPlan.Hazard);
    switch(State->Mission)
    {
    case 5:Mode=EHouseEvent::Alert;break;
    case 7:Mode=EHouseEvent::Cleaning;break;
    case 8:Mode=EHouseEvent::Wind;break;
    case 9:Mode=EHouseEvent::Blackout;break;
    }
    const float Durations[]={0,30,6,54,25,29};
    if(Announce(Mode,Mode==EHouseEvent::Falling?3.5f:4.f,Durations[int(Mode)]*(1.f+.08f*State->RunPlan.Tempo)))
    {
        PreviousEvent=Mode;
        if(!Mandatory)bPreferenceUsed=true;
    }
}
void UHouseLife::Fall()
{
    auto* Item=Falling.Get();
    if(!Item||Item->Holder||Item->MissionPart||!Item->Body->IsSimulatingPhysics())return;
    const FVector Drop=Item->GetActorLocation(),Delta=Alert.Focus-Drop;
    if(Drop.Z<1000.||Delta.Size2D()>3250.||Delta.Size2D()<1000.)return;
    // A short lateral jolt. Chaos resolves friction, rolling and contact with
    // other props before gravity takes over. A player may catch or block it.
    const double Travel=FMath::Max(110.,Delta.Size2D()-1190.);
    const double Speed=FMath::Sqrt(520.*520.+2.*Travel*775.)+.18*Travel;
    Cue(9,Drop);
    Item->Body->AddImpulse(Delta.GetSafeNormal2D()*Speed+FVector(0,0,64),NAME_None,true);
    Item->Body->AddAngularImpulseInDegrees(FVector(117,57,24),NAME_None,true);
    Item->ForceNetUpdate();
    Cue(6,Drop);
    UE_LOG(LogTemp,Display,TEXT("TD home falling %s from %s"),*Item->Model,*Drop.ToString());
}
bool UHouseLife::Sheltered(const FVector& P) const
{
    if(ATinyState::AtBase(P)||UPopSet::ShelterAt(P))return true;
    const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
    if(GetWorld()->LineTraceTestByObjectType(P,P+FVector(0,0,2100),Solid))return true;
    if(Props.Num()&&Props[0]&&P.Z<1220&&FVector::DistSquared2D(P,Props[0]->GetComponentLocation())<530.*530.)return true;
    return false;
}
void UHouseLife::Physics(float Dt,double T)
{
    if(!Active(EHouseEvent::Wind)||T<NextWind)return;
    const double Step=FMath::Clamp(T-NextWind+.045,.01,.085);
    NextWind=T+.045;
    const FVector Source=Fan()+FVector(0,0,1050);
    const FVector Flow=Gust();
    auto Wind=[&](const FVector& P)
    {
        const FVector Offset=P-Source;
        const double Range=Offset.Size();
        if(Range<480||Range>13600||P.Z>3150||ATinyState::AtBase(P))return 0.;
        const double Cone=FVector::DotProduct(Flow,Offset.GetSafeNormal2D());
        if(Cone<.78||GetWorld()->LineTraceTestByObjectType(Source,P,FCollisionObjectQueryParams(ECC_WorldStatic)))return 0.;
        for(int I=0;I<Blocks.Num();++I)
            if(Blocks[I]&&Blocks[I]->GetCollisionEnabled()!=ECollisionEnabled::NoCollision&&
                !Blocks[I]->Bounds.GetBox().IsInsideOrOn(Source)&& // Ignore the housing around the emitter.
                FMath::LineBoxIntersection(Blocks[I]->Bounds.GetBox(),Source,P,Offset))return 0.;
        return (1.-Range/16100.)*FMath::Min(1.,(Cone-.78)*7.)*(.89+.18*FMath::Sin(T*3.7))*Alert.Strength;
    };
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(!It->CanAct()||It->bIsCrouched||It->Casualty)continue;
        const double Strength=Wind(It->GetActorLocation());
        if(Strength<=0||Sheltered(It->GetActorLocation()))continue;
        auto* Movement=It->GetCharacterMovement();
        const double Force=It->bGliding?1350.:(Movement->IsFalling()?640.:4600.);
        if(FVector::DotProduct(Flow,Movement->Velocity)<530.)Movement->AddImpulse(Flow*(Strength*Force*Step),true);
        It->WindEffort(float(Step*Strength*4.));
    }
    for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
    {
        if(It->Mass>4.2f||It->Holder||!It->Body->IsSimulatingPhysics())continue;
        const double W=Wind(It->GetActorLocation());
        if(W>0.&&It->Body->GetPhysicsLinearVelocity().Size2D()<690.)
            It->Body->AddImpulse((Flow+FVector(0,0,.17))*(W*Step*1850./FMath::Max(.8f,It->Mass)),NAME_None,true);
    }
}
void UHouseLife::Advance(float Dt)
{
    if(!bEnabled)return;
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State)return;
    const double T=Now();
    if(GetOwner()->HasAuthority())
    {
        if(bInMenu||State->bLobby)
        {
            if(Cat.Pose==255)
            {
                Cat.From=Cat.To=FVector(-1520,-2460,33);
                SetCat(3,Cat.To,9999.f,-148.f);
            }
        }
        else if(State->DeliveredMask==7)
        {
            if(Pinned)ReleaseHold(T);
            if(Suspicion.Num()||Watched){Suspicion.Reset();Watched=nullptr;CatFocus.Reset();Sync();}
            if(Alert.Kind!=EHouseEvent::Quiet||Present())
            {
                StopMeal();
                Alert=FHomeAlert();OwnerTrip=FHomeTrip();
                Visits.Reset();DishStop=0;DishEmpty=false;
                Sync();
            }
        }
        else
        {
            if(CurrentRound!=State->Round)ResetRound(State,T);
            else if(CurrentLeg!=State->Leg)PlanWindow(State,T);
            Direct(State,T);
            Observe(T);
            if(!bForced&&(bStageRoutine||!HuntResident(T)))Resident(T);
            if(!bForced||Alert.Kind!=EHouseEvent::Quiet)Schedule(State,T);
            if(!bForced)Animal(T);
            Physics(Dt,T);
        }
    }
    Visuals(Dt,T);
#if !UE_BUILD_SHIPPING
    static const bool TestCook=FParse::Param(FCommandLine::Get(),TEXT("TDKitchenCook"));
    static const bool TestTransit=FParse::Param(FCommandLine::Get(),TEXT("TDKitchenTransit"));
    if(GetOwner()->HasAuthority()&&!bInMenu&&State->Round)
    {
        if(TestCook)CheckMeal(T);
        else if(TestTransit)CheckTransit(T);
    }
#endif
}

bool UHouseLife::Disturbance() const
{
    return Pinned||HumanThreat||AnimalThreat||Cat.Pose==5||Cat.Pose==6||Active(EHouseEvent::Wind)||Active(EHouseEvent::Falling);
}

FString UHouseLife::Warning(const FVector& P,bool English,bool& Urgent) const
{
    Urgent=false;
    auto L=[&](const TCHAR* RU,const TCHAR* EN){return FString(English?EN:RU);};
    if(InHand())return L(TEXT("Товарищ в руке жильца"),TEXT("Resident caught a teammate"));
    if(Alert.Kind==EHouseEvent::Falling&&FVector::Dist2D(P,Alert.Focus)<2950.)
    {Urgent=true;return L(TEXT("Берегись сверху"),TEXT("Look up"));}
    if(Active(EHouseEvent::Wind)&&FVector::Dist2D(P,Fan())<11000&&!Sheltered(P))return L(TEXT("Шквал   ·   Присядьте  {0}"),TEXT("Wind   ·   Crouch  {0}"));
    if(Active(EHouseEvent::Blackout))return L(TEXT("{1}    Фонарик"),TEXT("{1}    Flashlight"));


    return FString();
}
