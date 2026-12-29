#include "HouseLife.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "DisasterManager.h"
#include "KitchenLife.h"
#include "NightFauna.h"
#include "FieldPack.h"
#include "EngineUtils.h"

// One continuous clock. A new itinerary changes the departure, never the speed.
// Both ends evaluate at the server time; no minute-by-minute replication.
float UHouseLife::SolarMinute() const
{
    if(bPreviewNight)return 15.f;
    if(bInMenu)return 920.f;
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby)return 360.f;
    const auto& Override=State->HostClock;
    if(Override.Round==State->Round)
        return float(FMath::Fmod(Override.Minute+.75*Override.Rate*FMath::Max(0.,Now()-Override.Epoch),1440.));
    const int32 Start=State->RunPlan.StartMinute<0?360:State->RunPlan.StartMinute;
    return float(FMath::Fmod(Start+.75*FMath::Max(0.,Now()-State->StartedAt),1440.));
}
int UHouseLife::MinutesOfDay() const {return FMath::FloorToInt(SolarMinute())%1440;}
ESunPhase UHouseLife::PhaseOfDay() const
{
    const int M=MinutesOfDay();
    if(M<300||M>=1260)return ESunPhase::Night;
    if(M<390)return ESunPhase::Dawn;
    if(M<600)return ESunPhase::Morning;
    if(M<1020)return ESunPhase::Day;
    if(M<1170)return ESunPhase::Evening;
    return ESunPhase::Twilight;
}
float UHouseLife::Night() const
{
    const float M=SolarMinute();
    return 1.f-FMath::SmoothStep(300.f,390.f,M)+FMath::SmoothStep(1100.f,1260.f,M);
}

bool UHouseLife::MayEscalate() const
{
    return !bNeedsBreak&&!InRecovery()&&!bHadIncident&&!Disturbance()&&
        Robot()->Kitchen->Incident.Kind==EKitchenEvent::Calm&&
        Robot()->Phase==EDisasterPhase::Docked&&Alert.Kind==EHouseEvent::Quiet;
}

void UHouseLife::Direct(const ATinyState* State,double T)
{
    if(T<NextSample)return;
    const float Step=NextSample>0?FMath::Clamp(float(T-NextSample+.45),0.f,.9f):0.f;
    NextSample=T+.45;
    int Crew=0,OutsideCount=0,Critical=0;
    float Fatigue=0.f;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(!It->GetController()||It->Seat>=4)continue;
        ++Crew;
        if(ATinyState::AtBase(It->GetActorLocation()))continue;
        ++OutsideCount;
        if(It->IsDown()||Robot()->IsTrapped(*It)||It->Health<=22.f)++Critical;
        Fatigue+=1.f-FMath::Clamp(It->Health*.01f,0.f,1.f);
    }
    bool Hunting=false;
    for(TActorIterator<ANightFauna> It(GetWorld());It;++It){Hunting=It->Hunting();break;}
    const bool Chased=Hunting||AnimalThreat||HumanThreat||Pinned;
    const bool Incident=Chased||Alert.Kind!=EHouseEvent::Quiet||
        Robot()->Phase!=EDisasterPhase::Docked||Robot()->Kitchen->Incident.Kind!=EKitchenEvent::Calm;
    const float Tired=Fatigue/FMath::Max(1,Crew);
    const bool Carrying=State->Mission==ATinyState::Extraction||State->Mission==ATinyState::SearchParty;
    EventRate=(.83f+.34f*Night()+.06f*FMath::Max(0,Crew-1)+.20f*State->RunPlan.Tempo)
        *(1.f-.42f*Tired)*(Carrying?.85f:1.f);
    EventRate=FMath::Clamp(EventRate,.52f,1.75f);
    // After a struggle, defer optional incidents. Contract windows, deliberate
    // interactions and an already committed reach are handled by their owners.
    if(bHadIncident&&!Incident)
    {
        RecoveryEnd=T+FMath::FRandRange(27.f,48.f)/EventRate;
        QuietUntil=FMath::Max(QuietUntil,RecoveryEnd);
    }
    bHadIncident=Incident;
    bNeedsBreak=Critical>0||OutsideCount==0;
    const bool Rest=T<RecoveryEnd||bNeedsBreak;
    const float Target=Incident?(Chased||Active(EHouseEvent::Cleaning)||Robot()->Kitchen->IsFlooded()?1.f:.76f):
        (Rest||T<QuietUntil?.04f:(Present()?.59f:.38f));
    Stress=FMath::FInterpConstantTo(Stress,Target,Step,Incident?.21f:.14f);
    const EPressure Next=Incident?(Stress>.86f?EPressure::Peak:EPressure::Danger):
        (Rest?EPressure::Rest:(Stress>.22f?EPressure::Rising:EPressure::Calm));
    if(Next!=Pressure)
    {
        // Give the first ambient event a chance to precede a second visit.
        if(Next==EPressure::Rising&&!Present()&&State->Mission!=6)
            NextEvent=FMath::Min(NextEvent,T+FMath::FRandRange(12.f,32.f)/EventRate);
        Pressure=Next;
    }
    if(Next==EPressure::Peak)SafeUntil=FMath::Max(SafeUntil,T+1.);
    if(T>=NextDecoy)
    {
        NextDecoy=T+.45;
        FVector TargetPoint=FVector::ZeroVector;
        if(UFieldPack::Decoy(GetWorld(),Cat.Point(T)+FVector(0,0,230),TargetPoint))
        {
            Hear(TargetPoint,true);
            NextDecoy=T+3.4;
        }
    }
    if(T>=NextCreak&&Night()>.42f&&!Incident&&OutsideCount&&!Rest)
    {
        const FVector Places[]={{-2700,-4100,1290},{-18300,3780,1320},{-7280,-3180,1210},
            {-42300,-2730,2170},{-45300,-9620,2250}};
        Cue(FMath::RandBool()?4:3,Places[FMath::RandHelper(UE_ARRAY_COUNT(Places))]);
        NextCreak=T+FMath::FRandRange(21.f,47.f)/EventRate;
    }
}
