#include "TinyController.h"
#include "ContractDeck.h"
#include "DisasterManager.h"
#include "FieldPack.h"
#include "HouseLife.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
namespace TDContracts
{
    void NetworkCheck(ATinyController& PC,float Dt,int32& Step,float& Elapsed,float& Age,int32& Seen)
    {
        if(Step<0)return;
        auto* World=PC.GetWorld();
        auto* Mode=World->GetAuthGameMode<ATinyMode>();
        auto* State=World->GetGameState<ATinyState>();
        auto* Local=Cast<ATinyCharacter>(PC.GetPawn());
        if(!Local||!State||!PC.Profile)return;
        const int32 Seat=Local->Seat;
        int32 Count=4;
        FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Count);
        Elapsed+=Dt;Age+=Dt;
        auto Fail=[&](const TCHAR* Reason)
        {
            UE_LOG(LogTemp,Error,TEXT("TD contract LAN FAIL step=%d seat=%d seen=%d t=%.1f reason=%s"),
                Step,Seat,Seen,Elapsed,Reason);
            Step=-1;FPlatformMisc::RequestExit(false);
        };
        if(Count<2||Count>4||Elapsed>90.f||(Step>0&&Age>18.f)){Fail(TEXT("roster or timeout"));return;}
        if(!State->bLobby&&State->Route==ATinyState::Expert)
        {
            const auto Rules=FLengths::Load();
            if(State->LegCount==Rules.Expert+Rules.ExtraPerGuest*(Count-1)+1)Seen|=1;
        }
        auto* Scout=State->RescueCargo.Get();
        if(State->Route==ATinyState::SearchParty)
        {
            if(IsValid(Scout)&&Scout->Seat==253&&Scout->IsDown())Seen|=2;
            if(State->BonusDone)Seen|=4;
            if(IsValid(Scout)&&IsValid(Scout->Carrier)&&Scout->Carrier->Seat==1&&Scout->Carrier->Casualty==Scout)Seen|=8;
            if(State->DeliveredMask==7&&!IsValid(Scout)&&PC.Profile->Completed==1)Seen|=16;
        }
        if(Seen==31)
        {
            static double ObservedAt=0.;
            if(ObservedAt==0.)ObservedAt=Elapsed;
            if(Elapsed-ObservedAt<(Mode?3.:1.3))return;
            const auto Pay=Hideout::Payout(ATinyState::SearchParty,true);
            const auto& R=PC.Profile->Personal;
            if(PC.bSaveError||R.Runs!=1||R.XP!=Pay.XP||R.Crumbs!=Pay.Crumbs||R.Scrap!=Pay.Scrap||R.Core!=Pay.Core)
            {Fail(TEXT("incorrect ledger"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD contract LAN PASS seat=%d players=%d seen=31 rewards=1"),Seat,Count);
            Step=-1;FPlatformMisc::RequestExit(false);return;
        }
        if(!Mode)
        {
            if(Seat==1&&Step==0&&State->Route==ATinyState::SearchParty&&State->BonusDone&&IsValid(Scout)
                &&FVector::Dist(Local->GetActorLocation(),Scout->GetActorLocation())<245.)
            {
                PC.SetControlRotation((Scout->GetActorLocation()-Local->GetActorLocation()).Rotation());
                if(Local->RescueTarget()==Scout)
                {
                    Local->Interact();
                    UE_LOG(LogTemp,Display,TEXT("TD contract LAN guest requested shoulder"));
                    ++Step;Age=0.;
                }
            }
            return;
        }
        ATinyCharacter* Team[4]={};
        for(TActorIterator<ATinyCharacter> It(World);It;++It)
            if(It->Seat<Count)Team[It->Seat]=*It;
        for(int I=0;I<Count;++I)
        {
            if(!Team[I])return;
            auto* Peer=Cast<ATinyController>(Team[I]->GetController());
            if(!Peer||!Peer->Visitor.IsValid())return;
        }
        auto Warp=[](ATinyCharacter* Hero,FVector Where)
        {
            auto* Move=Hero->GetCharacterMovement();
            Move->ClearAccumulatedForces();
            Move->StopMovementImmediately();
            Hero->SetActorLocationAndRotation(Where,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Move->SetMovementMode(MOVE_Falling);
            auto* Controller=Hero->GetController();
            Controller->SetControlRotation(FRotator::ZeroRotator);
            if(!Hero->IsLocallyControlled())Controller->ClientSetLocation(Where,FRotator::ZeroRotator);
            Hero->ForceNetUpdate();
        };
        if(Age<1.5f)return;
        switch(Step)
        {
        case 0:
            Mode->ChooseRoute(ATinyState::Expert);
            Mode->Launch();
            break;
        case 1:
            if(!(Seen&1)){Fail(TEXT("scaled route"));return;}
            Mode->ChooseRoute(ATinyState::SearchParty);
            break;
        case 2:
            if(!(Seen&2)){Fail(TEXT("missing scout"));return;}
            Warp(Team[0],State->BonusSpot+FVector(0,0,12));
            Warp(Team[1],Scout->GetActorLocation()+FVector(-154,0,12));
            break;
        case 3:
            if(State->CanFile()||!Mode->Deposit(Team[0])||!State->BonusDone)
            {Fail(TEXT("rally or bonus"));return;}
            break;
        case 4:
            if(!(Seen&8))return;
            break;
        case 5:
            Warp(Team[0],FVector(-2980,-5162,112));
            Warp(Team[1],FVector(-2740,-5162,112));
            if(!State->CanFile()){Fail(TEXT("rally at base"));return;}
            break;
        default:return;
        }
        UE_LOG(LogTemp,Display,TEXT("TD contract LAN step=%d seen=%d"),Step,Seen);
        ++Step;Age=0.;
    }
}
#endif

// -TDPlay -TDContracts. Only positioning, initial grips, the campaign gate
// and the blackout are set by the fixture. Completion and payment are real.
void ATinyController::ContractCheck(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(GetNetMode()!=NM_Standalone)
    {
        TDContracts::NetworkCheck(*this,Dt,TestStep,TimeInGame,Duration,Samples);
        return;
    }
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* Robot=ADisasterManager::Find(GetWorld());
    if(!Hero||!State||!Mode||!Robot||GetNetMode()!=NM_Standalone||TestStep<0)return;
    auto* Move=Hero->GetCharacterMovement();
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD contracts FAIL step=%d route=%d leg=%d op=%d progress=%d reason=%s"),
            TestStep,State->Route,State->Leg,State->Mission,State->Progress(),Why);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    auto Warp=[&](FVector Where)
    {
        Move->ClearAccumulatedForces();
        Move->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(Where,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-17,0,0));
        Move->SetMovementMode(MOVE_Falling);
    };
    auto Shot=[&](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    const FVector Bin(-2102,-5430,106);
    TimeInGame+=Dt;
    Duration+=Dt;
    if(Duration>50.f){Fail(TEXT("timeout"));return;}
    if(TimeInGame<(TestStep==0?2.5f:.65f))return;
    TimeInGame=0;
    switch(TestStep)
    {
    case 0:
    {
        if(!Profile||!Mode->Book){Fail(TEXT("profile"));return;}
        const auto Rules=TDContracts::FLengths::Load();
        for(int32 Players=1;Players<=4;++Players)
        {
            for(int32 Seed=0;Seed<256;++Seed)
            {
                FRandomStream Random(Seed);
                const TDContracts::FCrew Crew{Players,bool(Seed&1),bool(Seed&2),bool(Seed&4)};
                const auto Easy=TDContracts::Draw(ATinyState::Circuit,Crew,Rules,Random);
                const auto Hard=TDContracts::Draw(ATinyState::Expert,Crew,Rules,Random);
                if(Hard.Num()<=Easy.Num()||Hard.Num()!=Rules.Expert+Rules.ExtraPerGuest*(Players-1)+int32(Crew.bAdvanced)+1||
                    Hard.Last()!=ATinyState::Extraction||Hard.Find(ATinyState::Extraction)!=Hard.Num()-1||
                    (!Crew.bCanClimb&&(Easy.Contains(2)||Hard.Contains(2)))||(!Crew.bHasLamp&&(Easy.Contains(9)||Hard.Contains(9))))
                {Fail(TEXT("route generation"));return;}
            }
        }
        Samples=Profile->Completed;
        State->StoryStep=0;
        const int32 Before=State->Round;
        Mode->ChooseRoute(ATinyState::Electronics);
        if(State->Round!=Before){Fail(TEXT("early campaign"));return;}
        Mode->ChooseRoute(ATinyState::Expert);
        if(State->LegCount<=Rules.Expert){Fail(TEXT("expert contract"));return;}
        Mode->ChooseRoute(ATinyState::SearchParty);
        if(State->LegCount!=1||!IsValid(State->RescueCargo)||State->BonusDone||Profile->Completed!=Samples)
        {Fail(TEXT("abort"));return;}
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart){Fail(TEXT("stale part"));return;}
        break;
    }
    case 1:
        // Route changes reseat the crew during the following survival tick.
        // Only stage our approach once the normal return has finished.
        if(!State->NearBonus(Hero->GetActorLocation()))
        {
            Warp(State->BonusSpot+FVector(0,0,9));
            return;
        }
        if(!Mode->Deposit(Hero)||!State->BonusDone||Mode->Deposit(Hero)||Profile->Completed!=Samples)
        {Fail(TEXT("bonus validation"));return;}
        Warp(State->RescueCargo->GetActorLocation()+FVector(-154,0,9));
        break;
    case 2:
        if(Hero->RescueTarget()!=State->RescueCargo){Fail(TEXT("rescue target"));return;}
        Shot(TEXT("Scout.png"));
        break;
    case 3:
        Hero->ServerAction();
        if(!Hero->Casualty||Hero->Casualty!=State->RescueCargo){Fail(TEXT("shoulder"));return;}
        Warp(FVector(-2740,-5162,112));
        break;
    case 4:
        if(Hero->Casualty||State->RescueCargo||State->DeliveredMask!=7||Profile->Completed!=Samples+1||Mode->Deposit(Hero))
        {Fail(TEXT("rescue reward"));return;}
        Mode->Book->Chapter=2;
        State->StoryStep=2;
        Mode->ChooseRoute(ATinyState::Electronics);
        if(State->Route!=ATinyState::Electronics||State->Leg!=0||State->Mission!=2)
        {Fail(TEXT("story accepted"));return;}
        break;
    case 5:
        if(Mode->Deposit(Hero)){Fail(TEXT("remote survey"));return;}
        Warp(State->Survey+FVector(0,0,14));
        break;
    case 6:
        if(!Mode->Deposit(Hero)||State->Mission!=5||State->Leg!=1||State->DeliveredMask)
        {Fail(TEXT("survey transition"));return;}
        Warp(Bin);
        break;
    case 7:
    {
        ATinyItem* Cargo=nullptr;
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart){Cargo=*It;break;}
        if(!Cargo||!Cargo->SetGrip(Hero)){Fail(TEXT("grip"));return;}
        Hero->Carry=Cargo;
        if(!Mode->Deposit(Hero)||Hero->Carry||State->DeliveredMask==7||Profile->Completed!=Samples+1)
        {Fail(TEXT("early tech reward"));return;}
        if(State->Mission==0)return;
        if(State->Mission!=9){Fail(TEXT("blackout leg"));return;}
        Warp(State->Survey+FVector(0,0,8));
        break;
    }
    case 8:
        if(Mode->Deposit(Hero)==false||State->Mission!=9){Fail(TEXT("early blackout"));return;}
        Robot->Life->Alert.Kind=EHouseEvent::Blackout;
        Robot->Life->Alert.Start=Robot->Life->Now()-.1;
        Robot->Life->Alert.End=Robot->Life->Now()+3.;
        if(!Mode->Deposit(Hero)||State->Mission!=ATinyState::Extraction||Mode->Deposit(Hero))
        {Fail(TEXT("extraction gate"));return;}
        Warp(Bin);
        break;
    case 9:
        if(!Mode->Deposit(Hero)||State->DeliveredMask!=7||Profile->Completed!=Samples+2||Mode->Deposit(Hero))
        {Fail(TEXT("story reward"));return;}
        break;
    default:
        if(Profile->Completed!=Samples+2||State->StoryStep!=3||bSaveError){Fail(TEXT("chapter"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD contracts PASS draws=2048 abort bonus rescue electronics blackout extraction rewards=2"));
        FPlatformMisc::RequestExit(false);
        TestStep=-1;
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("TD contracts step=%d route=%d leg=%d op=%d"),TestStep,State->Route,State->Leg,State->Mission);
    ++TestStep;
#endif
}
