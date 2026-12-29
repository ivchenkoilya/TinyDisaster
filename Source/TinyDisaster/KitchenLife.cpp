#include "KitchenLife.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

namespace Galley
{
    using D=EKitchenDevice;
    using E=EKitchenEvent;
    using S=EKitchenSound;
    constexpr int Count=int(D::Count);
    // The first three low releases are accessible from the toe space.
    const FVector Pads[]={{-48595,-9810,175},{-45590,-9880,235},{-45860,-9880,232},
        {-43600,-11100,3550},{-40700,-10140,3260},{-38700,-10240,3450},
        {-35700,-10296,3508},{-34695,-3730,192},{-41300,-9840,2820}};
    const FVector Hinge[]={{-51260,-9900,0},{-47000,-9970,2735},{-48100,-9980,0}};
    const FVector Ends[]={{2460,200,3760},{0,220,65},{1810,220,1900}};
    FRotator Angle(int I,float A){return FRotator(0,(I==0?92.:98.)*A,0);}
    FVector Grip(int I,float A)
    {
        return Hinge[I]+(I==1?Ends[I]+FVector(0,1200.*A,0):Angle(I,A).RotateVector(Ends[I]));
    }
    const FVector Cooker(-41200,-10680,3320),Spout(-39332,-10680,3935),Impact(-40450,-1670,0);
    const FVector Sources[]={{-40100,-3250,0},{-44300,-8500,0},{-39600,-8800,0},{-47600,-5900,0}};
    const FVector Basins[]={{2350,2320,115},{3450,3440,202},{2760,2430,158},{2710,2200,139}};
    constexpr double Fill=10.,Recede=34.,Dry=49.;
    float Duration(int I){return I==1?.70f:I<3?.95f:.18f;}
}
UKitchenLife::UKitchenLife()
{
    SetIsReplicatedByDefault(true);
    Controls.SetNum(Galley::Count);
    Controls[int(EKitchenDevice::Lamp)].Enabled=true;
}
UKitchenLife* UKitchenLife::Find(const UWorld* World)
{
    auto* D=ADisasterManager::Find(World);
    return D?D->Kitchen.Get():nullptr;
}
void UKitchenLife::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UKitchenLife,Incident);
    DOREPLIFETIME(UKitchenLife,Controls);
    DOREPLIFETIME(UKitchenLife,Residual);
    DOREPLIFETIME(UKitchenLife,Dropped);
    DOREPLIFETIME(UKitchenLife,Chill);
}
void UKitchenLife::BeginPlay()
{
    Super::BeginPlay();
    Build();
#if !UE_BUILD_SHIPPING
    bForceCook=FParse::Param(FCommandLine::Get(),TEXT("TDKitchenCook"));
#endif
}
double UKitchenLife::Now() const
{
    return CastChecked<ADisasterManager>(GetOwner())->Life->Now();
}
bool UKitchenLife::Inside(const FVector& P)
{
    return P.X< -34200&&P.X> -51610&&P.Y<1210&&P.Y> -12410&&P.Z<9370&&P.Z> -10;
}
bool UKitchenLife::Powered() const
{
    return !CastChecked<ADisasterManager>(GetOwner())->Life->Active(EHouseEvent::Blackout);
}
bool UKitchenLife::On(EKitchenDevice Device) const
{
    return Controls.IsValidIndex(int(Device))&&Controls[int(Device)].Enabled;
}
float UKitchenLife::Motion(EKitchenDevice Device) const
{
    if(!Controls.IsValidIndex(int(Device)))return 0;
    const auto& C=Controls[int(Device)];
    return FMath::Lerp(C.From,C.Enabled?1.f:0.f,FMath::SmoothStep(0.f,Galley::Duration(int(Device)),float(Now()-C.Changed)));
}
float UKitchenLife::Heat() const
{
    const auto& C=Controls[int(EKitchenDevice::Stove)];
    const float Age=FMath::Max(0.f,float(Now()-C.Changed));
    return FMath::Clamp(Residual+(C.Enabled?Age/9.f:-Age/17.f),0.f,1.f);
}
void UKitchenLife::Set(EKitchenDevice Device,bool Enabled)
{
    using namespace Galley;
    if(!GetOwner()->HasAuthority()||!Controls.IsValidIndex(int(Device))||Enabled==On(Device))return;
    if(Enabled&&Device>=D::Stove&&!Powered())return;
    if(Device==D::Stove)Residual=Heat();
    auto& C=Controls[int(Device)];
    C.From=Motion(Device);
    C.Changed=Now();
    C.Enabled=Enabled;
    Cue(Device==D::Fridge?S::Seal:Device<D::Tap?S::Slide:S::Switch,Key(Device));
    if(Device==D::Tap&&Enabled)Cue(S::Pour,Key(Device));
    GetOwner()->ForceNetUpdate();
}
FVector UKitchenLife::Key(EKitchenDevice Device) const
{
    return int(Device)<3?Galley::Grip(int(Device),Motion(Device)):Galley::Pads[int(Device)];
}
bool UKitchenLife::Obstructed(EKitchenDevice Device,float A,float B) const
{
    using namespace Galley;
    const int I=int(Device);
    if(I>=3)return false;
    // Look one frame ahead along the arc. Stop before a closing gasket can pinch a pawn.
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        const FVector P=It->GetActorLocation()-Hinge[I];
        if(I==1)
        {
            if(FMath::Abs(P.X)<1245&&FMath::Abs(P.Z)<370&&
               FMath::Abs(P.Y-1200*B)<128&&FMath::Abs(P.Y-1200*B)<FMath::Abs(P.Y-1200*A))return true;
            continue;
        }
        if(P.Z<(I==0?175.:387.)||P.Z>(I==0?6860.:2510.))continue;
        const FVector Local=Angle(I,B).UnrotateVector(P);
        if(Local.X> -50&&Local.X<(I==0?2700.:2350.)&&FMath::Abs(Local.Y)<(I==0?193.:124.)&&
           FMath::Abs(Local.Y)<FMath::Abs(Angle(I,A).UnrotateVector(P).Y))return true;
    }
    return false;
}
EKitchenDevice UKitchenLife::Focus(const ATinyCharacter* Hero) const
{
    using namespace Galley;
    if(!Hero||Hero->Carry||!Hero->CanAct()||!Inside(Hero->GetActorLocation()))return D::Count;
    const FVector Eye=Hero->GetPawnViewLocation(),Aim=Hero->GetBaseAimRotation().Vector();
    D Target=D::Count;
    double Score=.55;
    auto Test=[&](D Device,FVector P)
    {
        const FVector Delta=P-Eye;
        const double L=Delta.Size();
        if(L>337.||L<1.)return;
        const double Dot=Aim.Dot(Delta/L)-.00035*L;
        if(Dot<=Score)return;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(KitchenUse),true,Hero);
        if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,P,ECC_Visibility,Query)&&
           (P-Hit.ImpactPoint).Size()>52.&&(!Devices.IsValidIndex(int(Device))||Hit.GetComponent()!=Devices[int(Device)]))return;
        Score=Dot;Target=Device;
    };
    for(int I=0;I<Count;++I)
    {
        const D Device=D(I);
        if((IsCooking()&&I<6&&!(I==0&&!On(D::Fridge)&&Cold(Eye)))||(I>=4&&!Powered()))continue;
        Test(Device,Key(Device));
        if(I<3)Test(Device,Pads[I]);
    }
    // The inner gasket can always be pushed from any shelf.
    if(!On(D::Fridge)&&Cold(Eye)&&Eye.Y> -10325&&Aim.Y>.3)return D::Fridge;
    if(!On(D::Cabinet)&&Eye.X> -48100&&Eye.X< -45800&&Eye.Y< -10025&&Eye.Y> -10350&&Eye.Z>500&&Eye.Z<2390&&Aim.Y>.3)return D::Cabinet;
    return Target;
}
bool UKitchenLife::Use(ATinyCharacter* Hero)
{
    const auto Device=Focus(Hero);
    if(!GetOwner()->HasAuthority()||Device==EKitchenDevice::Count)return false;
    if(Now()-Controls[int(Device)].Changed>FMath::Max(.46f,Galley::Duration(int(Device))))
        Set(Device,!On(Device));
    return true;
}
FString UKitchenLife::Prompt(const ATinyCharacter* Hero,bool English) const
{
    const auto D=Focus(Hero);
    if(D==EKitchenDevice::Count)return {};
    static const TCHAR* En[]={TEXT("Fridge"),TEXT("Cutlery drawer"),TEXT("Cupboard"),TEXT("Tap"),TEXT("Hob"),TEXT("Kettle"),TEXT("Microwave"),TEXT("Pendant lights"),TEXT("Oven")};
    static const TCHAR* Ru[]={TEXT("Холодильник"),TEXT("Ящик для приборов"),TEXT("Шкаф"),TEXT("Кран"),TEXT("Плита"),TEXT("Чайник"),TEXT("Микроволновка"),TEXT("Свет над столом"),TEXT("Духовка")};
    const bool Door=int(D)<3;
    const TCHAR* Action=English?(Door?(On(D)?TEXT("Close"):TEXT("Open")):(On(D)?TEXT("Off"):TEXT("On"))):
        (Door?(On(D)?TEXT("Закрыть"):TEXT("Открыть")):(On(D)?TEXT("Выключить"):TEXT("Включить")));
    return FString(English?En[int(D)]:Ru[int(D)])+TEXT("   ·   ")+Action;
}
void UKitchenLife::Begin(EKitchenEvent Type,uint8 Source)
{
    using namespace Galley;
    if(!GetOwner()->HasAuthority())return;
    Incident.Kind=Type;
    Incident.Source=Source%4;
    Incident.Start=Now();
    LastWave=-100;
    switch(Type)
    {
    case E::Flood:
        if(Incident.Source==1)Set(D::Tap,true);
        Cue(Incident.Source==2?S::Splash:S::Dish,Sources[Incident.Source]);break;
    case E::Cooking:break;
    case E::Hot:Set(D::Stove,true);break;
    case E::Steam:Set(D::Kettle,true);break;
    case E::Cold:Set(D::Fridge,true);break;
    case E::Dishes:Dropped=Now();bHitFloor=false;Cue(S::Dish,Impact+FVector(0,0,2700));break;
    default:break;
    }
    NextEvent=Now()+FMath::FRandRange(100.f,174.f)/CastChecked<ADisasterManager>(GetOwner())->Life->Pace();
    GetOwner()->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD kitchen incident=%d source=%d"),int(Type),Incident.Source);
}
void UKitchenLife::FinishCooking()
{
    if(IsCooking()&&GetOwner()->HasAuthority())
    {
        Set(EKitchenDevice::Stove,false);
        Set(EKitchenDevice::Tap,false);
        MealRest=Now()+44.;
        Begin(EKitchenEvent::Calm);
    }
}
void UKitchenLife::Schedule(ATinyState* State,double T)
{
    using namespace Galley;
    auto* Manager=CastChecked<ADisasterManager>(GetOwner());
    auto* Life=Manager->Life.Get();
    if(Round!=State->Round)
    {
        Round=State->Round;
        MealRest=0.;
        Incident={};Dropped=-1000.;ColdTime.Reset();Residual=0;
        for(auto& Entry:Controls)Entry=FKitchenControl();
        Controls[int(D::Lamp)].Enabled=Life->Night()<.5f;
        for(uint8& Value:Chill)Value=0;
        NextEvent=T+FMath::FRandRange(69.f,109.f)/Life->Pace();
        if(bForceCook)Begin(E::Cooking);
    }
    for(int I=0;I<3;++I)
    {
        const auto& Switch=Controls[I];
        if(T-Switch.Changed>=Duration(I))continue;
        const float A=Motion(D(I));
        if(Obstructed(D(I),A,FMath::Clamp(A+(Switch.Enabled?.03f:-.03f),0.f,1.f)))Set(D(I),!Switch.Enabled);
    }
    const auto Age=[&](D Device){return T-Controls[int(Device)].Changed;};
    for(auto Device:{D::Stove,D::Kettle,D::Microwave,D::Oven})
        if(On(Device)&&!Powered())Set(Device,false);
    if(On(D::Stove)&&!IsCooking()&&Age(D::Stove)>42.)Set(D::Stove,false);
    if(On(D::Kettle)&&Age(D::Kettle)>15.)Set(D::Kettle,false);
    if(On(D::Microwave)&&Age(D::Microwave)>19.)Set(D::Microwave,false);
    if(On(D::Oven)&&Age(D::Oven)>49.)Set(D::Oven,false);
    if(On(D::Tap)&&Age(D::Tap)>25.)Set(D::Tap,false);
    const double Elapsed=T-Incident.Start;
    if(Incident.Kind==E::Flood&&Elapsed>=3.&&LastWave<Incident.Start)
    {LastWave=T;Cue(S::Surge,Sources[Incident.Source]);}
    if(Incident.Kind==E::Cold&&Elapsed>30.)Set(D::Fridge,false);
    if(Incident.Kind!=E::Calm&&Incident.Kind!=E::Cooking&&
       Elapsed>(Incident.Kind==E::Flood?Dry:Incident.Kind==E::Hot?59.:Incident.Kind==E::Cold?31.:20.))
        Begin(E::Calm);
    if(Incident.Kind!=E::Calm)return;
    bool Here=false;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
        if(It->GetController()&&Inside(It->GetActorLocation())){Here=true;break;}
    if(State->Mission==ATinyState::MealWatch&&T>=MealRest&&Here&&Powered()&&!Life->Present()&&Manager->Phase==EDisasterPhase::Docked)
    {Begin(E::Cooking);return;}
    if(State->Route==ATinyState::FloodRescue&&State->Mission==ATinyState::SearchParty&&!State->Fitted&&Here)
    {Begin(E::Flood,1);return;}
    if(On(D::Tap)&&Age(D::Tap)>12.){Begin(E::Flood,1);return;}
    if(!Here||T<NextEvent||T<Life->QuietUntil||!Life->MayEscalate()||Life->Disturbance()||Life->Present()||!Powered()||
       Life->Alert.Kind!=EHouseEvent::Quiet||Manager->Phase!=EDisasterPhase::Docked)return;
    Life->QuietUntil=FMath::Max(Life->QuietUntil,T+52.);
    const E Choices[]={E::Flood,E::Cooking,E::Dishes,E::Hot,E::Cold,E::Steam,E::Flood};
    LastSource=(LastSource+FMath::RandRange(1,3))%4;
    Begin(Choices[FMath::RandHelper(UE_ARRAY_COUNT(Choices))],LastSource);
}
void UKitchenLife::Advance(float Dt)
{
    auto* State=GetWorld()->GetGameState<ATinyState>();
    const double T=Now();
    if(!State||State->bLobby||State->Round==0||State->DeliveredMask==7)return;
    if(GetOwner()->HasAuthority())
    {
        Schedule(State,T);
        Simulate(Dt,T);
    }
    Animate(T);
}

void UKitchenLife::FloodShape(double T,FVector& Center,FVector& Radius) const
{
    using namespace Galley;
    Center=Sources[Incident.Source];
    Radius=FVector::ZeroVector;
    if(Incident.Kind!=E::Flood)return;
    const float Time=float(T-Incident.Start);
    const double Incoming=FMath::SmoothStep(2.f,float(Fill),Time);
    const double Outgoing=1.-FMath::SmoothStep(float(Recede),float(Dry),Time);
    const double Level=Incoming*Outgoing;
    const double Front=FMath::Sqrt(Level);
    Radius=Basins[Incident.Source]*FVector(Front,Front,Level);
    // Source-to-basin shift is inside the final ellipse. Water never extends beyond the tiled floor.
    static const FVector Offset[]={{-830,345,0},{0,-1350,0},{-70,-1250,0},{1190,850,0}};
    Center+=Offset[Incident.Source]*(1.-Incoming);
    Center.Z=Radius.Z;
}
bool UKitchenLife::IsFlooded() const
{
    FVector C,R;FloodShape(Now(),C,R);
    return R.Z>15.;
}
float UKitchenLife::Water(const FVector& P,FVector& Current) const
{
    FVector C,R;
    Current=FVector::ZeroVector;
    if(!Inside(P))return 0.f;
    const double T=Now();
    FloodShape(T,C,R);
    if(R.Z<3.||P.Z>R.Z+30.)return 0.f;
    const FVector Delta=P-C;
    const double Q=FMath::Square(Delta.X/R.X)+FMath::Square(Delta.Y/R.Y);
    if(Q>=1.)return 0.f;
    const double Depth=R.Z*(1.-FMath::Square(FMath::Max(0.,(FMath::Sqrt(Q)-.90)*10.)));
    if(P.Z>Depth+30.||Depth<2.)return 0.f;
    const double Age=T-Incident.Start;
    const double Wave=.8+.2*FMath::Cos(Age*2.16+Delta.X*.002);
    const FVector JetDir=(FVector(0,1,0)*.75+Delta.GetSafeNormal2D()*.69+
        FVector(FMath::Sin(Age*.8+Delta.Y*.00085)*.27,0,0)).GetSafeNormal();
    Current=(Age>Galley::Recede?-JetDir*.21:JetDir)*Wave*
        FMath::Min(1.,Depth/88.)*((Age<13.?870.:575.)*(1.-Q*.56));
    return float(Depth);
}
bool UKitchenLife::Cold(const FVector& P) const
{
    return Powered()&&P.X< -48630&&P.X> -51160&&P.Y< -9990&&P.Y> -12240&&P.Z>=480&&P.Z<6575;
}
bool UKitchenLife::Hot(const FVector& P) const
{
    return (Heat()>.37f&&P.Z>3235&&P.Z<3670&&FVector::Dist2D(P,Galley::Cooker)<552.)||
        (On(EKitchenDevice::Oven)&&Now()-Controls[int(EKitchenDevice::Oven)].Changed>6.&&
         FMath::Abs(P.X+41300)<1260&&FMath::Abs(P.Y+9850)<225&&P.Z>500.&&P.Z<3060.);
}
bool UKitchenLife::Venting(const FVector& P) const
{
    const double Age=Now()-Controls[int(EKitchenDevice::Kettle)].Changed;
    const FVector Delta=P-Galley::Spout;
    return On(EKitchenDevice::Kettle)&&Age>=9.&&Delta.Z> -125.&&Delta.Z<1230.&&
        Delta.Size2D()<275.+Delta.Z*.19;
}
FString UKitchenLife::Exposure(const ATinyCharacter* Hero,bool English) const
{
    const FVector P=Hero->GetActorLocation();
    if(Hero->Seat<4&&Chill[Hero->Seat]>85&&Cold(P))
        return English?TEXT("Freezing  ·  Leave the fridge"):TEXT("Переохлаждение  ·  Выходите из холодильника");
    if(Hot(P)||Venting(P))return English?TEXT("Scalding heat"):TEXT("Ожог");
    FVector Flow;
    if(Water(P-FVector(0,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),Flow)>76&&
        !Hero->Pack->Afloat()&&Flow.Size2D()>180.)
        return English?TEXT("Strong current  ·  Climb out"):TEXT("Сильное течение  ·  Выбирайтесь выше");
    return {};
}
void UKitchenLife::Simulate(float Dt,double T)
{
    using namespace Galley;
    const bool Strike=Dropped>0&&!bHitFloor&&T-Dropped>=4.4;
    if(Strike){bHitFloor=true;Cue(S::Crash,Impact);}
    const bool Pulse=T>=NextHarm;
    if(Pulse)NextHarm=T+.8;
    const bool Wet=IsFlooded();
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        ATinyCharacter* H=*It;
        if(H->Seat>=4||H->Carrier||H->IsDead()||!H->GetController())continue;
        const FVector P=H->GetActorLocation();
        if(!Inside(P))
        {
            ColdTime.Remove(H);
            Chill[H->Seat]=0;
            continue;
        }
        auto* Move=H->GetCharacterMovement();
        if(Strike&&P.Z<440&&FVector::Dist2D(P,Impact)<577.)
            H->Harm(36.f,(P-Impact).GetSafeNormal2D()*487.+FVector(0,0,300));
        const bool Freezing=Cold(P),Burn=Hot(P),Vapor=Venting(P);
        const float Scale=H->Pack->Insulation();
        float& ExposureTime=ColdTime.FindOrAdd(H);
        ExposureTime=FMath::Clamp(ExposureTime+Dt*(Freezing?Scale:-3.f),0.f,14.f);
        Chill[H->Seat]=uint8(ExposureTime*18);
        if(Burn||Vapor||Freezing)H->Pack->Scorch(Dt);
        if(Pulse&&(Burn||Vapor||(Freezing&&ExposureTime>11.f)))
            H->Harm((Vapor?16.f:Burn?12.f:8.f)*Scale);
        if(Vapor&&!H->Climb->IsClimbing())Move->AddImpulse(FVector(-850,105,1960)*Dt,true);
        if(!Wet||H->Climb->IsClimbing()||Move->MovementMode==MOVE_None)continue;
        const double Base=P.Z-H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        FVector Flow;
        const float Surface=Water({P.X,P.Y,Base},Flow);
        if(Surface<=0)continue;
        const FVector V=H->Pack->ApplyWater(Surface,Flow,Dt);
        const bool Hull=H->Pack->Afloat();
        const double Lift=Surface-Base+(Hull?6.:-64.);
        // Spring and critical damping. Leave the capsule free to jump above the crest.
        if(Lift> -35.&&Move->Velocity.Z<390.)
        {
            if(Move->IsMovingOnGround()&&Lift>7.)Move->SetMovementMode(MOVE_Falling);
            const double Force=FMath::Clamp(980.+Lift*141.-Move->Velocity.Z*23.5,-1600.,3700.);
            Move->AddImpulse(FVector(0,0,Force*Dt),true);
        }
        const double Factor=H->bIsCrouched&&!Hull?.42:1.;
        const FVector Correction=V*Factor-FVector(Move->Velocity.X,Move->Velocity.Y,0)*.59;
        Move->AddImpulse(Correction*FMath::Min(1.,Dt*4.),true);
        if(!Hull&&Surface>98&&Base<Surface-40.)
        {
            H->WindEffort(10.f*Dt);
            if(Pulse)H->Harm(H->Stamina<15.f?9.f:3.f);
        }
    }
    if(!Wet||T<NextDrift)return;
    NextDrift=T+.05;
    for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
    {
        auto* Body=It->Body.Get();
        if(It->Holder||It->Mass>8.f||!Body||!Body->IsSimulatingPhysics())continue;
        const FVector Point=Body->GetComponentLocation();
        if(!Inside(Point))continue;
        FVector Flow;
        const double Z=Water(Point-FVector(0,0,Body->Bounds.BoxExtent.Z),Flow);
        if(Z<=0.)continue;
        const FVector Velocity=Body->GetPhysicsLinearVelocity();
        Flow.Z=FMath::Clamp((Z-Point.Z)*7.,-275.,430.);
        const FVector Next=FMath::Lerp(Velocity,Flow,.37)+FVector(0,0,49.);
        Body->SetPhysicsLinearVelocity(Next.GetClampedToMaxSize(1050.));
    }
}

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

void UKitchenLife::Build()
{
    using namespace Galley;
    const bool Render=GetNetMode()!=NM_DedicatedServer;
    auto Add=[&](USceneComponent* C,FVector P,FRotator R=FRotator::ZeroRotator)
    {
        C->SetupAttachment(GetOwner()->GetRootComponent());
        C->SetAbsolute(true,true,true);
        C->SetWorldLocationAndRotation(P,R);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    int Serial=0;
    auto Mesh=[&](const TCHAR* Model,FVector P,bool Solid=true,bool Fixed=false)
    {
        const FName Name(*FString::Printf(TEXT("Kitchen_%02d_%s"),Serial++,Model));
        auto* Part=NewObject<UStaticMeshComponent>(GetOwner(),Name);
        Part->SetNetAddressable();
        const FString Path=FString::Printf(TEXT("/Game/Kitchen/SM_%s.SM_%s"),Model,Model);
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        Part->SetGenerateOverlapEvents(false);
        if(Solid)
        {
            Part->SetCollisionProfileName(Fixed?TEXT("BlockAll"):TEXT("BlockAllDynamic"));
            Part->CanCharacterStepUpOn=ECB_Yes;
        }
        else Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(Solid);
        Add(Part,P);
        return Part;
    };
    auto* Shell=Mesh(TEXT("Galley"),FVector::ZeroVector,true,true);
    Mesh(TEXT("Casework"),FVector::ZeroVector,true,true);
    Mesh(TEXT("Appliances"),FVector::ZeroVector,true,true);
    Mesh(TEXT("Pantry"),FVector::ZeroVector,true,true);
    Mesh(TEXT("Dining"),FVector::ZeroVector,true,true);
    Devices.Add(Mesh(TEXT("Fridge"),Hinge[0]));
    Devices.Add(Mesh(TEXT("Drawer"),Hinge[1]));
    Devices.Add(Mesh(TEXT("Cabinet"),Hinge[2]));
    for(int I=3;I<Count;++I)
        Devices.Add(Mesh(I==3||I==7?TEXT("Key"):TEXT("Power"),Pads[I]));
    Glass=Mesh(TEXT("Tumbler"),{-41510,-3230,2702});
    Cup=Mesh(TEXT("Cup"),{-45850,-1520,2702});
    Saucer=Mesh(TEXT("Saucer"),{-41680,-1650,2702});
    if(GetOwner()->HasAuthority())
    {
        const auto* Rules=GetWorld()->GetAuthGameMode<ATinyMode>();
        if(Rules&&!Rules->IsTitle())
        {
            auto Loose=[&](const TCHAR* Model,const TCHAR* Text,FVector Place,float Mass)
            {
                FLooseItem Item;
                Item.Model=Model;Item.Label=Text;Item.Center=Place;Item.Mass=Mass;
                if(auto* Prop=GetWorld()->SpawnActor<ATinyItem>(Place,FRotator::ZeroRotator))Prop->Setup(Item);
            };
            Loose(TEXT("Lid"),TEXT("Крышка банки"),{-44690,-8640,18},2.4f);
            Loose(TEXT("Lid"),TEXT("Крышка банки"),{-38200,-9940,3280},2.4f);
            Loose(TEXT("Roll"),TEXT("Салфетка"),{-43150,-8910,36},4.f);
            Loose(TEXT("Roll"),TEXT("Салфетка"),{-42180,-2740,2735},4.f);
            Loose(TEXT("Wafer"),TEXT("Упаковка вафель"),{-38700,-8360,35},3.f);
            Loose(TEXT("Wafer"),TEXT("Упаковка вафель"),{-39800,-2300,223},3.f);
            for(int I=0;I<5;++I)
                Loose(TEXT("Berry"),TEXT("Ягода"),{-45100.+I*190,-8100.+FMath::RandRange(-145.f,145.f),55},1.2f);
        }
    }
    if(!Render)return;
    for(int I=0;I<3;++I)Devices.Add(Mesh(TEXT("Key"),Pads[I],false));
    Mesh(TEXT("Textiles"),FVector::ZeroVector,false)->SetCastShadow(true);
    WaterSkin=Mesh(TEXT("Puddle"),FVector::ZeroVector,false);
    Jet=Mesh(TEXT("Jet"),FVector::ZeroVector,false);
    Spill=Mesh(TEXT("Jet"),FVector::ZeroVector,false);
    Steam=Mesh(TEXT("Steam"),FVector::ZeroVector,false);
    for(auto* V:{WaterSkin.Get(),Jet.Get(),Spill.Get(),Steam.Get()})V->SetVisibility(false);
    Coil=Mesh(TEXT("Coil"),{-41200,-10680,3280},false)->CreateDynamicMaterialInstance(0);
    for(int I=0;I<Shell->GetNumMaterials();++I)
        if(Shell->GetMaterial(I)&&Shell->GetMaterial(I)->GetFName()==TEXT("M_View"))Window=Shell->CreateDynamicMaterialInstance(I);
    auto Light=[&](FVector P,FRotator R,float Radius,bool Rectangle=false)
    {
        ULocalLightComponent* C;
        if(Rectangle)
        {
            auto* Rect=NewObject<URectLightComponent>(GetOwner());
            Rect->SetSourceWidth(5690);Rect->SetSourceHeight(2650);
            C=Rect;
        }
        else
        {
            auto* Point=NewObject<UPointLightComponent>(GetOwner());
            Point->SetSourceRadius(89.f);
            C=Point;
        }
        C->SetIntensityUnits(ELightUnits::Candelas);
        C->SetIntensity(0);
        C->SetAttenuationRadius(Radius);
        C->SetCastShadows(Rectangle);
        C->SetLightColor(FLinearColor(1.f,.68f,.36f));
        Add(C,P,R);
        Lights.Add(C);
    };
    Light({-43000,684,5110},{-24,-90,0},20400,true);
    Light({-44300,-6430,8910},{-87,0,0},16700,true);
    Light({-43600,-2250,5680},{},8100);
    Light({-49900,-10900,4200},{},3740);
    Light({-41200,-10680,3520},{},1450);
    Light({-36600,-10200,3910},{},1300);
    Light({-41300,-9750,1520},{},2100);
    Light({-46200,-10800,4930},{},5350);
    Light({-39200,-10800,4930},{},5380);
    Light({-39000,-6000,3630},{},10200);
    Lights[3]->SetLightColor(FLinearColor(.5f,.73f,1.f));
    Lights[4]->SetLightColor(FLinearColor(1.f,.054f,.011f));
    Falloff=NewObject<USoundAttenuation>(this);
    auto& A=Falloff->Attenuation;
    A.bSpatialize=true;A.bEnableReverbSend=true;A.ReverbWetLevelMax=.18f;
    A.AttenuationShapeExtents=FVector(1190,0,0);A.FalloffDistance=15800.f;
    A.bEnableOcclusion=true;A.OcclusionLowPassFilterFrequency=1650.f;A.OcclusionVolumeAttenuation=.42f;
    auto Loop=[&](const TCHAR* Name,FVector P)
    {
        auto* C=NewObject<UAudioComponent>(GetOwner());
        C->bAutoActivate=false;C->AttenuationSettings=Falloff;
        C->SetSound(TinyAudio::Find(Name));Add(C,P);Loops.Add(C);
    };
    Loop(TEXT("KitchenHum"),{-49800,-9800,2450});
    Loop(TEXT("KitchenPour"),{-44300,-11100,3770});
    Loop(TEXT("KitchenSizzle"),Cooker);
    Loop(TEXT("KitchenBoil"),Spout);
    Loop(TEXT("KitchenMotor"),Pads[6]);
    Loop(TEXT("KitchenPour"),Sources[1]);
    Foam=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Niagara/DefaultAssets/Templates/Systems/FountainLightweight.FountainLightweight"));
}
void UKitchenLife::Cue_Implementation(EKitchenSound Sound,FVector_NetQuantize Where)
{
    if(!Falloff||GetNetMode()==NM_DedicatedServer)return;
    using namespace Galley;
    const bool Alternate=FMath::RandBool();
    const TCHAR* Name=nullptr;
    switch(Sound)
    {
    case S::Step:Name=Alternate?TEXT("KitchenStep1"):TEXT("KitchenStep2");break;
    case S::Dish:Name=Alternate?TEXT("KitchenDish1"):TEXT("KitchenDish2");break;
    case S::Splash:Name=Alternate?TEXT("KitchenSplash1"):TEXT("KitchenSplash2");break;
    case S::Slide:Name=Alternate?TEXT("KitchenSlide1"):TEXT("KitchenSlide2");break;
    case S::Rustle:Name=TEXT("HouseCloth");break;
    case S::Switch:Name=Alternate?TEXT("KitchenSwitch1"):TEXT("KitchenSwitch2");break;
    case S::Pour:Name=TEXT("KitchenFill");break;
    case S::Steam:Name=TEXT("KitchenSteam");break;
    case S::Crash:Name=Alternate?TEXT("KitchenCrash1"):TEXT("KitchenCrash2");break;
    case S::Surge:Name=TEXT("KitchenSurge");break;
    case S::Seal:Name=TEXT("KitchenSeal");break;
    default:return;
    }
    if(auto* Wave=TinyAudio::Find(Name))
        UGameplayStatics::PlaySoundAtLocation(this,Wave,Where,FRotator::ZeroRotator,.84f,
            FMath::FRandRange(.89f,1.04f),0.f,Falloff);
}
void UKitchenLife::Soundscape()
{
    using namespace Galley;
    if(Loops.Num()!=6)return;
    const bool Nearby=UGameplayStatics::GetPlayerPawn(this,0)&&UGameplayStatics::GetPlayerPawn(this,0)->GetActorLocation().X< -28400;
    const float Volume[]={Powered()?(On(D::Fridge)?.41f:.125f):0.f,On(D::Tap)?.52f:0.f,
        FMath::Max(0.f,Heat()-.36f),On(D::Kettle)?.43f:0.f,On(D::Microwave)?.39f:0.f,IsFlooded()?.58f:0.f};
    for(int I=0;I<6;++I)
    {
        auto* C=Loops[I].Get();
        if(Nearby&&Volume[I]>.01f)
        {
            if(I==5)C->SetWorldLocation(Sources[Incident.Source]);
            C->SetVolumeMultiplier(Volume[I]);
            if(!C->IsPlaying())C->Play();
        }
        else if(C->IsPlaying())C->Stop();
    }
}
void UKitchenLife::Animate(double T)
{
    using namespace Galley;
    if(Devices.Num()<Count)return;
    for(int I=0;I<3;++I)
    {
        const float A=Motion(D(I));
        if(I==1)Devices[I]->SetWorldLocation(Hinge[I]+FVector(0,A*1200.,0));
        else Devices[I]->SetWorldRotation(Angle(I,A));
    }
    if(Dropped>0.)
    {
        const double Age=T-Dropped;
        const double Slip=FMath::SmoothStep(0.,3.5,Age);
        const double Fall=FMath::Clamp((Age-3.5)/.90,0.,1.);
        const double Bounce=FMath::Max(0.,1.-FMath::Abs(Age-4.61)/.21);
        const FVector Place(-41680+897*Slip+333*Fall,-1650-20*Slip,2702-2700*Fall*Fall+117*Bounce);
        Saucer->SetWorldLocationAndRotation(Place,FRotator(-180.*FMath::Sin(UE_DOUBLE_PI*Fall),0,0));
    }
    else Saucer->SetWorldLocationAndRotation({-41680,-1650,2702},FRotator::ZeroRotator);
    const bool Flood=Incident.Kind==E::Flood;
    const double Age=T-Incident.Start;
    auto Tip=[&](UStaticMeshComponent* Prop,FVector P,int Index,FRotator Tilt,FVector Delta)
    {
        const double A=Flood&&Incident.Source==Index?FMath::SmoothStep(.6,2.55,Age)*(1.-FMath::SmoothStep(39.,47.,Age)):0.;
        Prop->SetWorldLocationAndRotation(P+Delta*A,Tilt*A);
    };
    Tip(Glass,{-41510,-3230,2702},0,FRotator(-88,0,0),{75,0,148});
    Tip(Cup,{-45850,-1520,2702},3,FRotator(0,0,89),{345,-1810,168});
    if(!WaterSkin)return;
    for(int I=3;I<Devices.Num();++I)
    {
        const int Slot=I%Count;
        const double Alpha=Motion(D(Slot));
        const FRotator R=I==7?FRotator(0,90,0):I==4?FRotator(0,0,90):FRotator::ZeroRotator;
        Devices[I]->SetWorldLocationAndRotation(Pads[Slot]+R.RotateVector(FVector(0,-24*Alpha,0)),R);
    }
    FVector C,R;FloodShape(T,C,R);
    WaterSkin->SetVisibility(R.Z>1.);
    if(R.Z>1.)
    {
        WaterSkin->SetWorldLocation(C);
        WaterSkin->SetWorldScale3D({R.X/1000.,R.Y/1000.,R.Z/200.});
    }
    const bool Running=On(D::Tap);
    Jet->SetVisibility(Running);
    if(Running)
    {
        Jet->SetWorldLocation({-44300,-11100,4040});
        const auto& Trip=CastChecked<ADisasterManager>(GetOwner())->Life->OwnerTrip;
        const float Phase=Trip.Alpha(T);
        const double BasinCatch=Trip.Pose==KitchenVisit::Wash?
            FMath::SmoothStep(.39f,.425f,Phase)*(1.-FMath::SmoothStep(.625f,.66f,Phase)):0.;
        Jet->SetWorldScale3D({1.,1.,1.48-.915*BasinCatch});
    }
    const bool Overflow=Flood&&Age>2.&&Age<(Incident.Source==1?23.:9.)&&(Incident.Source!=1||Running);
    Spill->SetVisibility(Overflow);
    const FVector Top[]={{-41140,-3230,2850},{-44300,-9870,3230},{-39700,-10210,490},{-45500,-3720,2890}};
    if(Overflow)
    {
        const auto& Start=Top[Incident.Source];
        Spill->SetWorldLocation(Start);
        Spill->SetWorldScale3D({2.4+.26*FMath::Sin(T*17.),1.34,(Start.Z-C.Z)/1000.});
    }
    if(Foam&&Overflow&&(!Spray||!IsValid(Spray)))
        Spray=UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Foam,
            FVector(Top[Incident.Source].X,Top[Incident.Source].Y,C.Z),FRotator::ZeroRotator,FVector(.59),false,true);
    if(Spray)
    {
        if(!Overflow){Spray->DestroyComponent();Spray=nullptr;}
        else Spray->SetWorldLocation({Top[Incident.Source].X,Top[Incident.Source].Y,C.Z});
    }
    const double Boiling=T-Controls[int(D::Kettle)].Changed;
    const bool Vapor=On(D::Kettle)&&Boiling>5.;
    Steam->SetVisibility(Vapor);
    if(Vapor)
    {
        const double Scale=.25+.75*FMath::SmoothStep(6.,9.,Boiling);
        Steam->SetWorldLocationAndRotation(Spout+FVector(0,0,29.*FMath::Sin(T*4.)),FRotator(10,T*95.,0));
        Steam->SetWorldScale3D(FVector(Scale,Scale,Scale*(1.+.11*FMath::Sin(T*5.))));
        if(Boiling>8.&&GetOwner()->HasAuthority()&&T-LastSplash>10.){LastSplash=T;Cue(S::Steam,Spout);}
    }
    if(T<NextVisual)return;
    NextVisual=T+.09;
    Soundscape();
    const float Night=CastChecked<ADisasterManager>(GetOwner())->Life->Night();
    const float Sky=1.f-.856f*Night;
    const bool Mains=Powered(),Light=Mains&&On(D::Lamp);
    if(Coil)Coil->SetScalarParameterValue(TEXT("Heat"),8.f*Heat());
    if(Window)Window->SetScalarParameterValue(TEXT("Sun"),2.7f*Sky);
    Lights[0]->SetLightColor(FMath::Lerp(FLinearColor(.97f,.93f,.82f),FLinearColor(.34f,.47f,1.f),Night));
    Lights[0]->SetIntensity(18700.f*Sky);
    Lights[1]->SetIntensity(8900.f*(1.f-.93f*Night));
    Lights[1]->SetLightColor(FMath::Lerp(FLinearColor(1.f,.68f,.36f),FLinearColor(.28f,.41f,1.f),Night));
    Lights[2]->SetIntensity(Light?1980.f:0.f);
    Lights[3]->SetIntensity(Mains?336.f*Motion(D::Fridge):0.f);
    Lights[4]->SetIntensity(104.f*Heat());
    Lights[5]->SetIntensity(!Mains?0.f:On(D::Microwave)?47.f:9.f*Night);
    Lights[5]->SetLightColor(On(D::Microwave)?FLinearColor(1.f,.6f,.25f):FLinearColor(.14f,1.f,.62f));
    Lights[6]->SetIntensity(On(D::Oven)?122.f:0.f);
    Lights[7]->SetIntensity(Light?475.f:0.f);
    Lights[8]->SetIntensity(Light?575.f:0.f);
    Lights[9]->SetIntensity(520.f*Sky);
}
