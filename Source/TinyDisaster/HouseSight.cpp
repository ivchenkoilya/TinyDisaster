#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyController.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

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
    const FCollisionObjectQueryParams Static(ECC_WorldStatic);
    const float Light=Active(EHouseEvent::Blackout)?.32f:1.f-.48f*Night();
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
        const float LampBoost=It->Pack&&It->Pack->bLight?1.55f:Light;
        const float NoiseGain=FMath::Clamp(float(It->GetVelocity().Size2D()/510.),0.f,1.f);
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
                !GetWorld()->LineTraceTestByObjectType(AnimalEye?Muzzle:Eye,P+FVector(0,0,24),Static);
            const float Proximity=1.f-float(Distance/Range);
            if(Visible)
            {
                const float Salience=Close?FMath::Max(.87f,LampBoost):LampBoost;
                const float Posture=It->bIsCrouched?(Close?.64f:.30f):1.f;
                const float Gain=(.17f+.79f*Proximity*Proximity+(Close?.62f:0.f)+.38f*NoiseGain)
                    *Salience*Posture*(AnimalEye?1.16f:1.f);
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
