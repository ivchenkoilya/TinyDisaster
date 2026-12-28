#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyMode.h"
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
    bForced=FParse::Param(Cmd,TEXT("TDHouse"));
#endif
    SetupRoom();
}
void UHouseLife::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHouseLife,OwnerTrip);
    DOREPLIFETIME(UHouseLife,Cat);
    DOREPLIFETIME(UHouseLife,Alert);
    DOREPLIFETIME(UHouseLife,Pinned);
    DOREPLIFETIME(UHouseLife,Escapes);
    DOREPLIFETIME(UHouseLife,Moved);
    DOREPLIFETIME(UHouseLife,DoorUntil);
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
    return (Alert.Kind==EHouseEvent::Quiet||Alert.Kind==EHouseEvent::Cleaning)&&!Pinned;
}
FVector UHouseLife::Fan(){return {-9300,4250,0};}
FVector UHouseLife::Gust(){return FVector(.79,-.613,0).GetSafeNormal();}
void UHouseLife::ResetRound(ATinyState* State,double T)
{
    if(Pinned)FreeCat(T);
    CurrentRound=State->Round;
    OwnerTrip=FHomeTrip();
    Alert=FHomeAlert();
    DoorUntil=0.;
    Visits.Reset();
    Protection.Reset();
    StepGrace.Reset();
    Prey.Reset();
    NoiseUntil=NextSense=NextWind=0;
    bLure=false;
    Moved=0;
    ReturnFurniture=0;
    SafeUntil=T+5.;
    NextVisit=T+FMath::FRandRange(3.5f,8.5f);
    NextEvent=T+FMath::FRandRange(14.f,23.f);
    FVector Nest(-7150,-1850,0);
    if(State->Mission==5)
    {
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            if(It->MissionPart){Nest=It->GetActorLocation()+FVector(-1390,550,0);Nest.Z=0;break;}
    }
    Cat=FHomeTrip();
    Cat.From=Cat.To=Nest;
    SetCat(2,Nest,FMath::FRandRange(7.f,12.f),-16.f);
    if(State->Mission==6)NextVisit=T+.7;
    if(State->Mission>=7||State->Mission==5)NextEvent=T+2.;
    Sync();
}
bool UHouseLife::Announce(EHouseEvent Kind,float Delay,float Length)
{
    if(!GetOwner()->HasAuthority()||Alert.Kind!=EHouseEvent::Quiet||Pinned||Prey.IsValid())return false;
    if(Kind!=EHouseEvent::Cleaning&&Robot()->Phase!=EDisasterPhase::Docked)return false;
    Alert.Kind=Kind;
    Alert.Start=Now()+Delay;
    Alert.End=Alert.Start+Length;
    Alert.Strength=FMath::FRandRange(.84f,1.12f);
    bActivated=false;
    if(Kind==EHouseEvent::Cleaning)Robot()->StartWarning(Delay);
    if(Kind==EHouseEvent::Falling)
    {
        // Reuse a non-contract object, never a duplicate. The landing lane is clear of the base.
        Alert.Focus=FMath::RandBool()?FVector(-2210,15,33):FVector(-16360,3070,0);
        Falling.Reset();
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            if(!It->MissionPart&&!It->Holder&&It->Mass<=5&&It->Body->IsSimulatingPhysics()&&
                !ATinyState::AtBase(It->GetActorLocation())&&It->GetActorLocation().Z<300.&&
                (It->Model==TEXT("Dice")||It->Model==TEXT("Cork")||It->Model==TEXT("Eraser")))
            {Falling=*It;break;}
        if(!Falling.IsValid()){Alert=FHomeAlert();NextEvent=Now()+8.;return false;}
        Cue(4,Alert.Focus);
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
            NextEvent=T+(State->Mission>=7?9.:FMath::FRandRange(14.f,27.f));
            Sync();
        }
        return;
    }
    if(T<NextEvent||Pinned||Prey.IsValid()||Robot()->Phase!=EDisasterPhase::Docked||State->Mission==4)return;
    EHouseEvent Mode=EHouseEvent(FMath::RandRange(1,5));
    switch(State->Mission)
    {
    case 5:Mode=EHouseEvent::Alert;break;
    case 7:Mode=EHouseEvent::Cleaning;break;
    case 8:Mode=EHouseEvent::Wind;break;
    case 9:Mode=EHouseEvent::Blackout;break;
    }
    const float Durations[]={0,30,6,54,25,29};
    Announce(Mode,Mode==EHouseEvent::Falling?3.5f:4.f,Durations[int(Mode)]);
}
void UHouseLife::Fall()
{
    auto* Item=Falling.Get();
    if(!Item||Item->Holder||Item->MissionPart)return;
    const bool Table=Alert.Focus.X>-6000.;
    const FVector Drop=Table?FVector(-816,-440,1460):FVector(-16420,4400,2970);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(TDFalling),false,Item);
    if(GetWorld()->OverlapBlockingTestByChannel(Drop,FQuat::Identity,ECC_PhysicsBody,FCollisionShape::MakeSphere(56),Q))return;
    Item->SetActorLocation(Drop,false,nullptr,ETeleportType::TeleportPhysics);
    Item->Body->SetPhysicsLinearVelocity(Table?FVector(-846,271,0):FVector(45,-645,0));
    Item->Body->SetPhysicsAngularVelocityInDegrees(FVector(141,73,42));
    Item->ForceNetUpdate();
    Cue(6,Drop);
    UE_LOG(LogTemp,Display,TEXT("TD home falling %s from %s"),*Item->Model,*Drop.ToString());
}
bool UHouseLife::Sheltered(const FVector& P) const
{
    if(ATinyState::AtBase(P))return true;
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
            if(Pinned)FreeCat(T);
            if(Alert.Kind!=EHouseEvent::Quiet||Present()){Alert=FHomeAlert();OwnerTrip=FHomeTrip();Sync();}
        }
        else
        {
            if(CurrentRound!=State->Round)ResetRound(State,T);
            if(!bForced)Resident(T);
            if(!bForced||Alert.Kind!=EHouseEvent::Quiet)Schedule(State,T);
            if(!bForced||Pinned)Animal(T);
            Physics(Dt,T);
        }
    }
    Visuals(Dt,T);
}

FString UHouseLife::Warning(const FVector& P,bool English,bool& Urgent) const
{
    Urgent=false;
    const double T=Now();
    const bool NearCat=Cat.Pose!=255&&FVector::Dist2D(P,Cat.Point(T))<5800.;
    auto L=[&](const TCHAR* RU,const TCHAR* EN){return FString(English?EN:RU);};
    if(Pinned)return L(TEXT("Кот поймал игрока"),TEXT("Teammate pinned"));
    if(NearCat&&(Cat.Pose==4||Cat.Pose==5||Cat.Pose==6))
    {
        Urgent=Cat.Pose!=4;
        return L(TEXT("Кот заметил движение   ·   Ctrl"),TEXT("Cat watching   ·   Ctrl"));
    }
    if(Alert.Kind!=EHouseEvent::Quiet&&T<Alert.Start&&Alert.Kind!=EHouseEvent::Cleaning)
    {
        const TCHAR* RU[]={TEXT(""),TEXT("Вентилятор"),TEXT("Падение предмета"),TEXT("Уборка"),TEXT("Кот настороже"),TEXT("Свет погаснет")};
        const TCHAR* EN[]={TEXT(""),TEXT("Fan starting"),TEXT("Falling object"),TEXT("Cleaning"),TEXT("Cat alert"),TEXT("Lights out")};
        Urgent=true;
        return FString::Printf(TEXT("%s   ·   %d"),English?EN[int(Alert.Kind)]:RU[int(Alert.Kind)],int32(FMath::CeilToInt(Alert.Start-T)));
    }
    if(DoorUntil>T&&!Present())return L(TEXT("Открывается дверь"),TEXT("Door opening"));
    if(Present()&&(OwnerTrip.Pose==1||OwnerTrip.Pose==9))
    {
        const FVector Delta=OwnerTrip.Point(T)-P;
        if(Delta.Size2D()<6800.)
        {
            Urgent=Delta.Size2D()<3200.;
            return L(TEXT("Шаги рядом   ·   В укрытие"),TEXT("Footsteps   ·   Take cover"));
        }
    }
    if(Active(EHouseEvent::Falling)&&FVector::Dist2D(P,Alert.Focus)<2550.)
    {Urgent=true;return L(TEXT("Берегитесь сверху"),TEXT("Look out above"));}
    if(Active(EHouseEvent::Wind))return L(TEXT("Шквал   ·   Присядьте  Ctrl"),TEXT("Wind   ·   Crouch  Ctrl"));
    if(Active(EHouseEvent::Blackout))return L(TEXT("Темнота   ·   Фонарик"),TEXT("Blackout   ·   Use flashlight"));
    if(Active(EHouseEvent::Alert)&&NearCat)return L(TEXT("Кот рядом   ·   Бросьте вещь"),TEXT("Cat nearby   ·   Throw an item"));
    if(Present()&&GetWorld()->GetGameState<ATinyState>()->Mission==6)return L(TEXT("Хозяин дома"),TEXT("Owner at home"));
    return FString();
}
