#include "TinyMode.h"
#include "PopDevices.h"
#include "ContractDeck.h"
#include "DisasterManager.h"
#include "FieldPack.h"
#include "HouseLife.h"
#include "KitchenLife.h"
#include "TinyCharacter.h"
#include "TinyController.h"
#include "TinyItem.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

namespace TDContracts
{
    FCrew ReadCrew(UWorld* World)
    {
        FCrew Result;
        int32 Players=0;
        for(TActorIterator<ATinyCharacter> It(World);It;++It)
        {
            if(!It->GetController()||It->Seat>=4)continue;
            ++Players;
            // Solo map creation can precede ServerIdentify by a frame.
            // Read the migrated loadout for the very first draw as well.
            const auto* PC=Cast<ATinyController>(It->GetController());
            const auto* Mode=World->GetAuthGameMode<ATinyMode>();
            if(World->GetNetMode()==NM_Standalone&&PC&&!PC->Visitor.IsValid()&&Mode&&Mode->Book)
            {
                const auto& R=Mode->Book->Personal;
                if(R.Kit.Num()>=UFieldPack::Slots)
                {
                    for(int32 I=0;I<R.Kit.Num();++I)
                    {
                        if(R.Condition.IsValidIndex(I)&&!R.Condition[I])continue;
                        Result.bCanClimb|=R.Kit[I]==1;
                        Result.bHasLamp|=R.Kit[I]==2||R.Kit[I]==UFieldPack::Searchlight;
                        Result.bCold|=R.Kit[I]==UFieldPack::Foil;
                        Result.bSling|=R.Kit[I]==UFieldPack::Sling;
                        Result.bRaft|=R.Kit[I]==UFieldPack::Sponge;
                        Result.bPockets|=!R.Kit[I];
                    }
                    Result.bAdvanced=Result.bCanClimb&&R.Tiers.IsValidIndex(1)&&R.Tiers[1]>=2;
                    continue;
                }
            }
            Result.bCanClimb|=It->Pack->Has(1);
            Result.bHasLamp|=It->Pack->Has(2)||It->Pack->Has(UFieldPack::Searchlight);
            Result.bCold|=It->Pack->Has(UFieldPack::Foil);
            Result.bSling|=It->Pack->Has(UFieldPack::Sling);
            Result.bRaft|=It->Pack->Has(UFieldPack::Sponge);
            Result.bPockets|=It->Pack->Fits(7);
            Result.bAdvanced|=It->Pack->Has(1)&&It->Pack->Rank(1)>=2;
        }
        Result.Count=FMath::Clamp(Players,1,4);
        return Result;
    }

    // Survey and pickup anchors represent known reachable patches of a
    // particular surface. Reject a different shelf, a slope, a prop blocking
    // the landing, or a position with no unobstructed standing approach.
    bool ClearPatch(UWorld* World,const FVector& Foot,FVector& Found)
    {
        const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
        FHitResult Floor;
        if(!World->LineTraceSingleByObjectType(Floor,Foot+FVector(0,0,93),Foot-FVector(0,0,70),Solid)
           ||Floor.bStartPenetrating||Floor.ImpactNormal.Z<.94||FMath::Abs(Floor.ImpactPoint.Z-Foot.Z)>62.)return false;
        const FVector P=Floor.ImpactPoint;
        if(World->OverlapBlockingTestByChannel(P+FVector(0,0,113),FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(83,106)))return false;
        for(int I=0;I<8;++I)
        {
            const FVector Q=P+FRotator(0,45.*I,0).Vector()*156.;
            FHitResult Landing;
            if(!World->LineTraceSingleByObjectType(Landing,Q+FVector(0,0,47),Q-FVector(0,0,69),Solid)||
                Landing.bStartPenetrating||Landing.ImpactNormal.Z<.9)continue;
            const FVector Stand=Landing.ImpactPoint+FVector(0,0,102);
            if(World->OverlapBlockingTestByChannel(Stand,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(45,94)))continue;
            if(World->LineTraceTestByObjectType(Stand+FVector(0,0,42),P+FVector(0,0,23),Solid))continue;
            Found=P;
            return true;
        }
        return false;
    }

    // Wide gaps on the resident's walking route. Re-trace each candidate
    // so a shifted piece of furniture cannot hide a stranded scout or cell.
    FVector FloorSite(UWorld* World,bool Far,const FVector& Previous)
    {
        const FVector Sites[]={{-12740,890,0},{-16000,-490,0},{-18280,30,0},
            {-21130,-345,0},{-24810,180,0},{-26850,0,0},{-29400,1750,0}};
        constexpr int32 SiteCount=int32(UE_ARRAY_COUNT(Sites));
        const int32 Offset=FMath::RandHelper(SiteCount);
        FVector Best=FVector::ZeroVector;
        double Score=-DBL_MAX;
        for(int32 J=0;J<SiteCount;++J)
        {
            const int32 Index=(Offset+J)%SiteCount;
            const FVector Trial=Sites[Index];
            FHitResult Ground;
            if(!World->LineTraceSingleByObjectType(Ground,Trial+FVector(0,0,260),Trial-FVector(0,0,75),
                FCollisionObjectQueryParams(ECC_WorldStatic))||Ground.bStartPenetrating||Ground.ImpactNormal.Z<.94)continue;
            const FVector P=Ground.ImpactPoint;
            if(World->OverlapBlockingTestByChannel(P+FVector(0,0,126),FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(95,121)))continue;
            double Closest=9000.;
            for(TActorIterator<ATinyCharacter> It(World);It;++It)
                Closest=FMath::Min(Closest,FVector::Dist2D(It->GetActorLocation(),P));
            const double Fitness=Closest+((Index>=3)==Far?4700.:0.)-(FVector::Dist2D(P,Previous)<300.?15000.:0.);
            if(Fitness>Score){Score=Fitness;Best=P;}
        }
        // Fallback corridor clear of all authored furniture. The same
        // support test applies even if the usual sites are occupied.
        if(Best.IsZero())
        {
            for(int I=0;I<25;++I)
                if(ClearPatch(World,FVector(-12740.-475.*I,0,0),Best))break;
        }
        return Best;
    }
}

void ATinyMode::ClearObjectives()
{
    auto* State=GetGameState<ATinyState>();
    GetWorldTimerManager().ClearTimer(RescueTimer);
    if(auto* Patient=State->RescueCargo.Get();IsValid(Patient))
    {
        if(IsValid(Patient->Carrier))
        {
            Patient->Carrier->Casualty=nullptr;
            Patient->Carrier->ForceNetUpdate();
            Patient->Carrier=nullptr;
        }
        Patient->Destroy();
    }
    State->RescueCargo=nullptr;
    for(auto& Ref:Parts)
    {
        if(ATinyItem* Part=Ref.Get())
        {
            if(Part->Assistant)Part->Unpair();
            if(IsValid(Part->Holder)&&Part->Holder->Carry==Part)
            {
                Part->Holder->Carry=nullptr;
                Part->Holder->ForceNetUpdate();
            }
            Part->Destroy();
        }
        Ref.Reset();
    }
    // Never touch ordinary props, spare kits or tradeable gear.
    for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)if(It->Kind==7&&It->Contract>0)It->Destroy();
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)It->Pack->ResetCargo();
}

void ATinyMode::BuildRoute()
{
    auto* State=GetGameState<ATinyState>();
    FRandomStream Random(FMath::Rand());
    auto Crew=TDContracts::ReadCrew(GetWorld());
    Crew.Count=FMath::Clamp(Seats.Num(),1,4);
    PlannedCrew=Crew.Count;
    const auto& Run=State->RunPlan;
    Operations=Run.Card?Run.Steps:TDContracts::Draw(State->Route,Crew,TDContracts::FLengths::Load(),Random);
    State->Leg=0;
    State->LegCount=uint8(Operations.Num());
    State->BonusDone=false;
    State->BonusSpot=State->Route>=ATinyState::KitchenChip?FVector(-39000,-10600,92):
        State->Route>=ATinyState::Circuit?
        TDContracts::FloorSite(GetWorld(),State->Route==ATinyState::Expert,State->BonusSpot)+FVector(0,0,92):FVector::ZeroVector;
    UE_LOG(LogTemp,Display,TEXT("TD route=%d round=%d crew=%d legs=%d hook=%d lamp=%d"),State->Route,
        State->Round,Crew.Count,State->LegCount,Crew.bCanClimb,Crew.bHasLamp);
}

void ATinyMode::ChooseRoute(uint8 NewRoute)
{
    auto* State=GetGameState<ATinyState>();
    if(!HasAuthority()||!State||!ATinyState::RouteUnlocked(NewRoute,State->StoryStep))return;
    FTDOffer Offer;
    static_cast<FTDRunRules&>(Offer)=State->RunPlan.Draft;
    Offer.Seed=FMath::Rand();
    Offer.Main=NewRoute;
    Offer.Crew=FMath::Clamp(Seats.Num(),1,4);
    BeginRun(NewRoute,Offer);
}

void ATinyMode::BeginRun(uint8 NewRoute,const FTDOffer& Offer)
{
    auto* State=GetGameState<ATinyState>();
    // An abandoned route can still have passengers. Release them before
    // the new round respawns the party, or the robot will keep its grip.
    if(State->Round>0&&State->DeliveredMask!=7)
        if(auto* Hazard=ADisasterManager::Find(GetWorld()))Hazard->ReturnToDock();
    ClearObjectives();
    State->RunPlan=FTDRunPlan{};
    static_cast<FTDOffer&>(State->RunPlan)=Offer;
    State->RunPlan.Draft=Offer;
    State->Route=NewRoute;
    State->FinishSeconds=0;
    State->StartedAt=GetWorld()->GetTimeSeconds();
    ++State->Round;
    UFieldPack::SeedBatteries(GetWorld());
    RefreshOffers();
    BuildRoute();
    StartLeg();
}

void ATinyMode::StartExpedition()
{
    auto* State=GetGameState<ATinyState>();
    if(!State || (State->Round>0 && State->DeliveredMask!=7))return;
    if(State->Round>0&&State->RunPlan.Endless()&&ChooseCard(State->RunPlan.Card))return;
    // Legacy direct routes and test fixtures assign Mission before starting.
    // Replaying a chain must instead restore the route, never the last leg.
    uint8 Selected=State->Round>0&&State->LegCount>1?State->Route:State->Mission;
    if(!ATinyState::RouteUnlocked(Selected,State->StoryStep))Selected=0;
    ChooseRoute(Selected);
}

void ATinyMode::StartLeg()
{
    auto* State=GetGameState<ATinyState>();
    State->DeliveredMask=0;
    // Leverage the current household event when a matching operation still
    // exists. Story beats are authored in order and cannot be reshuffled.
    if(!State->RunPlan.Card&&(State->Route==ATinyState::Circuit||State->Route==ATinyState::Expert))
    {
        // Joining a solo sortie as a group cannot bypass the team route.
        // Grow only at a handoff and only once per increase in peak crew.
        if(Seats.Num()>PlannedCrew)
        {
            const auto Lengths=TDContracts::FLengths::Load();
            const int32 Extra=(Seats.Num()-PlannedCrew)*Lengths.ExtraPerGuest;
            PlannedCrew=Seats.Num();
            FRandomStream Random(FMath::Rand());
            auto LargerCrew=TDContracts::ReadCrew(GetWorld());
            LargerCrew.Count=PlannedCrew;
            const auto More=TDContracts::Draw(State->Route,LargerCrew,Lengths,Random);
            for(int32 J=0;J<Extra;++J)Operations.Insert(More[J],Operations.Num()-1);
            State->LegCount=uint8(Operations.Num());
        }
        if(const auto* Hazard=ADisasterManager::Find(GetWorld()))
        {
            const auto* Life=Hazard->Life.Get();
            const uint8 Preferred=Life->Active(EHouseEvent::Blackout)?9:
                Life->Active(EHouseEvent::Wind)?8:Hazard->Phase==EDisasterPhase::Cleaning?7:
                Life->Present()?6:255;
            for(int32 I=State->Leg;I<Operations.Num();++I)
                if(Operations[I]==Preferred&&(!State->Leg||Operations[State->Leg-1]!=Preferred))
                {
                    Operations.Swap(State->Leg,I);
                    break;
                }
        }
    }
    uint8 Operation=Operations[State->Leg];
    if(State->Route>=ATinyState::Circuit)
    {
        const auto Crew=TDContracts::ReadCrew(GetWorld());
        if(Operation==2&&!Crew.bCanClimb)Operation=1;
        if(Operation==9&&!Crew.bHasLamp)Operation=State->RunPlan.Card?5:3;
        if(State->RunPlan.Card)
        {
            if(Operation==ATinyState::HighSalvage&&!Crew.bCanClimb)Operation=ATinyState::KitchenChip;
            if(Operation==ATinyState::ColdSurvey&&!Crew.bCold)Operation=ATinyState::ReadMeter;
            if(!Crew.bPockets&&Operation==ATinyState::MaterialRun)Operation=ATinyState::KitchenChip;
            if(!Crew.bPockets&&Operation==3)Operation=1;
        }
    }
    SetUpMission(Operation);
    UE_LOG(LogTemp,Display,TEXT("TD leg=%d/%d operation=%d round=%d"),State->Leg+1,
        State->LegCount,State->Mission,State->Round);
    State->ForceNetUpdate();
}

void ATinyMode::SetUpMission(uint8 Operation)
{
    auto* State=GetGameState<ATinyState>();
    State->Mission=Operation;
    State->CargoCount=1;
    State->Fitted=State->ReadyBits=State->Tuned=0;
    State->Order.Empty();
    WaitUntil=0.;
    NewOrder();
    if(Operation>=ATinyState::KitchenChip)
    {
        SetUpKitchenMission();
        return;
    }
    const bool Expert=State->Route==ATinyState::Expert;
    const bool LongHaul=State->Route>=ATinyState::Circuit;
    if(State->Mission==ATinyState::SearchParty)
    {
        const bool Flood=State->Route==ATinyState::FloodRescue;
        ScoutHome=Flood?FVector(-44300,-8500,99):TDContracts::FloorSite(GetWorld(),Expert||Seats.Num()>=3,State->BonusSpot)+FVector(0,0,99);
        if(Flood)State->Survey=ScoutHome;
        else SpawnScout();
        GetWorldTimerManager().SetTimer(RescueTimer,this,&ATinyMode::TickRescue,.12f,true);
        return;
    }
    if(State->Mission==2)
    {
        // Verified flat furniture tops. Use an independent vertical check to prevent credit from the floor.
        const FVector High[]={{-27720,-6150,1737},{-14570,-4795,2074}};
        const int Index=FMath::RandRange(0,1);
        State->Survey=FVector::Dist2D(State->Survey,High[Index])<10.?High[1-Index]:High[Index];
        if(State->RunPlan.Card)
        {
            FVector Found;
            const FVector Probes[]={State->Survey,High[1-Index],High[Index],{1051,-994,1442}};
            for(const auto& At:Probes)
                if(TDContracts::ClearPatch(GetWorld(),At-FVector(0,0,92),Found))
                {State->Survey=Found+FVector(0,0,92);break;}
        }
    }
    if(State->Mission==9)
    {
        const FVector Spots[]={{-7010,-1370,92},{-12740,890,92},{-5350,3230,92}};
        int I=FMath::RandHelper(3);
        if(FVector::Dist2D(State->Survey,Spots[I])<100.)I=(I+1)%3;
        State->Survey=Spots[I];
        if(State->RunPlan.Card)
        {
            FVector Found;
            for(int J=0;J<3;++J)
                if(TDContracts::ClearPatch(GetWorld(),Spots[(I+J)%3]-FVector(0,0,92),Found))
                {State->Survey=Found+FVector(0,0,92);break;}
        }
    }
    if(State->Mission==3||State->Mission==7)
    {
        const FVector Caches[]={{-2440,-2220,160},{-4240,-1560,120},{-12740,890,120},{1051,-994,1470},
            {-15491,5569,2955},{-14570,-4795,2100},{-27720,-6150,1780}};
        int Offset=FMath::RandRange(0,6);
        const auto& Plan=State->RunPlan;
        if(Plan.Card)
        {
            // All supply routes retain a spare accessible ground cache
            // even when the team's last working hook has left the room.
            const FVector Safe[]={{-4240,-1560,150},{-12740,890,150},{-16000,-490,150},
                {-18280,30,150},{-21130,-345,150},{-24810,180,150},{-26850,0,150}};
            int32 CachesPlaced=0;
            const int Goal=State->Required()+3-Plan.Scarcity;
            for(int I=0;I<7&&CachesPlaced<Goal;++I)
            {
                const FVector At=Safe[(I+Offset)%7];
                if(GetWorld()->OverlapBlockingTestByChannel(At,FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeCapsule(78,115)))continue;
                if(AFieldDrop::Place(GetWorld(),7,At,State->Round))++CachesPlaced;
            }
            if(CachesPlaced>=State->Required())return;
            ClearObjectives();
            SetUpMission(1);
            return;
        }
        int Count=0;
        for(int I=0;I<7&&Count<5;++I)
        {
            const int32 Spot=(I+Offset)%7;
            if(LongHaul&&Spot<2)continue;
            if(AFieldDrop::Place(GetWorld(),7,Caches[Spot],State->Round))++Count;
        }
        if(LongHaul)
        {
            for(const FVector P:{FVector(-18280,30,155),FVector(-26850,0,155),FVector(-21130,-345,155)})
                if(AFieldDrop::Place(GetWorld(),7,P,State->Round))++Count;
        }
        if(Count<State->Required())
        {
            for(int32 I=0;I<3;++I)
                if(AFieldDrop::Place(GetWorld(),7,FVector(-4240.-350.*I,-1560,160),State->Round))++Count;
        }
        UE_LOG(LogTemp,Display,TEXT("TD salvage caches=%d"),Count);
    }
    // Landing surfaces in UE centimetres. Each pool is reachable without a second player.
    static const FVector Pools[3][3]={
        {FVector(-2440,-2220,33),FVector(-4240,-1560,0),FVector(-12740,890,0)},
        {FVector(-16110,5562,2835),FVector(-15491,5569,2835),FVector(1051,-994,1350)},
        {FVector(-479,6919,1976),FVector(-9000,6415,1411),FVector(806,6912,1976)}
    };
    static const TCHAR* Models[]={TEXT("Battery"),TEXT("Chip"),TEXT("Gear")};
    static const TCHAR* Names[]={TEXT("Батарейка"),TEXT("Микрочип"),TEXT("Шестерня")};
    static const float Weights[]={9.5f,2.f,6.f};
    static const float Raise[]={31,20,25};
    const int Num=(State->Mission==0||State->Mission==ATinyState::ReturnPulse)?3:((State->Mission==1||State->Mission==4||State->Mission==5||State->Mission==6||State->Mission==8)?1:0);
    for(int32 I=0;I<Num;++I)
    {
        int32 Slot=FMath::RandRange(0,2);
        if(State->Round>1 && FVector::DistSquared2D(Homes[I].GetLocation(),Pools[I][Slot])<16.)Slot=(Slot+1)%3;
        FLooseItem Spec;
        Spec.Model=Models[I];
        Spec.Label=Names[I];
        Spec.Mass=Weights[I];
        if(State->Mission==ATinyState::ReturnPulse&&I==0)
        {
            // The power cell now lives on a raised lookout across the apartment.
            static const FVector Perches[]={{-27720,-6150,1645},{-14570,-4795,1982},{-27990,-6400,1645}};
            for(int Attempt=0;Attempt<3;++Attempt)
            {
                const FVector High=Perches[(Slot+Attempt)%3];
                FHitResult Floor;
                if(GetWorld()->LineTraceSingleByObjectType(Floor,High+FVector(0,0,180),High-FVector(0,0,140),
                    FCollisionObjectQueryParams(ECC_WorldStatic))&&Floor.ImpactNormal.Z>.9&&
                    (State->Round==1||FVector::Dist2D(Homes[I].GetLocation(),High)>125))
                {Spec.Center=Floor.ImpactPoint+FVector(0,0,Raise[I]+4);break;}
            }
        }
        if(Spec.Center.IsNearlyZero())Spec.Center=Pools[I][Slot]+FVector(0,0,Raise[I]);
        if(LongHaul&&I==0&&State->Mission!=5&&State->Mission!=8)
            Spec.Center=TDContracts::FloorSite(GetWorld(),Expert||Seats.Num()>2,Homes[I].GetLocation())+FVector(0,0,Raise[I]);
        if(State->Mission==5||State->Mission==8)
        {
            const FVector CatSpots[]={{-7080,-1610,20},{-5540,1250,20},{-8310,430,20}};
            const FVector WindSpots[]={{-5430,1640,20},{-4370,740,20},{-6570,2640,20}};
            const auto* Options=State->Mission==5?CatSpots:WindSpots;
            if(State->Round>1&&FVector::Dist2D(Options[Slot],Homes[I].GetLocation())<16.)Slot=(Slot+1)%3;
            Spec.Center=Options[Slot];
            if(State->RunPlan.Card)
            {
                FVector Found=FVector::ZeroVector;
                for(int J=0;J<3;++J)
                    if(TDContracts::ClearPatch(GetWorld(),Options[(Slot+J)%3]-FVector(0,0,20),Found))break;
                if(Found.IsZero())Found=TDContracts::FloorSite(GetWorld(),false,Homes[I].GetLocation());
                Spec.Center=Found+FVector(0,0,22);
            }
            Spec.Model=Models[1];Spec.Label=Names[1];Spec.Mass=Weights[1];
        }
        Homes[I]=FTransform(FRotator(0,FMath::RandRange(30.f,150.f),0),Spec.Center);
        ATinyItem* NewPart=GetWorld()->SpawnActor<ATinyItem>(ATinyItem::StaticClass(),Homes[I]);
        if(!NewPart)continue;
        NewPart->MissionPart=I+1;
        if(State->Mission==1)
        {
            NewPart->bFreight=true;
            Spec.Mass=32.f;
            Spec.Label=TEXT("Тяжёлая батарейка");
        }
        NewPart->Setup(Spec);
        Parts[I]=NewPart;
        UE_LOG(LogTemp,Display,TEXT("TD component %d %s at %s"),I+1,*NewPart->Model,*Spec.Center.ToString());
    }
}

void ATinyMode::SpawnScout()
{
    FActorSpawnParameters Options;
    Options.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    auto* Scout=GetWorld()->SpawnActor<ATinyCharacter>(ScoutHome,FRotator(0,22,0),Options);
    if(!Scout)return; // TickRescue will retry.
    auto* State=GetGameState<ATinyState>();
    State->RescueCargo=Scout;
    Scout->Seat=253;
    Scout->Pack->Cells.Init(0,Scout->Pack->Cells.Num());
    Scout->Health=0;
    Scout->WakeAt=1.e10;
    Scout->GetCharacterMovement()->bRunPhysicsWithNoController=true;
    Scout->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    Scout->ForceNetUpdate();
    State->ForceNetUpdate();
}

void ATinyMode::TickRescue()
{
    auto* State=GetGameState<ATinyState>();
    if(!State||State->bLobby||State->DeliveredMask==7||State->Mission!=ATinyState::SearchParty)return;
    auto* Scout=State->RescueCargo.Get();
    if(!IsValid(Scout))
    {
        // The distress call becomes a casualty when the sink overflows.
        // Once spawned, the scout remains rescuable as the water drains.
        if(State->Route==ATinyState::FloodRescue&&!State->Fitted)
        {
            const auto* Kitchen=UKitchenLife::Find(GetWorld());
            FVector Current=FVector::ZeroVector;
            if(!Kitchen||!Kitchen->IsFlooded()||Kitchen->Water(ScoutHome,Current)<=0.f)return;
            State->Fitted=1;
        }
        SpawnScout();
        return;
    }
    if(auto* Carrier=Scout->Carrier.Get();IsValid(Carrier))
    {
        if(Carrier->Casualty==Scout&&Carrier->CanAct()&&ATinyState::AtBase(Carrier->GetActorLocation()))
        {
            Carrier->Casualty=nullptr;
            Carrier->ForceNetUpdate();
            Scout->Carrier=nullptr;
            State->RescueCargo=nullptr;
            Scout->Destroy();
            GetWorldTimerManager().ClearTimer(RescueTimer);
            ++State->RunPlan.Rescues;
            Mark(7,Carrier);
        }
        return;
    }
    // A disconnected carrier may have had no clear space to set them down.
    if(!Scout->IsDown()||Scout->GetActorLocation().Z< -100.)
    {
        Scout->Health=0;
        Scout->WakeAt=1.e10;
        Scout->SetActorLocation(ScoutHome,false,nullptr,ETeleportType::TeleportPhysics);
        Scout->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Scout->ForceNetUpdate();
    }
}
void ATinyMode::CheckParts()
{
    auto* State=GetGameState<ATinyState>();
    if(CheckDeadline())return;
    RefreshOffers();
    if(State->Calibrating())
    {
        if(GetWorld()->GetTimeSeconds()>WaitUntil)State->ReadyBits=0;
        if(auto* Device=APopDevices::Find(GetWorld());Device&&!State->Armed()&&!State->Order.IsEmpty()&&Device->Code.EndsWith(State->Order))
            State->Tuned=State->Order.Len();
    }
    // If the only climber leaves mid-survey switch to the coffee table,
    // which has a ladder. Earlier deliveries and the leg index survive.
    if(State->Route>=ATinyState::Circuit&&State->Mission==2&&!State->bLobby&&State->DeliveredMask!=7
        &&State->Survey.X< -10000.&&!TDContracts::ReadCrew(GetWorld()).bCanClimb)
    {
        State->Survey={1051,-994,1442};
        State->ForceNetUpdate();
    }
    if(State->RunPlan.Card&&State->Mission==ATinyState::HighSalvage&&!State->bLobby&&State->DeliveredMask!=7)
    {
        // If a climber leaves with the only hook, replace only an
        // uncollected IC on the high shelf. Keep cargo already in transit.
        const auto* Chip=Parts[0].Get();
        if(Chip&&!Chip->Holder&&Chip->GetActorLocation().Z>4600.&&!TDContracts::ReadCrew(GetWorld()).bCanClimb)
        {
            ClearObjectives();
            SetUpMission(ATinyState::KitchenChip);
            State->ForceNetUpdate();
        }
    }
    if(State->Mission==4&&!State->bLobby&&State->DeliveredMask!=7)
        if(auto* Hazard=ADisasterManager::Find(GetWorld()))Hazard->StartWarning(4.f);
    for(int32 I=0;I<3;++I)
    {
        auto* Item=Parts[I].Get();
        if(!Item||Item->Holder)continue;
        const FVector P=Item->GetActorLocation();
        const bool Lounge=P.X>-34220&&P.X<6860&&FMath::Abs(P.Y)<8290;
        if(P.Z>=-5&&P.Z<9500&&(Lounge||UKitchenLife::Inside(P)))continue;
        Item->SetActorTransform(Homes[I],false,nullptr,ETeleportType::TeleportPhysics);
        Item->Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Item->Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        Item->ForceNetUpdate();
    }
}
bool ATinyMode::Deposit(ATinyCharacter* Hero)
{
    auto* State=GetGameState<ATinyState>();
    if(!Hero||!State||!Hero->CanAct()||State->bLobby||State->DeliveredMask==7||Hero->Seat>=4)return false;
    if(CheckDeadline())return false;
    if(State->Armed()&&ATinyState::AtCrate(Hero->GetActorLocation())&&!Hero->Carry)
    {
        const double Time=GetWorld()->GetTimeSeconds();
        if(Time>WaitUntil)State->ReadyBits=0;
        WaitUntil=Time+8.;
        State->ReadyBits|=1<<Hero->Seat;
        int Ready=0;
        for(const auto& Pair:Seats)
            if(Pair.Key.IsValid()&&(State->ReadyBits&(1<<Pair.Value)))
                if(auto* Other=Cast<ATinyCharacter>(Pair.Key->GetPawn());Other&&Other->CanAct()&&!Other->Carry&&ATinyState::AtCrate(Other->GetActorLocation()))++Ready;
        if(Ready>=FMath::Min(2,Seats.Num()))Mark(7,Hero);
        State->ForceNetUpdate();
        return true;
    }
    const FVector Here=Hero->GetActorLocation();
    const bool Grounded=Hero->GetCharacterMovement()->IsMovingOnGround();
    if(State->Mission==ATinyState::SearchParty&&IsValid(State->RescueCargo)
        &&Hero->RescueTarget()==State->RescueCargo)
    {
        Hero->ServerShoulder();
        return true;
    }
    if(State->NearBonus(Here)&&Grounded&&!Hero->Casualty)
    {
        if(State->RunPlan.Card&&GetWorld()->LineTraceTestByObjectType(Hero->GetPawnViewLocation(),State->BonusSpot,
            FCollisionObjectQueryParams(ECC_WorldStatic)))return false;
        const auto& P=State->RunPlan;
        if((P.Optional==1&&!Hero->Pack->bLight)||(P.Optional==2&&!Hero->bIsCrouched))return true;
        const auto* Manager=ADisasterManager::Find(GetWorld());
        if(P.Card==1&&Manager&&Manager->Life&&Manager->Life->Night()>.62f)State->RunPlan.Loot|=2;
        State->BonusDone=true;
        State->ForceNetUpdate();
        Hero->Pack->Cue(2);
        return true;
    }
    if(State->Mission==ATinyState::Extraction&&Grounded&&ATinyState::AtCrate(Here))
    {
        if(State->CanFile())Mark(7,Hero);
        return true;
    }
    if(State->Mission>=6&&State->Mission<=9)
    {
        const auto* Hazard=ADisasterManager::Find(GetWorld());
        if(!Hazard||!Hazard->Life->Window(State->Mission))
            return State->NearSurvey(Hero->GetActorLocation())||
                (ATinyState::AtCrate(Hero->GetActorLocation())&&(Hero->Carry||Hero->Pack->Has(7)));
    }
    if(State->NearSurvey(Here)&&Grounded)
    {
        if(!State->SurveyOpen())return true;
        if(State->KitchenSurvey())
        {
            // Height alone cannot distinguish opposite sides of a fridge
            // door. Require an unobstructed path from the explorer's eyes.
            FCollisionQueryParams Check(SCENE_QUERY_STAT(KitchenSurvey),true,Hero);
            if(GetWorld()->LineTraceTestByObjectType(Hero->GetPawnViewLocation(),State->Survey,
                FCollisionObjectQueryParams(ECC_WorldStatic),Check))return false;
            Hero->Pack->Cue(2);
        }
        Mark(7,Hero);
        return true;
    }
    if(State->NeedsNuts()&&ATinyState::AtCrate(Hero->GetActorLocation())&&Hero->Pack->SubmitNut())
    {
        Mark(State->Progress()+1==State->Required()?7:(State->DeliveredMask<<1)|1,Hero);
        return true;
    }
    ATinyItem* Item=Hero->Carry.Get();
    if(!State||State->bLobby||!Item||Item->Holder!=Hero||!ATinyState::AtCrate(Hero->GetActorLocation()))return false;
    return AcceptPart(Item,Hero);
}
bool ATinyMode::AcceptPart(ATinyItem* Item,ATinyCharacter* Hero)
{
    auto* State=GetGameState<ATinyState>();
    if(!HasAuthority()||!State||State->bLobby||State->DeliveredMask==7||!IsValid(Item)||!IsValid(Hero))return false;
    if(Item->Holder&&(Hero->Carry!=Item||Item->Holder!=Hero))return false;
    if(CheckDeadline())return false;
    if(State->Mission==6||State->Mission==8)
    {
        auto* Hazard=ADisasterManager::Find(GetWorld());
        if(!Hazard||!Hazard->Life->Window(State->Mission))return false;
    }
    const int32 I=Item->MissionPart-1;
    if(I<0||I>2||Parts[I].Get()!=Item||(State->DeliveredMask&(1<<I)))return false;
    if(State->Mission==4)
    {
        auto* Hazard=ADisasterManager::Find(GetWorld());
        if(!Hazard||Hazard->Phase!=EDisasterPhase::Cleaning)return !!Item->Holder;
    }
    if(Item->Assistant)Item->Unpair();
    if(Hero->Carry==Item){Hero->Carry=nullptr;Hero->ForceNetUpdate();}
    Parts[I].Reset();
    Item->Destroy();
    if(State->Mission==10)
    {
        State->Fitted|=1<<I;
        if(State->Fitted==7)
        {
            if(auto* Devices=APopDevices::Find(GetWorld()))Devices->Code.Reset();
            State->ForceNetUpdate();
            return true;
        }
    }
    // The last Return Pulse component enters calibration above. Count
    // delivered slots here, never Fitted (which already includes this item).
    const uint8 Slots=State->DeliveredMask|(1<<I);
    Mark(FMath::CountBits(uint32(Slots))==State->Required()?7:Slots,Hero);
    return true;
}

void ATinyMode::Mark(uint8 Bits,ATinyCharacter* Hero)
{
    auto* State=GetGameState<ATinyState>();
    if(CheckDeadline()||State->DeliveredMask==7)return;
    State->DeliveredMask|=Bits;
    UE_LOG(LogTemp,Display,TEXT("TD delivered mask=%d seat=%d"),State->DeliveredMask,Hero->Seat);
    if(State->DeliveredMask==7)
    {
        auto& Plan=State->RunPlan;
        if(State->Mission==ATinyState::HighSalvage||State->Mission==5)Plan.Loot|=1;
        if(Plan.Card&&Plan.Main==ATinyState::KitchenChip&&State->Mission==ATinyState::AmbientProbe)
            Plan.Loot|=8;
        if(State->Leg+1<State->LegCount)
        {
            ++State->Leg;
            ClearObjectives();
            StartLeg();
            return;
        }
        State->FinishSeconds=FMath::Max(1,FMath::RoundToInt(GetWorld()->GetTimeSeconds()-State->StartedAt));
        RewardExpedition(Hero);
        if(auto* Hazard=ADisasterManager::Find(GetWorld()))Hazard->ReturnToDock();
    }
    State->ForceNetUpdate();
}
