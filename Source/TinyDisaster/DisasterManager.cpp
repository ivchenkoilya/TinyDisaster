#include "DisasterManager.h"
#include "KitchenLife.h"
#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "PopSet.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "TinyClimb.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace Vacuum
{
    constexpr double Units = 3600.;
    constexpr double Radius = 576.;
    FVector Room(double X,double Y){return FVector(Y*Units,X*Units,0);}
    const FVector Bay=Room(2.072,-1.46);
    FVector Forward(double Yaw){return FRotator(0,Yaw,0).Vector();}
    bool Safe(const FVector& P){return ATinyState::AtBase(P);}
}

ADisasterManager::ADisasterManager()
{
    SetDressing=CreateDefaultSubobject<UPopSet>(TEXT("SetDressing"));
    Kitchen=CreateDefaultSubobject<UKitchenLife>(TEXT("KitchenLife"));
    Life=CreateDefaultSubobject<UHouseLife>(TEXT("ApartmentLife"));
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    bReplicates=true;
    bAlwaysRelevant=true;
    SetReplicateMovement(false);
    SetNetUpdateFrequency(24.f);
    SetMinNetUpdateFrequency(6.f);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Chassis")));
    auto Part=[this](const TCHAR* Tag)
    {
        auto* C=CreateDefaultSubobject<UStaticMeshComponent>(FName(Tag));
        C->SetupAttachment(RootComponent);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->SetRelativeRotation(FRotator(0,90,0));
        return C;
    };
    Shell=Part(TEXT("Housing"));
    Hull=Part(TEXT("Bumper"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if(Cylinder.Succeeded())Hull->SetStaticMesh(Cylinder.Object);
    Hull->SetVisibility(false);
    Hull->SetHiddenInGame(true);
    Hull->SetCastShadow(false);
    Hull->SetRelativeLocation(FVector(0,0,151));
    Hull->SetRelativeScale3D(FVector(11.52,11.52,2.54));
    Hull->CanCharacterStepUpOn=ECB_No;
    BrushA=Part(TEXT("Starboard"));
    BrushB=Part(TEXT("Port"));
    BrushA->SetRelativeLocation(FVector(344.45,370.94,0));
    BrushB->SetRelativeLocation(FVector(344.45,-370.94,0));
    Charger=Part(TEXT("Station"));
    Charger->SetAbsolute(true,true,true);
    Backstop=CreateDefaultSubobject<UBoxComponent>(TEXT("ChargerCollision"));
    Backstop->SetupAttachment(Charger);
    Backstop->SetBoxExtent(FVector(298,99,191));
    Backstop->SetRelativeLocation(FVector(0,101,191));
    Backstop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Backstop->SetGenerateOverlapEvents(false);
    Motor=CreateDefaultSubobject<UAudioComponent>(TEXT("Airflow"));
    Motor->SetupAttachment(RootComponent);
    Motor->bAutoActivate=false;
    Motor->bAllowSpatialization=true;
    Motor->bOverrideAttenuation=true;
    Motor->AttenuationOverrides.bSpatialize=true;
    Motor->AttenuationOverrides.AttenuationShapeExtents=FVector(840,0,0);
    Motor->AttenuationOverrides.FalloffDistance=6800;
    Motor->SetVolumeMultiplier(.48f);
}

void ADisasterManager::BeginPlay()
{
    Super::BeginPlay();
    BuildChamber();
    if(HasAuthority())Destination=Vacuum::Bay;
    SetActorLocationAndRotation(Destination.IsNearlyZero()?Vacuum::Bay:Destination, FRotator(0,Heading,0));
    const FVector Base=Vacuum::Bay+FVector(0,597.6,0);
    Charger->SetWorldLocationAndRotation(Base,FRotator::ZeroRotator);
    Backstop->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    auto Assign=[](UStaticMeshComponent* C,const TCHAR* Name)
    {
        const FString Ref=FString::Printf(TEXT("/Game/Room/%s.%s"),Name,Name);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Ref));
    };
    Assign(Shell,TEXT("Robot"));
    Assign(Charger,TEXT("Dock"));
    Assign(BrushA,TEXT("Brush"));
    Assign(BrushB,TEXT("Brush"));
    Hull->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Hull->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    if(GetNetMode()!=NM_DedicatedServer)Motor->SetSound(TinyAudio::Find(TEXT("Vacuum")));
#if !UE_BUILD_SHIPPING
    bQuick=FParse::Param(FCommandLine::Get(),TEXT("TDVacuum"));
    const TCHAR* Cmd=FCommandLine::Get();
    bManualOnly=!bQuick && (FParse::Param(Cmd,TEXT("TDHouse")) || FParse::Param(Cmd,TEXT("TDContracts")) || FParse::Param(Cmd,TEXT("TDChaos")) || FParse::Param(Cmd,TEXT("TDShots"))
        || FParse::Param(Cmd,TEXT("TDNetTest")) || FParse::Param(Cmd,TEXT("TDSurvivorCheck")) || FParse::Param(Cmd,TEXT("TDTeamGear"))
        || FParse::Param(Cmd,TEXT("TDSmoke")) || FParse::Param(Cmd,TEXT("TDFooting")) || FParse::Param(Cmd,TEXT("TDLan")));
#endif
}

ADisasterManager* ADisasterManager::Find(const UWorld* World)
{
    if(World)for(TActorIterator<ADisasterManager> It(World);It;++It)return *It;
    return nullptr;
}

void ADisasterManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADisasterManager,Phase);
    DOREPLIFETIME(ADisasterManager,Deadline);
    DOREPLIFETIME(ADisasterManager,Destination);
    DOREPLIFETIME(ADisasterManager,Heading);
    DOREPLIFETIME(ADisasterManager,Passengers);
    DOREPLIFETIME(ADisasterManager,Contacts);
}

double ADisasterManager::Clock() const
{
    const auto* State=GetWorld()->GetGameState();
    return State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
}
float ADisasterManager::Remaining() const{return float(FMath::Max(0.,Deadline-Clock()));}

void ADisasterManager::Enter(EDisasterPhase NewPhase,float Seconds)
{
    Phase=NewPhase;
    Deadline=Clock()+Seconds;
    Speed=0;
    BlockedAt=LastProbe=-1.;
    if(Phase==EDisasterPhase::Docked)
    {
        while(!Passengers.IsEmpty())Release(Passengers.Num()-1);
        Trail.Reset();Path.Reset();Leg=0;
    }
    ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD disaster phase=%d duration=%.2f at=%s"),int(Phase),Seconds,*GetActorLocation().ToString());
}

void ADisasterManager::StartWarning(float Duration)
{
    if(!HasAuthority() || Phase!=EDisasterPhase::Docked)return;
    bActive=true;
    Enter(EDisasterPhase::Warning,FMath::Max(Duration,.1f));
}

// House collision belongs to the manager, which is ignored by its own
// world sweep. Probe the furniture separately, including the moved ottoman.
bool UHouseLife::FurnitureInWay(FVector From,FVector To,double Radius) const
{
    if(From.X< -34000.||To.X< -34000.)
    {
        // Moving leaves and the cutlery tray share the manager's actor.
        // Sweep against their local bounds, not a world-axis-aligned box
        // that would seal the entire gap beside a half-open fridge.
        const auto* K=Robot()->Kitchen.Get();
        if(K)for(int I=0;I<3&&K->Devices.IsValidIndex(I);++I)
        {
            const auto* Part=K->Devices[I].Get();
            if(!Part||!Part->GetStaticMesh()||!Part->IsCollisionEnabled())continue;
            const auto& Frame=Part->GetComponentTransform();
            const FVector A=Frame.InverseTransformPosition(From),B=Frame.InverseTransformPosition(To);
            const FBox Volume=Part->GetStaticMesh()->GetBoundingBox().ExpandBy(FVector(Radius,Radius,163.));
            if(Volume.IsInsideOrOn(A))
            {
                if(FVector::DistSquared2D(B,Volume.GetCenter())<=FVector::DistSquared2D(A,Volume.GetCenter()))return true;
            }
            else if(FMath::LineBoxIntersection(Volume,A,B,B-A))return true;
        }
    }
    for(const auto& C:Blocks)
    {
        if(!C||!C->IsCollisionEnabled())continue;
        const FBox Limits=C->Bounds.GetBox().ExpandBy(FVector(Radius,Radius,163.));
        if(Limits.IsInsideOrOn(From))
        {
            if(FVector::DistSquared2D(To,Limits.GetCenter())<=FVector::DistSquared2D(From,Limits.GetCenter()))return true;
            continue; // a stool moved towards us; allow backing out
        }
        if(FMath::LineBoxIntersection(Limits,From,To,To-From))return true;
    }
    return false;
}

bool ADisasterManager::Clear(const FVector& A,const FVector& B,double Margin) const
{
    // Clearance under the skirt includes both floor mouldings and the rug.
    // WorldStatic avoids the characters and loose props influencing the route.
    // The west room's fixed meshes are components of this manager too.
    // The moving vacuum hull uses WorldDynamic and never masks them.
    const bool West=A.X< -33500.||B.X< -33500.;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(VacuumProbe),false,West?nullptr:this);
    const FVector Offset(0,0,216);
    if(Life->FurnitureInWay(FVector(A.X,A.Y,216),FVector(B.X,B.Y,216),Vacuum::Radius+Margin))return false;
    return !GetWorld()->SweepTestByObjectType(FVector(A.X,A.Y,0)+Offset,FVector(B.X,B.Y,0)+Offset,
        FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),
        FCollisionShape::MakeBox(FVector(Vacuum::Radius+Margin,Vacuum::Radius+Margin,163)),Q);
}

bool ADisasterManager::Reroute()
{
    // Only insert an intermediate turn if both legs clear the obstacle.
    // Prefer a direct shortcut along the unused portion of the return path.
    for(int32 I=Path.Num()-1;I>Leg;--I)
        if(Clear(Destination,Path[I],10.)){Leg=I;return true;}
    const FVector Forward=(Path[Leg]-Destination).GetSafeNormal2D();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Forward);
    for(double Offset:{760.,1400.,2340.})
        for(double Along:{0.,.5,-.5})
            for(double Sign:{1.,-1.})
            {
                const FVector Bypass=Destination+(Right*Sign+Forward*Along)*Offset;
                if(Clear(Destination,Bypass,10.) && Clear(Bypass,Path[Leg],10.))
                {
                    Path.Insert(Bypass,Leg);
                    return true;
                }
            }
    return false;
}

void ADisasterManager::Plan()
{
    Path.Reset();
    Trail.Reset();
    Trail.Add(Vacuum::Bay);
    Leg=0;
    // A westbound run uses the central lane before crossing the doorway,
    // leaving enough cleaning time for the far end of the counter. The
    // same hull sweeps and breadcrumb return protect both rooms.
    bool West=false;
    if(!bQuick)
    {
        for(TActorIterator<ATinyCharacter> It(GetWorld());It&&!West;++It)
            West=It->GetController()&&KitchenVisit::InRoom(It->GetActorLocation());
        if(!West)West=FMath::FRand()<.24f;
    }
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDKitchenTransit")))West=true;
#endif
    if(West)
    {
        Path.Add(FVector(Vacuum::Bay.X,0,0));
        Path.Add(KitchenVisit::Landing);
        Path.Add(KitchenVisit::Entry);
        Path.Add(KitchenVisit::Tile);
        Path.Add(KitchenVisit::Aisle);
        Path.Add(FVector(-48000,-7230,0));
        return;
    }
    // Traverse alternating lanes. This itinerary depends only on room geometry.
    const double Sign=FMath::RandBool()?1.:-1.;
    const double Lane=Sign*FMath::FRandRange(.19,.32);
    auto Way=[this](double X,double Y){Path.Add(Vacuum::Room(X,Y));};
    Way(-.92,-1.46);
    Way(-.92,-.73);
    Way(.26,-.73);
    Way(.26,1.31);
    Way(-.87,1.31);
    Way(.26,1.31);
    Way(.26,-1.24);
    Way(Lane,-1.64);
    Way(Lane,-8.81);
    Way(-Lane,-8.81);
    Way(-Lane,-1.35);
    Way(-.91,-1.14);
    Way(.41,-1.14);
    Way(.41,-1.42);
}

void ADisasterManager::ReturnToDock()
{
    if(!HasAuthority() || Phase==EDisasterPhase::Docked || Phase==EDisasterPhase::Returning)return;
    while(!Passengers.IsEmpty())Release(Passengers.Num()-1);
    if(FVector::DistSquared2D(Destination,Vacuum::Bay)<4.)
    {
        Enter(EDisasterPhase::Docked,bQuick?120.f:FMath::FRandRange(163.f,255.f)/Life->Pace());
        return;
    }
    // Reverse only the segments actually traversed. Line-of-sight shortcuts
    // across the room are safe if the full bumper sweep passes.
    Path.Reset();
    FVector Last=GetActorLocation();
    for(int32 I=Trail.Num()-1;I>=0;--I)
    {
        if(Clear(Last,Vacuum::Bay))break;
        if(FVector::DistSquared2D(Last,Trail[I])>25.){Path.Add(Trail[I]);Last=Trail[I];}
    }
    Path.Add(Vacuum::Bay);
    Leg=0;
    double Distance=0;
    Last=GetActorLocation();
    for(const FVector& P:Path){Distance+=FVector::Dist2D(Last,P);Last=P;}
    Enter(EDisasterPhase::Returning,float(Distance/1000.+Path.Num()*1.2));
}

void ADisasterManager::Drive(float Dt)
{
    const bool Home=Phase==EDisasterPhase::Returning;
    if(!Path.IsValidIndex(Leg))
    {
        if(!Home){ReturnToDock();return;}
        Heading=FMath::FixedTurn(Heading,-90.f,140.f*Dt);
        Destination=Vacuum::Bay;
        SetActorLocationAndRotation(Destination,FRotator(0,Heading,0));
        if(FMath::Abs(FMath::FindDeltaAngleDegrees(Heading,-90.f))<1.f)
            Enter(EDisasterPhase::Docked,bQuick?120.f:FMath::FRandRange(163.f,255.f)/Life->Pace());
        return;
    }
    FVector Delta=Path[Leg]-Destination;
    Delta.Z=0;
    const double Distance=Delta.Size();
    if(Distance<2.)
    {
        if(!Home)Trail.Add(Destination);
        ++Leg;
        Speed=0;
        return;
    }
    const float Bearing=float(Delta.Rotation().Yaw);
    Heading=FMath::FixedTurn(Heading,Bearing,135.f*Dt);
    SetActorRotation(FRotator(0,Heading,0));
    if(FMath::Abs(FMath::FindDeltaAngleDegrees(Heading,Bearing))>2.f)return;
    Speed=FMath::FInterpConstantTo(Speed,Home?1250.f:(Passengers.IsEmpty()?1040.f:228.f),Dt,1960.f);
    const double Travel=FMath::Min(Distance,Speed*double(Dt));
    FVector Target=Destination+Delta*(Travel/Distance);
    // Leave room for passengers' capsules on the outward sweep. The
    // unoccupied return trip uses a smaller margin, never a smaller bumper.
    // Brake if the floor ahead is occupied. Never force a move through an animal or the owner's feet.
    {
        const double T=Clock();
        const FVector C=Life->Cat.Point(T);
        if(Life->Cat.Pose!=255&&FVector::Dist2D(C,Target)<1390.&&FVector::Dist2D(C,Target)<FVector::Dist2D(C,Destination))
        {
            Life->YieldToVacuum(Destination);
            Speed=0;return;
        }
        const FVector Feet=Life->OwnerTrip.Point(T);
        if(Life->Present()&&FVector::Dist2D(Feet,Target)<1340.&&FVector::Dist2D(Feet,Target)<FVector::Dist2D(Feet,Destination))
        {Speed=0;return;}
    }
    if(!Clear(Destination,Target,Home?10.:94.))
    {
        // When a lane is obstructed, seek a visible continuation; if none
        // exists the last safe point remains connected to the dock.
        Speed=0;
        if(Home)
        {
            const double Now=Clock();
            if(BlockedAt<0.)BlockedAt=Now;
            if(Now-LastProbe>.35)
            {
                LastProbe=Now;
                if(Reroute()){BlockedAt=-1.;return;}
            }
            if(Now-BlockedAt>4.)
            {
                // Probe a two-turn detour around furniture that moved after
                // the outward trip. If all lanes are closed, wait here
                // and retry rather than snapping across the room to the bay.
                BlockedAt=Now;
                const FVector Dir=(Path[Leg]-Destination).GetSafeNormal2D();
                const FVector Side=FVector::CrossProduct(FVector::UpVector,Dir);
                for(double Offset:{1320.,-1320.,2090.,-2090.,3220.,-3220.})
                {
                    const FVector A=Destination+Side*Offset,B=Path[Leg]+Side*Offset;
                    if(!Clear(Destination,A,10.)||!Clear(A,B,10.)||!Clear(B,Path[Leg],10.))continue;
                    Path.Insert(B,Leg);Path.Insert(A,Leg);
                    break;
                }
            }
        }
        else
        {
            Trail.Add(Destination);
            do{++Leg;}while(Path.IsValidIndex(Leg)&&!Clear(Destination,Path[Leg]));
            if(!Path.IsValidIndex(Leg))ReturnToDock();
        }
        return;
    }
    BlockedAt=-1.;
    const bool Rug=Target.X>-2916 && Target.X<3888 && Target.Y>-4068 && Target.Y<3744;
    Target.Z=FMath::FInterpTo(Destination.Z,Rug?33.:0.,Dt,9.);
    Destination=Target;
    SetActorLocation(Destination);
}

bool ADisasterManager::IsTrapped(const ATinyCharacter* Hero) const
{
    return Hero && Passengers.ContainsByPredicate([Hero](const FVacuumPassenger& V){return V.Hero==Hero;});
}
float ADisasterManager::EscapeProgress(const ATinyCharacter* Hero) const
{
    if(!IsTrapped(Hero))return 0.f;
    if(Contacts!=3)return Contacts?.35f:0.f;
    const float Distance=float(FVector::Dist2D(Hero->GetActorLocation(),VentPoint()));
    return .70f+.30f*(1.f-FMath::Clamp(Distance/1750.f,0.f,1.f));
}
int32 ADisasterManager::RescueIndex(const ATinyCharacter* Hero) const
{
    if(!IsValid(Hero)||IsTrapped(Hero)||Hero->GetCharacterMovement()->MovementMode==MOVE_None
        || (Hero->Climb && Hero->Climb->IsClimbing()))return INDEX_NONE;
    double Best=FMath::Square(790.);
    int32 Chosen=INDEX_NONE;
    for(int32 I=0;I<Passengers.Num();++I)
    {
        if(!IsValid(Passengers[I].Hero) || (HasAuthority()&&!Passengers[I].Hero->GetController()))continue;
        const FVector P=PassengerPosition(Passengers[I].Position);
        const double D=FVector::DistSquared(Hero->GetActorLocation(),P);
        if(D<=Best&&!GetWorld()->LineTraceTestByObjectType(Hero->GetActorLocation(),P,FCollisionObjectQueryParams(ECC_WorldStatic)))
        {Chosen=I;Best=D;}
    }
    return Chosen;
}
bool ADisasterManager::CanRescue(const ATinyCharacter* Hero) const{return RescueIndex(Hero)!=INDEX_NONE;}
bool ADisasterManager::Intervene(ATinyCharacter* Hero)
{
    if(!HasAuthority()||!IsValid(Hero))return false;
    if(Life->Rescue(Hero))return true;
    if(IsTrapped(Hero))return true;
    const int32 Found=RescueIndex(Hero);
    if(Found==INDEX_NONE)return false;
    Release(Found);
    Grace.Add(Hero,Clock()+3.);
    Hero->GetCharacterMovement()->ClearAccumulatedForces();
    return true;
}

int ADisasterManager::EscapeKey(const ATinyCharacter* Hero) const
{
    if(Life->Pinned==Hero)return Life->NextGrip();
    return 0;
}
void ADisasterManager::Struggle(ATinyCharacter* Hero,int Key)
{
    if(HasAuthority()&&Hero&&FMath::Abs(Key)<=1&&Life->Pinned==Hero)Life->BreakHold(Hero,Key);
}
bool ADisasterManager::DrawingIn(const ATinyCharacter* Hero) const
{
    if(!Hero||(Phase!=EDisasterPhase::Cleaning&&Phase!=EDisasterPhase::Returning))return false;
    const FVector P=Hero->GetActorLocation(),R=P-GetActorLocation();
    return R.Size2D()<1730&&P.Z<=187&&!Vacuum::Safe(P)&&FVector::DotProduct(R.GetSafeNormal2D(),GetActorForwardVector())>.12&&
        !Life->FurnitureInWay(GetActorLocation()+FVector(0,0,68),P,1.)&&
        !GetWorld()->LineTraceTestByObjectType(GetActorLocation()+FVector(0,0,68),P,FCollisionObjectQueryParams(ECC_WorldStatic));
}

void ADisasterManager::Release(int32 Index)
{
    auto* Hero=Passengers[Index].Hero.Get();
    Passengers.RemoveAt(Index);
    if(Passengers.IsEmpty())
    {
        Contacts=0;
        Dwell[0]=Dwell[1]=0.f;
        OnRep_Contacts();
    }
    ForceNetUpdate();
    if(!IsValid(Hero))return;
    if(Hero->Climb->IsClimbing())Hero->Climb->Cancel();
    Hero->SetActorEnableCollision(true);
    Hero->SetActorHiddenInGame(false);
    // Prefer a clear spot beside the vacuum, outside its next sweep.
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(VacuumRelease),false,Hero);
    // Floor clearance accounts for the rug under only one side of the body.
    // Prefer the open flanks, then try the return lane.
    bool Freed=false;
    for(double Distance:{827.,685.,1070.})
    {
        for(double Angle:{90.,-90.,180.,135.,-135.,65.,-65.,110.,-110.,155.,-155.})
        {
            const FVector Target=Destination+Vacuum::Forward(Heading+Angle)*Distance+FVector(0,0,143);
            const FCollisionShape Capsule=FCollisionShape::MakeCapsule(36.f,92.f);
            if(GetWorld()->OverlapBlockingTestByChannel(Target,FQuat::Identity,ECC_Pawn,Capsule,Params))continue;
            if(GetWorld()->SweepTestByObjectType(Destination+FVector(0,0,143),Target,FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic),Capsule,Params))continue;
            Freed=Hero->SetActorLocation(Target,false,nullptr,ETeleportType::TeleportPhysics);
            if(!Freed)continue;
            break;
        }
        if(Freed)break;
    }
    auto* Move=Hero->GetCharacterMovement();
    Move->ClearAccumulatedForces();
    Move->StopMovementImmediately();
    Move->SetMovementMode(MOVE_Falling);
    if(!Freed)Hero->SetActorLocation(FVector(-2980+Hero->Seat*150,-5162,112),false,nullptr,ETeleportType::TeleportPhysics);
    if(Hero->GetController()&&!Hero->IsLocallyControlled())
        Hero->ClientVacuumSeat(INDEX_NONE,Hero->GetActorLocation());
    Grace.Add(Hero,Clock()+5.);
    Hero->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD disaster release slot=%d"),int(Hero->Seat));
}

FVector ADisasterManager::PassengerPosition(int32 Slot) const
{
    const double Yaw=HasAuthority()?Heading:GetActorRotation().Yaw;
    const FVector Front=Vacuum::Forward(Yaw+(Slot%2?-1.:1.)*(6+13*(Slot/2)));
    return (HasAuthority()?Destination:GetActorLocation())+Front*335.+FVector(0,0,136);
}
void ADisasterManager::Suction(float Dt)
{
    const FVector Front=Vacuum::Forward(Heading);
    auto Visible=[this](const FVector& P)
    {
        return !Life->FurnitureInWay(Destination+FVector(0,0,68),P,1.)&&
            !GetWorld()->LineTraceTestByObjectType(Destination+FVector(0,0,68),P,FCollisionObjectQueryParams(ECC_WorldStatic));
    };
    for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
    {
        if(It->Holder||!It->Body->IsSimulatingPhysics())continue;
        const FVector P=It->GetActorLocation(),R=P-Destination;
        const double D=R.Size2D();
        if(D>1190||P.Z>160||Vacuum::Safe(P)||!Visible(P))continue;
        const FVector Out=R.GetSafeNormal2D();
        const double Side=FVector::DotProduct(Out,Front);
        if(Side<-.15)continue;
        const FVector Tangent=FVector::CrossProduct(FVector::UpVector,Out);
        const double Swirl=FVector::DotProduct(Front,Tangent)>0?-1.:1.;
        const FVector Force=(-Out*2900.+Tangent*Swirl*(D<760?3850.:430.))*FMath::Clamp((1190.-D)/550.,0.,1.);
        // Integrate a velocity change per substep so the physics scene
        // doesn't apply multiple full-frame forces during a frame hitch.
        It->Body->AddImpulse(Force*Dt,NAME_None,true);
        if(D<795)It->Body->AddAngularImpulseInRadians(FVector(0,0,Swirl*38.*Dt),NAME_None,true);
    }
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        auto* Hero=*It;
        if(Life->Pinned==Hero||IsTrapped(Hero)||Grace.FindRef(Hero)>Clock()||!Hero->GetController()||Hero->IsDown()||Hero->IsStunned())continue;
        const FVector P=Hero->GetActorLocation(),R=P-Destination;
        const double D=R.Size2D();
        if(D>1730||P.Z>187||Vacuum::Safe(P)||(Hero->Climb&&Hero->Climb->IsClimbing()))continue;
        const FVector Out=R.GetSafeNormal2D();
        if(FVector::DotProduct(Out,Front)<.12||!Visible(P))continue;
        auto* Move=Hero->GetCharacterMovement();
        if(Move->MovementMode==MOVE_None)continue;
        if(D>706.)
        {
            const double Strength=FMath::Clamp((1730.-D)/1024.,0.,1.);
            const bool Resist=Hero->bIsCrouched||FVector::DotProduct(Move->GetCurrentAcceleration().GetSafeNormal2D(),Out)>.6;
            if(Resist)Hero->WindEffort(float(Dt*Strength*8.));
            const double Scale=Resist&&Hero->Stamina>0?.18:1.;
            if(FVector::DotProduct(Move->Velocity,-Out)<580.)
                Move->AddImpulse(-Out*(Strength*5950.*Scale*Dt),true);
            continue;
        }
        if(Passengers.Num()>=4)continue;
        Hero->SetDown(true);
        Hero->Harm(18.f);
        if(Hero->IsDown())continue;
        int32 Slot=0;
        while(Passengers.ContainsByPredicate([Slot](const FVacuumPassenger& V){return V.Position==Slot;}))++Slot;
        auto& V=Passengers.AddDefaulted_GetRef();
        V.Hero=Hero; V.Position=Slot;
        Hero->Drop(false);
        Move->ClearAccumulatedForces();
        Move->StopMovementImmediately();
        const FVector In=BinSpawn(Slot);
        Hero->SetActorLocationAndRotation(In,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        Hero->GetController()->SetControlRotation(FRotator::ZeroRotator);
        Hero->ClientVacuumSeat(Slot,In);
        Hero->ForceNetUpdate();
        ForceNetUpdate();
        UE_LOG(LogTemp,Display,TEXT("TD disaster catch slot=%d"),int(Hero->Seat));
    }
    if(!Passengers.IsEmpty())SimulateChamber(Dt);
}

void ADisasterManager::Effects(float Dt)
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    const bool Visible=State&&State->Route>=ATinyState::Circuit&&!State->bLobby&&
        !State->BonusDone&&State->DeliveredMask!=7&&!State->BonusSpot.IsNearlyZero();
    if(Visible&&!Beacon)
    {
        Beacon=NewObject<UStaticMeshComponent>(this);
        Beacon->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Gear/SM_Lamp.SM_Lamp")));
        Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Beacon->SetGenerateOverlapEvents(false);
        Beacon->SetCanEverAffectNavigation(false);
        Beacon->RegisterComponent();
        Signal=NewObject<UPointLightComponent>(this);
        Signal->SetLightColor(FLinearColor(.14f,.74f,1.f));
        Signal->SetAttenuationRadius(350);
        Signal->SetCastShadows(false);
        Signal->RegisterComponent();
    }
    if(Beacon)
    {
        Beacon->SetVisibility(Visible);
        Signal->SetVisibility(Visible);
        if(Visible)
        {
            const FVector Base=State->BonusSpot-FVector(0,0,91);
            const float Offset=Beacon->GetStaticMesh()?float(-Beacon->GetStaticMesh()->GetBoundingBox().Min.X):0.f;
            Beacon->SetWorldLocationAndRotation(Base+FVector(0,0,Offset),FRotator(90,0,0));
            Signal->SetWorldLocation(Base+FVector(0,0,Offset*2.+6.));
            const double Pulse=FMath::Sin(State->GetServerWorldTimeSeconds()*3.);
            Signal->SetIntensity(float(2600.+3400.*Pulse*Pulse));
        }
    }
    const bool Running=Phase==EDisasterPhase::Cleaning || Phase==EDisasterPhase::Returning;
    if(VisualPhase!=Phase)
    {
        if(Phase==EDisasterPhase::Warning)
            if(auto* Alert=TinyAudio::Find(TEXT("VacuumAlert")))UGameplayStatics::PlaySound2D(this,Alert,.65f);
        if(Running && !Motor->IsPlaying())Motor->FadeIn(.65f,.48f);
        else if(!Running && Motor->IsPlaying())Motor->FadeOut(.7f,0.f);
        VisualPhase=Phase;
    }
    if(Passengers.Num()>VisualCount)TinyAudio::At(this,TEXT("VacuumCatch"),.78f);
    VisualCount=Passengers.Num();
    if(Running)
    {
        Spin=FMath::Fmod(Spin+Dt*788.f,360.f);
        BrushA->SetRelativeRotation(FRotator(0,90+Spin,0));
        BrushB->SetRelativeRotation(FRotator(0,90-Spin,0));
    }
}

void ADisasterManager::Tick(float Dt)
{
    Super::Tick(Dt);
    Life->Advance(Dt);
    Kitchen->Advance(Dt);
    if(HasAuthority())
    {
        if(Clock()>=NextCleanup)
        {
            const double Now=Clock();
            NextCleanup=Now+2.;
            for(auto It=Grace.CreateIterator();It;++It)if(!It.Key().IsValid()||It.Value()<=Now)It.RemoveCurrent();
        }
        const auto* State=GetWorld()->GetGameState<ATinyState>();
        if(State && State->DeliveredMask==7 && Phase==EDisasterPhase::Docked)
        {
            bActive=false;
            return;
        }
        if(!bActive)
        {
            if(bManualOnly)return;
            const auto* Rules=GetWorld()->GetAuthGameMode<ATinyMode>();
            if(!Rules||Rules->IsTitle()||!State||State->bLobby)return;
            bActive=true;
            Enter(EDisasterPhase::Docked,bQuick?2.f:FMath::FRandRange(142.f,248.f)/Life->Pace());
        }
        if(Phase==EDisasterPhase::Docked&&Remaining()<=0.f&&Life->PermitVacuum()&&State&&State->Mission!=7&&State->Mission!=8&&State->Mission!=9)
            StartWarning(bQuick?3.f:5.f);
        else if(Phase==EDisasterPhase::Warning&&Remaining()<=0.f)
        {
            Plan();
            const bool West=!Path.IsEmpty()&&KitchenVisit::InRoom(Path.Last());
            Enter(EDisasterPhase::Cleaning,bQuick?27.f:FMath::FRandRange(West?76.f:59.f,99.f));
        }
        else if(Phase==EDisasterPhase::Cleaning&&Remaining()<=0.f)ReturnToDock();
        // Bound the distance travelled between capsule/catch tests when
        // shader compilation or network loading stalls a frame.
        float Left=FMath::Min(Dt,.25f);
        while(Left>0.f && (Phase==EDisasterPhase::Cleaning || Phase==EDisasterPhase::Returning))
        {
            const float Step=FMath::Min(Left,1.f/30.f);
            Drive(Step);
            if(Phase==EDisasterPhase::Cleaning||Phase==EDisasterPhase::Returning)Suction(Step);
            Left-=Step;
        }
    }
    else if(!Destination.IsNearlyZero())
    {
        const FVector P=bReceived?FMath::VInterpTo(GetActorLocation(),Destination,Dt,22.f):Destination;
        const FRotator Yaw(0,Heading,0);
        SetActorLocationAndRotation(P,bReceived?FMath::RInterpTo(GetActorRotation(),Yaw,Dt,22.f):Yaw);
        bReceived=true;
    }
    if(GetNetMode()!=NM_DedicatedServer){Effects(Dt);AnimateChamber();}
}

void ADisasterManager::EndPlay(const EEndPlayReason::Type Reason)
{
    if(HasAuthority()&&Reason==EEndPlayReason::Destroyed)
        while(!Passengers.IsEmpty())Release(Passengers.Num()-1);
    Super::EndPlay(Reason);
}
