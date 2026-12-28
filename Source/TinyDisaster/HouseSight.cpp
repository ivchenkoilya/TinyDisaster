#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

float UHouseLife::Awareness(const ATinyCharacter* Hero,bool bCat) const
{
    if(!IsValid(Hero)||!Suspicion.IsValidIndex(Hero->Seat))return 0.f;
    const uint16 Pair=Suspicion[Hero->Seat];
    return float(bCat?Pair&255:Pair>>8)/255.f;
}

void UHouseLife::Observe(double T)
{
    if(T-LastObservation<.115)return;
    const float Dt=float(FMath::Clamp(T-LastObservation,0.,.25));
    LastObservation=T;
    const bool Seated=OwnerTrip.Pose>=2&&OwnerTrip.Pose<=4;
    const FVector OwnerAt=OwnerTrip.Point(T),CatAt=Cat.Point(T);
    const FVector Facing=FRotator(0,OwnerTrip.Yaw,0).Vector();
    const FVector Nose=FRotator(0,Cat.Yaw,0).Vector();
    const FVector Eye=OwnerAt+FVector(0,0,Seated?4250.:5660.)+Facing*(Seated?365.:155.);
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
        if(Seat>=4||!It->GetController()||It->IsDown()||Robot()->IsTrapped(*It)||It->Carrier)continue;
        Seen[Seat]=true;
        FAttention& Record=Attention[Seat];
        if(Record.Player.Get()!=*It){Record=FAttention{};Record.Player=*It;}
        const FVector P=It->GetActorLocation();
        const bool Exposed=!ATinyState::AtBase(P)&&!Sheltered(P);
        const float LampBoost=It->Pack&&It->Pack->bLight?1.55f:Light;
        const float NoiseGain=FMath::Clamp(float(It->GetVelocity().Size2D()/510.),0.f,1.f);
        auto Meter=[&](bool AnimalEye,float& Value,double& LastSeen)
        {
            const FVector Offset=P-(AnimalEye?CatAt:OwnerAt);
            const double Distance=Offset.Size2D();
            const double Range=AnimalEye?(Active(EHouseEvent::Alert)?7240.:5300.):8150.;
            const bool Close=Distance<(AnimalEye?1410.:1720.);
            const bool Awake=AnimalEye?(Cat.Pose!=255&&(Cat.Pose!=2||Close||NoiseGain>.5f)):
                (Present()&&OwnerAt.X>-33200.);
            const double Dot=FVector::DotProduct(AnimalEye?Nose:Facing,Offset.GetSafeNormal2D());
            // Peripheral motion can draw a glance. Even a stationary player at
            // the feet is conspicuous; the occlusion ray is never bypassed.
            const bool InField=Close||Dot>(AnimalEye?.12:.27)-NoiseGain*.27;
            const bool Visible=Awake&&Exposed&&Distance<Range&&InField&&
                !GetWorld()->LineTraceTestByObjectType(AnimalEye?Muzzle:Eye,P+FVector(0,0,24),Static);
            const float Proximity=1.f-float(Distance/Range);
            if(Visible)
            {
                const float Salience=Close?FMath::Max(.87f,LampBoost):LampBoost;
                const float Posture=It->bIsCrouched?(Close?.64f:.30f):1.f;
                const float Gain=(.062f+.52f*Proximity*Proximity+(Close?.47f:0.f)+.33f*NoiseGain)
                    *Salience*Posture*(AnimalEye?1.16f:1.f);
                Value=FMath::Min(1.f,Value+Dt*Gain);
                LastSeen=T;
            }
            else if(T-LastSeen>.52)Value=FMath::Max(0.f,Value-Dt*(Exposed?.19f:.39f));
            if(!Awake&&(!AnimalEye||Cat.Pose==255))Value=0.f;
            if(!Visible||Value<.16f)return;
            const float Rank=Value+.20f*Proximity;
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
    // Interrupt only locomotion, preserving seated and object contacts. Resume
    // from the observed position and retain the old waypoint and stride phase.
    if(!Focus||T<NextLook||Awareness(Focus,false)<.86f||bForced)return;
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDRoutine")))return;
#endif
    if(Seated)
    {
        NextLook=T+7.5;
        Cue(3,OwnerAt);
        return;
    }
    if(OwnerTrip.Pose!=1&&OwnerTrip.Pose!=9)return;
    if(OwnerAt.X< -30000.)return;
    if(OwnerTrip.End()-T>.03)
        Visits.Insert(FVisit{OwnerTrip.To,OwnerTrip.Yaw,OwnerTrip.Pose,float(OwnerTrip.End()-T)},0);
    OwnerTrip.Gait+=float(FVector::Dist2D(OwnerTrip.From,OwnerAt));
    OwnerTrip.From=OwnerTrip.To=OwnerAt;
    OwnerTrip.Yaw=float((Focus->GetActorLocation()-OwnerAt).Rotation().Yaw);
    OwnerTrip.Start=T;
    OwnerTrip.Seconds=FMath::FRandRange(1.85f,3.35f);
    OwnerTrip.Pose=8;
    NextLook=T+9.5;
    AttentionUntil=0.;
    Cue(3,OwnerAt);
    Sync();
}
