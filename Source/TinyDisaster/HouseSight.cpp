#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyController.h"
#include "FieldPack.h"
#include "PopDevices.h"
#include "KitchenLife.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

bool UHouseLife::ClearSight(FVector A,FVector B,const ATinyCharacter* Target) const
{
    // WorldStatic alone misses drawers, doors, luggage and movable furniture.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseSight),false,Target);
    FCollisionObjectQueryParams Objects(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    return !GetWorld()->LineTraceTestByObjectType(A,B,Objects,Query);
}

float UHouseLife::FootNoise(const ATinyCharacter* Hero) const
{
    if(!Hero||!Hero->CanAct())return 0.f;
    const auto* Move=Hero->GetCharacterMovement();
    if(!Move->IsMovingOnGround())return 0.f;
    const FVector P=Hero->GetActorLocation();
    const auto* Floor=Move->CurrentFloor.HitResult.GetComponent();
    const bool Rug=P.Z<240&&((P.X>-2916&&P.X<3888&&P.Y>-4068&&P.Y<3744)
        ||(P.X>-21014&&P.X<-15577&&P.Y>-6969&&P.Y<-2232)||ATinyState::AtBase(P));
    const bool Soft=Rug||(P.Y<-5000&&P.X>-4300&&P.X<3600&&P.Z>1300);
    const float Response=Floor&&Floor->IsSimulatingPhysics()?1.42f:Soft?.31f:
        (UKitchenLife::Inside(P)&&P.Z<240?1.22f:1.f);
    const float Stealth=Hero->Pack?Hero->Pack->StealthFactor():1.f;
    return FMath::Min(1.35f,float(Hero->GetVelocity().Size2D()/520.)*Response*
        (Hero->bIsCrouched?.34f:1.f)*Stealth*(Hero->Carry?1.15f:1.f));
}

float UHouseLife::Illumination(FVector P) const
{
    if(ATinyState::AtBase(P))return 1.f;
    const float Dusk=Night();
    const bool Power=!Active(EHouseEvent::Blackout);
    const bool Kitchen=UKitchenLife::Inside(P);
    const auto* Galley=Robot()->Kitchen.Get();
    // Sample authored pools in world space. This works on a headless server
    // and does not depend on effects quality, GPU readback or camera exposure.
    float Light=.10f+.84f*(1.f-Dusk);
    auto Pool=[&](FVector Source,double Radius,float Brightness)
    {
        const float A=1.f-float(FVector::DistSquared(P,Source)/(Radius*Radius));
        if(A>0.f&&Brightness>0.f&&ClearSight(P,Source))Light+=Brightness*A*A;
    };
    if(Kitchen)
    {
        Pool({-43000,440,4900},13400,.32f*Dusk);
        if(Power&&Galley->On(EKitchenDevice::Lamp))Pool({-43600,-2250,5680},10500,.74f);
        if(Power&&Galley->On(EKitchenDevice::Fridge))Pool({-49900,-9740,3510},4700,.73f);
        if(Power&&Galley->On(EKitchenDevice::Stove))Pool({-41200,-10680,3540},2400,.31f);
    }
    else
    {
        Pool({5950,0,5030},13000,.38f*Dusk);
        Pool({-18360,-7200,4960},13100,.35f*Dusk);
        if(Power&&Devices.IsValid())
        {
            if(Devices->LightOn)
                for(const FVector Source:{FVector(5202,-6674,5310),FVector(-16092,6858,4536),
                    FVector(-14472,-5544,4248),FVector(-9648,0,6984),FVector(-27468,0,6984)})
                    Pool(Source,11600,.72f);
            if(Devices->TVOn)Pool({299,6880,3654},9850,.52f);
            if(Devices->Monitor(Now()))Pool({-18355,5610,3500},4060,.53f);
        }
    }
    if(Sheltered(P))Light*=.22f;
    return FMath::Min(1.f,Light+UFieldPack::AreaLight(GetWorld(),P));
}

float UHouseLife::Awareness(const ATinyCharacter* Hero,bool bCat) const
{
    if(!IsValid(Hero)||!Suspicion.IsValidIndex(Hero->Seat))return 0.f;
    const uint16 Pair=Suspicion[Hero->Seat];
    return float(bCat?Pair&255:Pair>>8)/255.f;
}

uint8 UHouseLife::Threat(const ATinyCharacter* Hero,bool bCat) const
{
    const uint8 Code=bCat?AnimalThreat:HumanThreat;
    return IsValid(Hero)&&(Code&7)==Hero->Seat+1?Code>>3:0;
}

void UHouseLife::MarkThreat(const ATinyCharacter* Hero,bool bCat,uint8 State)
{
    uint8& Code=bCat?AnimalThreat:HumanThreat;
    uint8 Next=State&&Hero?uint8((State<<3)|(1+Hero->Seat)):0;
    if(Code!=Next){Code=Next;Sync();}
}

bool UHouseLife::ExposedPlayer(const ATinyCharacter* Hero,double T) const
{
    if(!IsValid(Hero)||Hero->Seat>=4||!Hero->GetController()||Hero->IsDown()||Hero->Carrier||
        Robot()->IsTrapped(Hero)||Hero==Pinned||Protection.FindRef(Hero)>T)return false;
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(!Match||!Match->Round||bInMenu||Match->bLobby||Match->DeliveredMask==7)return false;
    if(const auto* PC=Cast<ATinyController>(Hero->GetController()))
    {
        // A remote client's film is local. Allow the whole opening, including
        // the late-entry margin, without accepting a client-supplied immunity flag.
        if(PC->InIntro()||(!PC->IsLocalController()&&Match->Mission==10&&
            Match->Round==1&&T-Match->StartedAt<44.))return false;
    }
    return !Sheltered(Hero->GetActorLocation());
}

bool UHouseLife::Suspect(const ATinyCharacter* Hero,bool bCat) const
{
    const double T=Now();
    // A climber or an explorer on furniture is visible even if out of reach.
    // Contact needs a separate reach check both at windup and at impact.
    if(!ExposedPlayer(Hero,T))return false;
    const auto& Record=Attention[Hero->Seat];
    return Record.Player.Get()==Hero&&T-(bCat?Record.LastCat:Record.LastResident)<.245;
}

void UHouseLife::Observe(double T)
{
    if(T-LastObservation<.115)return;
    const float Dt=float(FMath::Clamp(T-LastObservation,0.,.25));
    LastObservation=T;
    const bool Seated=(OwnerTrip.Pose>=2&&OwnerTrip.Pose<=4)||KitchenVisit::Seated(OwnerTrip.Pose);
    const FVector OwnerAt=OwnerTrip.Point(T),CatAt=Cat.Point(T);
    const FVector Facing=FRotator(0,KitchenVisit::Serving(OwnerTrip.Pose)?MealYaw(T):OwnerTrip.Yaw,0).Vector();
    const FVector Nose=FRotator(0,Cat.Yaw,0).Vector();
    const FVector Eye=OwnerAt+FVector(0,0,Seated?4250.:5660.)+Facing*(Seated?825.:155.);
    const FVector Muzzle=CatAt+FVector(0,0,Cat.Pose==2?370.:740.)+Nose*380.;
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    const float Vigilance=1.f+.14f*State->RunPlan.Risk;
    float HumanRank=0.f,CatRank=0.f;
    ATinyCharacter* Focus=nullptr;
    CatFocus.Reset();
    uint16 Slots[4]={};
    bool Seen[4]={};
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        const int Seat=It->Seat;
        if(Seat>=4||!It->GetController()||It->IsDown()||It->Carrier)continue;
        if(Robot()->IsTrapped(*It))
        {
            // Mirror the vacuum's release grace without reading its private
            // passenger timer. A returning player can get clear of the intake.
            Protection.Add(*It,T+5.);
            continue;
        }
        Seen[Seat]=true;
        FAttention& Record=Attention[Seat];
        if(Record.Player.Get()!=*It){Record=FAttention{};Record.Player=*It;}
        const FVector P=It->GetActorLocation();
        const bool Exposed=ExposedPlayer(*It,T);
        const float Light=Exposed?Illumination(P):0.f;
        const float Torch=It->Pack&&It->Pack->bLight?It->Pack->BeamPower():0.f;
        const float LampBoost=FMath::Max(Light,Torch*1.55f);
        const float NoiseGain=FootNoise(*It);
        const float Motion=FMath::Min(1.f,float(It->GetVelocity().Size2D()/640.));
        auto Meter=[&](bool AnimalEye,float& Value,double& LastSeen)
        {
            const FVector Offset=P-(AnimalEye?CatAt:OwnerAt);
            const double Distance=Offset.Size2D();
            const double Range=AnimalEye?(Active(EHouseEvent::Alert)?7240.:5300.):8150.;
            const bool Close=Distance<(AnimalEye?1630.:(Seated?2600.:1890.));
            const bool Awake=AnimalEye?(Cat.Pose!=255&&(Cat.Pose!=2||Close||NoiseGain>.5f)):
                (Present()&&(OwnerAt.X>-33200.||KitchenVisit::OnRoute(OwnerAt)));
            const double Dot=FVector::DotProduct(AnimalEye?Nose:Facing,Offset.GetSafeNormal2D());
            // Peripheral motion can draw a glance. Even a stationary player at
            // the feet is conspicuous; the occlusion ray is never bypassed.
            const bool Tracking=AnimalEye?Prey.Get()==*It:Quarry.Get()==*It;
            const bool InField=Close||Dot>(Tracking?-.36:(AnimalEye?.12:.27))-NoiseGain*.27;
            const bool Visible=Awake&&Exposed&&Distance<Range&&InField&&
                ClearSight(AnimalEye?Muzzle:Eye,P+FVector(0,0,24),*It);
            const float Proximity=1.f-float(Distance/Range);
            if(Visible)
            {
                const float Sight=AnimalEye?FMath::Max(.49f+.26f*Motion,LampBoost):LampBoost;
                const float Salience=Close?FMath::Max(.87f,Sight):Sight;
                const float Posture=It->bIsCrouched?(Close?.64f:.30f):1.f;
                const float Gain=(.17f+.79f*Proximity*Proximity+(Close?.62f:0.f)+(AnimalEye?.58f:.24f)*NoiseGain+.11f*Motion)
                    *Salience*Posture*(AnimalEye?1.16f:1.f)*Vigilance;
                Value=FMath::Min(1.f,Value+Dt*Gain);
                LastSeen=T;
                if(Tracking)(AnimalEye?LastAnimalSight:LastHumanSight)=P;
            }
            else if(T-LastSeen>.52)Value=FMath::Max(0.f,Value-Dt*(Exposed?.19f:.39f));
            if(!Awake&&(!AnimalEye||Cat.Pose==255))Value=0.f;
            if(!Visible||Value<.16f)return;
            const float Rank=Value+.20f*Proximity+(Value>=1.f?1.f:0.f)+(Tracking?1.5f:0.f);
            if(AnimalEye&&Rank>CatRank){CatRank=Rank;CatFocus=*It;}
            if(!AnimalEye&&Rank>HumanRank){HumanRank=Rank;Focus=*It;}
        };
        Meter(false,Record.Resident,Record.LastResident);
        Meter(true,Record.Animal,Record.LastCat);
        Slots[Seat]=uint16((FMath::RoundToInt(Record.Resident*255.f)<<8)|FMath::RoundToInt(Record.Animal*255.f));
    }
    Watched=Focus;
    Suspicion.SetNumZeroed(4);
    for(int I=0;I<4;++I)
    {
        if(!Seen[I])Attention[I]=FAttention{};
        Suspicion[I]=Slots[I];
    }
}
