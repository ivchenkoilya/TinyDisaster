#include "AfterDarkRuns.h"
#include "TinyMode.h"
#include "ContractDeck.h"
#include "TinyCharacter.h"
#include "TinyController.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "EngineUtils.h"

const TCHAR* FTDRunRules::Name() const
{
    static const TCHAR* Names[]={TEXT("NORMAL"),TEXT("HARD"),TEXT("NIGHTMARE"),TEXT("CUSTOM")};
    return Names[FMath::Min<int>(Difficulty,3)];
}

const TCHAR* FTDOffer::Title(bool English) const
{
    if(Card==4)return English?TEXT("The First Experiment"):TEXT("Первый эксперимент");
    if(Card&&Main==ATinyState::KitchenChip)return English?TEXT("Repair the relay"):TEXT("Починить реле");
    return ATinyState::Title(Main,English);
}

FString FTDOffer::Forecast(bool English) const
{
    const TCHAR* En[]={TEXT("Unsettled"),TEXT("Wind"),TEXT("Falling objects"),TEXT("Vacuum"),TEXT("Cat"),TEXT("Blackout")};
    const TCHAR* Ru[]={TEXT("Переменно"),TEXT("Ветер"),TEXT("Падение вещей"),TEXT("Уборка"),TEXT("Кот"),TEXT("Без света")};
    const TCHAR* Room=Main>=ATinyState::KitchenChip?(English?TEXT("Kitchen"):TEXT("Кухня")):(English?TEXT("Lounge"):TEXT("Гостиная"));
    FString Line=FString::Printf(TEXT("%s   ·   %02d:%02d   ·   %s   ·   %s ×%d"),
        Room,StartMinute/60,StartMinute%60,(English?En:Ru)[FMath::Min<int>(Hazard,5)],
        English?TEXT("Crew"):TEXT("Группа"),Crew);
    if(Limit)Line+=TEXT("   ·   ")+FString::FromInt(Limit/60)+(English?TEXT(" min"):TEXT(" мин"));
    return Line;
}

FHideoutCost FTDOffer::Pay(bool Bonus) const
{
    FHideoutCost Value=Hideout::Payout(Main,Bonus);
    if(Card)
    {
        // A leg budget prevents a short generated job paying the full
        // eight-stage open circuit prize. Include extraction only once.
        const int N=Steps.Num()-1;
        const int Extra=(Card==3?40:0)+(Card==1?20:0)+15*(Crew-1);
        Value={85+50*N+Extra,4+2*N,N>=3||Card==4?1:0,165+100*N+2*Extra};
        if(Bonus){Value.Crumbs+=55;Value.Scrap+=3;Value.XP+=90;}
    }
    const int Pct=100+10*(Risk+Tempo+Scarcity);
    Value.Crumbs=Value.Crumbs*Pct/100;
    Value.Scrap=Value.Scrap*Pct/100;
    Value.XP=Value.XP*Pct/100;
    if(Grade()==2)++Value.Core;
    return Value;
}

FHideoutCost FTDRunPlan::Settlement(bool Bonus) const
{
    if(Failed)return {};
    auto Payoff=Pay(Bonus);
    Payoff.Crumbs-=FMath::Min(Payoff.Crumbs/2,15*Grade()*Deaths);
    return Payoff;
}

FTDOffer AfterDark::Generate(int32 Seed,uint8 Card,const TDContracts::FCrew& Crew,const FTDRunRules& Draft)
{
    using S=ATinyState;
    FTDOffer O;
    static_cast<FTDRunRules&>(O)=Draft;
    O.Seed=Seed;
    O.Crew=Crew.Count;
    O.Card=Card;
    FRandomStream Dice(Seed);
    O.Optional=Dice.RandRange(0,2);
    if(O.Optional==1&&!Crew.bHasLamp)O.Optional=0;
    const uint8 Weather[]={uint8(EHouseEvent::Wind),uint8(EHouseEvent::Falling),
        uint8(EHouseEvent::Cleaning),uint8(EHouseEvent::Blackout)};
    O.Hazard=Weather[Dice.RandHelper(UE_ARRAY_COUNT(Weather))];
    if(Card==4)
    {
        O.Main=S::KitchenChip;
        O.StartMinute=18*60;
        O.Steps={S::ReadMeter,S::KitchenChip,S::AmbientProbe,S::Extraction};
        return O;
    }

    // Alternate rooms on the first two cards. Timed paths avoid gates
    // that require a particular event or a visit from the resident.
    const bool Kitchen=Card==1?(Seed&64)!=0:Card==2&&(Seed&64)==0;
    O.StartMinute=Card==1?Dice.RandRange(22*4,23*4+3)*15:
        Card==2?Dice.RandRange(6*4,15*4)*15:Dice.RandRange(16*4,20*4)*15;
    TArray<uint8> Pool;
    if(Kitchen)
    {
        Pool={S::KitchenChip,S::PowerHaul};
        if(Card==2)Pool.Add(S::MealWatch);
        if(Crew.bCanClimb)Pool.Add(S::HighSalvage);
        if(Crew.bPockets)Pool.Add(S::MaterialRun);
        if(Crew.bSling||Crew.Count>=2)Pool.Add(S::PowerHaul); // favour shared lifts
        if(Crew.bCold)Pool.Add(S::ColdSurvey);
        if(Crew.bRaft)Pool.Add(S::FloodRescue);
    }
    else
    {
        Pool={1,5,S::SearchParty};
        if(Crew.bPockets)Pool.Add(3);
        if(Crew.bCanClimb)Pool.Add(2);
        if(Card==1)
        {
            Pool.Append({4,6,8});
            if(Crew.bHasLamp)Pool.Add(9);
        }
    }
    O.Main=Pool[Dice.RandHelper(Pool.Num())];
    if(O.Main==9)O.Hazard=uint8(EHouseEvent::Blackout);
    if(O.Main==8)O.Hazard=uint8(EHouseEvent::Wind);
    if(O.Main==4)O.Hazard=uint8(EHouseEvent::Cleaning);
    if(O.Main==5)O.Hazard=uint8(EHouseEvent::Alert);
    if(O.Main==S::ColdSurvey)O.Steps.Add(S::AmbientProbe);
    if(O.Main==S::PowerHaul)O.Steps.Add(S::ReadMeter);
    O.Steps.Add(O.Main==S::FloodRescue?uint8(S::SearchParty):O.Main);
    if(O.Main==S::KitchenChip)O.Steps.Add(S::AmbientProbe);

    TArray<uint8> Extra;
    if(Kitchen)Extra={S::AmbientProbe,S::ReadMeter,S::KitchenChip};
    else
    {
        Extra={1,5,S::SearchParty};
        if(Crew.bCanClimb)Extra.Add(2);
        if(Crew.bPockets)Extra.Add(3);
    }
    for(uint8 Used:O.Steps)Extra.RemoveSingle(Used);
    const int More=O.Grade()+int(Crew.Count>=3);
    for(int I=0;I<More&&!Extra.IsEmpty();++I)
    {
        const int Pick=Dice.RandHelper(Extra.Num());
        O.Steps.Add(Extra[Pick]);
        Extra.RemoveAtSwap(Pick);
    }
    if(Card==3)O.Limit=60*(5+4*O.Steps.Num()-O.Grade());
    O.Steps.Add(S::Extraction);
    return O;
}

void ATinyMode::RefreshOffers()
{
    auto* S=GetGameState<ATinyState>();
    if(!S||!HasAuthority())return;
    auto Crew=TDContracts::ReadCrew(GetWorld());
    Crew.Count=FMath::Clamp(Seats.Num(),1,4);
    auto& P=S->RunPlan;
    // Inventory changes can invalidate a card. Republish only on a change
    // in capability. Seed and contract content stay fixed between scans.
    const auto& D=P.Draft;
    const int Sig=Crew.Signature()|(D.Difficulty<<10)|(D.Risk<<12)|(D.Tempo<<14)|(D.Scarcity<<16);
    if(Sig==OfferSignature&&P.Offers.Num()==3)return;
    OfferSignature=Sig;
    P.Offers.Reset();
    FRandomStream Deck(P.Seed^Sig);
    const uint32 Side=Deck.GetUnsignedInt()&64u;
    for(uint8 I=1;I<=3;++I)
        P.Offers.Add(AfterDark::Generate(int32((Deck.GetUnsignedInt()&~64u)|Side),I,Crew,D));
    S->ForceNetUpdate();
}

bool ATinyMode::ConfigureRun(uint8 Index)
{
    auto* S=GetGameState<ATinyState>();
    if(!S||!HasAuthority()||Index>6)return false;
    auto& D=S->RunPlan.Draft;
    if(Index<4)
    {
        D.Difficulty=Index;
        if(Index<3)D.Risk=D.Tempo=D.Scarcity=Index;
    }
    else
    {
        D.Difficulty=3;
        uint8& Dial=Index==4?D.Risk:Index==5?D.Tempo:D.Scarcity;
        Dial=(Dial+1)%3;
    }
    RefreshOffers();
    return true;
}

bool ATinyMode::ChooseCard(uint8 Card,int32 ExpectedEntry)
{
    auto* S=GetGameState<ATinyState>();
    if(!S||!HasAuthority()||Card<1||Card>4||S->bLobby)return false;
    RefreshOffers();
    if(Card==4&&S->StoryStep!=12)return false;
    const auto& P=S->RunPlan;
    const auto Offer=Card==4?AfterDark::Generate(FMath::Rand(),4,TDContracts::ReadCrew(GetWorld()),P.Draft):P.Offers[Card-1];
    if(ExpectedEntry&&ExpectedEntry!=Offer.Entry())return false;
    const uint8 Route=Offer.Main>=ATinyState::KitchenChip?Offer.Main:uint8(ATinyState::Circuit);
    BeginRun(Route,Offer);
    return true;
}

bool ATinyMode::CheckDeadline()
{
    auto* S=GetGameState<ATinyState>();
    if(!S||S->bLobby||S->DeliveredMask==7)return false;
    auto& P=S->RunPlan;
    const auto Now=GetWorld()->GetTimeSeconds();
    if(!P.Expired(Now))return false;
    P.Failed=true;
    S->DeliveredMask=7;
    S->FinishSeconds=P.Limit;
    PaidRound=S->Round;
    ClearObjectives();
    if(auto* Danger=ADisasterManager::Find(GetWorld()))Danger->ReturnToDock();
    for(const auto& Entry:Seats)
        if(auto* PC=Cast<ATinyController>(Entry.Key.Get());PC&&PC->Visitor.IsValid()&&PC->Profile)
        {
            auto& R=PC->Profile->Personal;
            ++R.FailedRuns;
            R.LastFinds=0;
            R.Crumbs=FMath::Max(0,R.Crumbs-15*P.Grade());
            PC->CommitRecord(2);
        }
    UE_LOG(LogTemp,Display,TEXT("TD deadline expired round=%d grade=%d"),S->Round,P.Grade());
    S->ForceNetUpdate();
    return true;
}
