#include "FieldPack.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"

namespace AfterDarkGear
{
    double Clock(UWorld* World)
    {
        const auto* State=World->GetGameState();
        return State?State->GetServerWorldTimeSeconds():World->GetTimeSeconds();
    }

    bool Clear(UWorld* World,FVector A,FVector B)
    {
        FCollisionObjectQueryParams Solid(ECC_WorldStatic);
        Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
        Solid.AddObjectTypesToQuery(ECC_PhysicsBody);
        return !World->LineTraceTestByObjectType(A,B,Solid);
    }

    float Radius(uint8 Id,uint8 Grade)
    {
        return Id==UFieldPack::Lantern?1450.f+320.f*Grade:630.f;
    }

    float Seconds(uint8 Id,uint8 Grade)
    {
        if(Id==UFieldPack::Rattle)return 7.f+3.f*Grade;
        if(Id==UFieldPack::Beacon)return 90.f+45.f*Grade;
        return 75.f;
    }
}

int UFieldPack::LampSlot() const
{
    if(bLight&&Flashlight(At(LitSlot)))return LitSlot;
    for(uint8 Id:{uint8(Searchlight),uint8(2)})
        if(const int Slot=WorkingSlot(Id);Slot>=0)return Slot;
    const int Pro=Cells.Find(uint8(Searchlight));
    return Pro>=0?Pro:Cells.Find(uint8(2));
}

float UFieldPack::BeamPower() const
{
    const auto* H=OwnerHero();
    if(!bLight||!GlowCharge||!H->CanAct()||H->Casualty||H->Carry||H->bGliding)return 0.f;
    const double T=AfterDarkGear::Clock(GetWorld());
    if(Rowing(T)||Winding(T))return 0.f;
    if(GlowCharge>=18)return 1.f;
    // A dipping, irregular filament, never a full-screen strobe. Each peer
    // samples the same voltage envelope without replicating a float per frame.
    const float V=GlowCharge/18.f;
    const double Phase=T*4.5+1.7*H->Seat;
    const float Sag=FMath::SmoothStep(.34f,1.f,float(.69*FMath::Sin(Phase)+.31*FMath::Cos(Phase*1.67)));
    return (.16f+.84f*V)*(1.f-.77f*(1.f-V)*Sag);
}

void UFieldPack::ServerBattery_Implementation(bool Pass,uint8 Expected,uint8 Slot,bool SwitchOn)
{
    const double Now=GetWorld()->GetTimeSeconds();
    if(!Allowed()||(Now<NextAction&&!GetWorld()->IsPaused())||!Spares||Spares!=Expected)return;
    if(Pass)
    {
        auto* Mate=Neighbor(true);
        if(!Mate||!Mate->Pack->Allowed()||!Mate->Pack->Fits(DryCell))return;
        --Spares;
        ++Mate->Pack->Spares;
        Commit();
        Mate->Pack->Commit();
        Mate->Pack->Cue(DryCell);
    }
    else
    {
        if(!Flashlight(At(Slot))||HealthAt(Slot)==100||(SwitchOn&&HealthAt(Slot)))return;
        --Spares;
        Condition[Slot]=100;
        LampSeconds=0.f;
        if(SwitchOn){LitSlot=Slot;bLight=true;}
        Commit();
    }
    Cue(DryCell);
    NextAction=Now+.5;
}

void UFieldPack::SeedBatteries(UWorld* World)
{
    if(!World||World->GetNetMode()==NM_Client)return;
    const auto* State=World->GetGameState<ATinyState>();
    if(!State)return;
    // The first call runs inside GameMode::BeginPlay. Wait until the living
    // room has registered all of its walkable collision surfaces as well.
    if(World->GetTimeSeconds()<=0.)
    {
        FTimerHandle Initial;
        World->GetTimerManager().SetTimer(Initial,FTimerDelegate::CreateWeakLambda(World,[World,Round=State->Round]()
        {
            const auto* Current=World->GetGameState<ATinyState>();
            if(Current&&Current->Round==Round)UFieldPack::SeedBatteries(World);
        }),.18f,false);
        return;
    }
    for(TActorIterator<AFieldDrop> It(World);It;++It)
        if(It->Kind==DryCell||It->ActiveUntil>0.)It->Destroy();

    // Desk, radio, TV stand, the reading nook, kitchen scale and kickboards.
    // Anchor height is the expected supporting surface. A shelf in between
    // cannot silently change the pickup route.
    const FVector Living[]={{1100,-1280,1350},{-14440,-4480,1982},{-27380,-5900,1645},
        {-19650,3430,0},{-16250,3160,0},{-29400,1750,0},{-590,5010,0},
        {-4800,-3970,0},{-21130,-345,0},{-18280,30,0},{-12740,890,0},{-6900,-2020,0}};
    const FVector Kitchen[]={{-38900,-4300,0},{-41830,-10600,0},{-37850,-10500,0},
        {-43000,-2940,2700},{-46500,-10300,3240},{-40300,-10600,0},{-45640,-7140,0},{-38550,-2280,0}};
    FRandomStream Rng(State->RunPlan.Seed?State->RunPlan.Seed:State->Round);
    const int Limit=FMath::Clamp(4-int(State->RunPlan.Scarcity)+int(State->RunPlan.Crew)/3,2,5);
    auto Scatter=[&](TArrayView<const FVector> Candidates)
    {
        int Placed=0;
        TArray<FVector> Remaining(Candidates.GetData(),Candidates.Num());
        while(Placed<Limit&&Remaining.Num())
        {
            const int Index=Rng.RandHelper(Remaining.Num());
            const FVector Anchor=Remaining[Index];
            Remaining.RemoveAtSwap(Index);
            const FVector Trial=Anchor+FVector(Rng.FRandRange(-120.f,120.f),Rng.FRandRange(-120.f,120.f),0);
            FHitResult Floor;
            if(!World->LineTraceSingleByObjectType(Floor,Trial+FVector(0,0,105),Trial-FVector(0,0,60),
                FCollisionObjectQueryParams(ECC_WorldStatic))||Floor.bStartPenetrating||Floor.ImpactNormal.Z<.96)continue;
            if(World->OverlapBlockingTestByChannel(Floor.ImpactPoint+FVector(0,0,109),FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeBox(FVector(84,84,104))))continue;
            if(AFieldDrop::Place(World,DryCell,Floor.ImpactPoint+FVector(0,0,80),State->Round))++Placed;
        }
        return Placed;
    };
    const int SittingRoom=Scatter(Living);
    const int Galley=Scatter(Kitchen);
    UE_LOG(LogTemp,Display,TEXT("TD batteries round=%d lounge=%d kitchen=%d"),State->Round,SittingRoom,Galley);
}

float UFieldPack::Absorb(float Damage)
{
    if(!GetOwner()->HasAuthority()||Damage<=0.f||ShellSlot<0)return Damage;
    const float Saved=FMath::Min(Damage*(24+8*Rank(Shell))/100.f,HealthAt(ShellSlot)*.5f);
    if(WearSlot(ShellSlot,FMath::CeilToInt(Saved*2.f)))
    {
        Cue(Shell);
        Commit();
    }
    return Damage-Saved;
}

bool UFieldPack::CanUseNightTool(uint8 Id) const
{
    auto* H=OwnerHero();
    if(!NightTool(Id)||!H->CanAct()||H->Casualty||H->bGliding)return false;
    if(Id==Shell||Id==Felt||Id==Searchlight)return true;
    return !H->Carry&&H->GetCharacterMovement()->IsMovingOnGround()&&!Afloat()&&
        !Deployed[Id-Lantern].IsValid();
}

bool UFieldPack::UseNightTool(uint8 Cell,uint8 Id)
{
    if(!CanUseNightTool(Id))return false;
    if(Id==Shell){ShellSlot=ShellSlot==Cell?INDEX_NONE:Cell;return true;}
    if(Id==Felt){FeltSlot=FeltSlot==Cell?INDEX_NONE:Cell;return true;}
    if(Id<Lantern||Id>Rattle)return false;
    const auto* H=OwnerHero();
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    const FVector From=H->GetActorLocation();
    const FVector Aim=FRotator(0,H->GetBaseAimRotation().Yaw,0).Vector();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(TinyDeploy),false,H);
    AFieldDrop* Pod=nullptr;
    for(double Reach=Id==Rattle?810.:126.;Reach>=120.;Reach-=135.)
    {
        const FVector Spot=From+Aim*Reach;
        if(GetWorld()->SweepTestByChannel(From,Spot,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(24),Query))continue;
        Pod=AFieldDrop::Place(GetWorld(),Id,Spot,State->Round);
        if(Pod)break;
    }
    if(!Pod)return false;
    Deployed[Id-Lantern]=Pod;
    Pod->Grade=Rank(Id);
    const float Duration=AfterDarkGear::Seconds(Id,Pod->Grade);
    Pod->ActiveUntil=State->GetServerWorldTimeSeconds()+Duration;
    if(Id==Beacon)Pod->SetActorRotation((ATinyState::Crate()-Pod->GetActorLocation()).GetSafeNormal2D().Rotation());
    Pod->SetLifeSpan(Duration);
    Pod->ShowItem();
    Pod->ForceNetUpdate();
    WearSlot(Cell,Id==Lantern?25:Id==Beacon?20:34);
    return true;
}

float UFieldPack::AreaLight(UWorld* World,FVector Point)
{
    const double Now=AfterDarkGear::Clock(World);
    float Value=0.f;
    for(TActorIterator<AFieldDrop> It(World);It;++It)
    {
        if(It->ActiveUntil<=Now||(It->Kind!=Lantern&&It->Kind!=Beacon))continue;
        const FVector Source=It->GetActorLocation()+FVector(0,0,It->Kind==Lantern?14.:48.);
        const float Range=AfterDarkGear::Radius(It->Kind,It->Grade);
        const float U=1.f-float(FVector::DistSquared(Source,Point))/(Range*Range);
        if(U>0.f&&AfterDarkGear::Clear(World,Source,Point))Value+=(It->Kind==Lantern?.85f:.23f)*U*U;
    }
    return FMath::Min(Value,1.f);
}

bool UFieldPack::Decoy(UWorld* World,FVector Listener,FVector& Target)
{
    const double Now=AfterDarkGear::Clock(World);
    double Best=2600.*2600.;
    bool Audible=false;
    for(TActorIterator<AFieldDrop> It(World);It;++It)
    {
        if(It->Kind!=Rattle||It->ActiveUntil<=Now)continue;
        const FVector Source=It->GetActorLocation()+FVector(0,0,12);
        const double D=FVector::DistSquared(Listener,Source);
        if(D<Best&&AfterDarkGear::Clear(World,Source,Listener))
        {
            Target=Source;
            Audible=true;
            Best=D;
        }
    }
    return Audible;
}

void AFieldDrop::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!Kind||!ActiveUntil||GetNetMode()==NM_DedicatedServer)return;
    const double Left=ActiveUntil-AfterDarkGear::Clock(GetWorld());
    const bool Signal=Kind==UFieldPack::Beacon;
    const double Age=AfterDarkGear::Seconds(Kind,Grade)-Left;
    if(Signal||Kind==UFieldPack::Lantern)
    {
        if(!Glow)
        {
            Glow=NewObject<UPointLightComponent>(this);
            Glow->SetupAttachment(Visual);
            Glow->SetRelativeLocation(FVector(0,0,Signal?48.:14.));
            Glow->SetCastShadows(false);
            Glow->SetLightColor(Signal?FLinearColor(.14f,.88f,1.f):FLinearColor(1.f,.58f,.22f));
            Glow->SetAttenuationRadius(AfterDarkGear::Radius(Kind,Grade));
            Glow->RegisterComponent();
        }
        const float Pulse=Signal?.18f+.82f*FMath::Pow(FMath::Max(0.f,float(FMath::Cos(Age*3.14))),4.f):1.f;
        Glow->SetIntensity((Signal?3500.f:16600.f)*Pulse*FMath::Clamp(float(Left),0.f,1.f));
    }
    if((Signal||Kind==UFieldPack::Rattle)&&Left>0.)
    {
        const int32 Beat=FMath::FloorToInt(Age/(Signal?4.:.84));
        if(Beat>=0&&Beat!=LastPulse)
        {
            LastPulse=Beat;
            TinyAudio::At(this,Signal?TEXT("Confirm"):TEXT("Ratchet"),Signal?.26f:.83f,Signal?1.32f:1.16f);
            if(!Signal)TinyAudio::At(this,TEXT("KitchenCutlery"),.39f,.9f);
        }
    }
}
