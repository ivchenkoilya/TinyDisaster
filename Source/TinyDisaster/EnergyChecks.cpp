#include "TinyController.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "ContractDeck.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"

// -TDPlay -TDEnergy. Stage the previous chapter and starting positions only.
// Reads, grips, delivery, settlement, station purchases and the test pulse
// all use production code. Guest 1 selects the circuit in a LAN session.
void ATinyController::CheckEnergy(float Dt)
{
#if !UE_BUILD_SHIPPING
    using S=ATinyState;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* State=GetWorld()->GetGameState<S>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!H||!State||!Profile||TestStep<0)return;
    const bool Orders=FParse::Param(FCommandLine::Get(),TEXT("TDOrders"))&&GetNetMode()==NM_Standalone;
    const bool Render=FApp::CanEverRender()&&!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    int32 Crew=1;
    FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Crew);
    Duration+=Dt;
    TimeInGame+=Dt;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD energy FAIL seat=%d step=%d route=%d op=%d chapter=%d seen=%d pos=%s reason=%s"),
            H->Seat,TestStep,State->Route,State->Mission,State->StoryStep,Samples,*H->GetActorLocation().ToString(),Reason);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Crew<1||Crew>4||TimeInGame>95.f||!UExpeditionProfile::Slot().StartsWith(TEXT("TD_Test_")))
    {Fail(TEXT("timeout, roster or profile"));return;}
    auto& R=Profile->Personal;
    const auto Pay=Hideout::Payout(S::EnergyModule,true);
    const int32 Required=Crew>=3?3:2;
    if(State->Route==S::EnergyModule)
    {
        if(State->Mission==S::ReadMeter&&State->StoryStep==8)Samples|=1;
        if(State->Mission==S::EnergyModule&&State->Required()==Required)Samples|=2;
        if(State->BonusDone)Samples|=4;
        if(State->Mission==S::Extraction&&!State->DeliveredMask)Samples|=8;
        if(State->DeliveredMask==7&&State->StoryStep==9&&R.Runs==1&&R.XP==Pay.XP&&R.Crumbs==Pay.Crumbs&&
            R.Core==Pay.Core&&R.Scrap==Pay.Scrap&&(R.Routes&(1<<S::EnergyModule)))Samples|=16;
    }
    if(State->StoryStep==10&&State->BaseLevel==3)Samples|=32;
    if(State->StoryStep==11&&State->SamplePulseAt>=0.)Samples|=64;
    auto Act=[&](int32 Station,int32 Entry)
    {
        ServerTrade(Station,Entry,R.Revision,State->StoryStep+10*State->BaseLevel);
    };
    auto Pass=[&]()
    {
        if(Samples!=127||bSaveError){Fail(TEXT("state replication or save"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD energy PASS seat=%d players=%d seen=127 rewards=1 chapter=11"),H->Seat,Crew);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(!Mode)
    {
        if(H->Seat==1&&State->StoryStep==7&&!TestStep&&R.Revision>0)
        {
            Act(0,107);
            UE_LOG(LogTemp,Display,TEXT("TD energy guest selected boost regulator"));
            TestStep=1;
        }
        if(State->StoryStep!=11)Duration=0.f;
        else if(Duration>1.25f)Pass();
        return;
    }
    if(TestStep==0)
    {
        int32 Ready=0;
        for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
            if(const auto* Peer=Cast<ATinyController>(It->Get());Peer&&Peer->Visitor.IsValid()&&Peer->GetPawn())++Ready;
        if(Ready!=Crew){Duration=0.f;return;}
    }
    const float Pause=Orders?(TestStep==0?1.f:TestStep==4?.1f:.5f):
        TestStep==0?2.5f:TestStep==16?3.f:Render?1.85f:Crew>1?1.15f:.65f;
    if(Duration<Pause)return;
    auto Warp=[&](FVector Location)
    {
        auto* Move=H->GetCharacterMovement();
        Move->ClearAccumulatedForces();
        Move->StopMovementImmediately();
        H->SetActorLocationAndRotation(Location,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        H->ForceNetUpdate();
    };
    auto Shot=[&](const TCHAR* Name)
    {
        if(Render)FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    auto FindPart=[&]()->ATinyItem*
    {
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            if(It->MissionPart&&!It->Holder)return *It;
        return nullptr;
    };
    const FVector Bin(-2102,-5430,106);
    if(Orders)
    {
        // Optional solo sweep. The actual household director must send the
        // resident and start a flood. No forced incident or mission flag.
        Duration=0.f;
        const uint8 Route=S::KitchenChip+R.Runs;
        if(Route==S::EnergyModule)
        {
            const int32 All=((1<<7)-1)<<S::KitchenChip;
            if((R.Routes&All)!=All||bSaveError||Samples!=3){Fail(TEXT("repeatable ledger"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD orders PASS routes=7 raft=1 cooking=1 payments=%d"),R.Runs);
            TestStep=-1;FPlatformMisc::RequestExit(false);return;
        }
        if(State->Route!=Route)
        {
            Mode->ChooseRoute(Route);
            UE_LOG(LogTemp,Display,TEXT("TD orders start=%d"),Route);
            TestStep=1;
            return;
        }
        if(State->Mission==S::Extraction)
        {
            if(!S::AtCrate(H->GetActorLocation())){Warp(Bin);return;}
            // Rescue settles on the 120 ms server tick. A carrier can arrive
            // while still descending from the raft onto the floor.
            if(!H->GetCharacterMovement()->IsMovingOnGround())return;
            if(!Mode->Deposit(H)||State->DeliveredMask!=7){Fail(TEXT("check-in"));return;}
            TestStep=1;
            return;
        }
        if(State->KitchenSurvey())
        {
            if(!State->NearSurvey(H->GetActorLocation())){Warp(State->Survey+FVector(0,0,14));return;}
            if(!State->SurveyOpen())
            {
                const uint8 Before=State->Leg;
                if(!Mode->Deposit(H)||State->Leg!=Before){Fail(TEXT("early meal reading"));return;}
                return;
            }
            if(State->Mission==S::MealWatch)Samples|=1;
            if(!Mode->Deposit(H)){Fail(TEXT("surface probe"));return;}
            return;
        }
        if(State->Mission==S::SearchParty)
        {
            if(TestStep==1)
            {
                auto* P=H->Pack.Get();
                // Leave a spare pocket for the later supply job.
                P->Cells[3]=0;
                if(!P->Supply(UFieldPack::Sponge)){Fail(TEXT("rescue raft"));return;}
                P->ServerUse(P->WorkingSlot(UFieldPack::Sponge),UFieldPack::Sponge);
                Warp({-36500,-5508,110});
                TestStep=3;
                return;
            }
            if(H->Casualty){Warp(Bin);return;}
            auto* Scout=State->RescueCargo.Get();
            if(!IsValid(Scout))return;
            if(TestStep==3)
            {
                Warp(Scout->GetActorLocation()+FVector(-142,-40,55));
                TestStep=4;
                return;
            }
            SetControlRotation((Scout->GetActorLocation()-H->GetPawnViewLocation()).Rotation());
            if(!H->Pack->Afloat()||!Mode->Deposit(H)||H->Casualty!=Scout)
            {Fail(TEXT("shoulder from raft"));return;}
            Samples|=2;
            Warp(Bin);
            return;
        }
        if(TestStep==5)
        {
            if(!Mode->Deposit(H)){Fail(TEXT("repeatable delivery"));return;}
            TestStep=1;
            return;
        }
        AActor* Target=FindPart();
        if(State->NeedsNuts())
            for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
                if(It->Kind==7&&It->Contract==State->Round){Target=*It;break;}
        if(!Target){Fail(TEXT("missing repeatable cargo"));return;}
        if(TestStep==1)
        {
            Warp(Target->GetActorLocation()+FVector(-145,0,96));
            TestStep=2;
            return;
        }
        SetControlRotation((Target->GetActorLocation()-H->GetPawnViewLocation()).Rotation());
        H->ServerAction();
        if(!H->Carry&&!H->Pack->Has(7)){Fail(TEXT("repeatable pickup"));return;}
        Warp(Bin);
        TestStep=5;
        return;
    }
    switch(TestStep)
    {
    case 0:
    {
        if(State->bLobby)Mode->Launch();
        auto* Old=NewObject<UExpeditionProfile>(this);
        Old->Chapter=6;Old->Version=2;
        Old->Personal.Crumbs=117;Old->Personal.Tiers={0,2,1,0,0,0,1};
        Old->Migrate();Old->Migrate();
        if(Old->Version!=4||Old->Chapter!=6||Old->Personal.Tiers[1]!=2||Old->Personal.Crumbs!=117)
        {Fail(TEXT("0.7 profile migration"));return;}
        State->StoryStep=6;State->BaseLevel=2;
        CommitRecord(0);
        FRandomStream Random(902);
        for(int32 N=1;N<=4;++N)
            for(uint8 Route=S::KitchenChip;Route<=S::EnergyModule;++Route)
            {
                const auto Ops=TDContracts::Draw(Route,{N,true,true,false},{},Random);
                if(Ops.Num()<2||Ops.Last()!=S::Extraction||Ops.Find(S::Extraction)!=Ops.Num()-1)
                {Fail(TEXT("operation generation"));return;}
            }
        for(uint8 Route=S::KitchenChip;Route<S::EnergyModule;++Route)
        {
            Mode->ChooseRoute(Route);
            if(State->Route!=Route||State->BonusSpot.X> -34220.){Fail(TEXT("repeatable gate"));return;}
            if(Route==S::MaterialRun)
            {
                int32 Caches=0;
                for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
                    if(It->Kind==7&&It->Contract==State->Round&&It->GetActorLocation().X< -34220.)++Caches;
                if(State->Mission!=S::MaterialRun||Caches<State->Required()){Fail(TEXT("kitchen caches"));return;}
            }
        }
        Mode->ChooseRoute(S::ColdSurvey);
        Mode->ChooseRoute(S::EnergyModule);
        if(State->Mission!=S::AmbientProbe||FindPart()||R.Runs){Fail(TEXT("story gate or abort"));return;}
        break;
    }
    case 1:
        if(Mode->Deposit(H)){Fail(TEXT("remote scan"));return;}
        Warp(State->Survey+FVector(0,0,12));
        break;
    case 2:
        if(!Mode->Deposit(H)||State->Mission!=S::ColdSurvey){Fail(TEXT("counter support"));return;}
        Warp(State->Survey+FVector(0,0,12));
        break;
    case 3:
        if(!Mode->Deposit(H)||State->Mission!=S::Extraction||Mode->Deposit(H)){Fail(TEXT("fridge probe"));return;}
        Mode->ChooseRoute(0);
        break;
    case 4:
        Act(5,106);
        Act(0,114);
        if(State->StoryStep!=7){Fail(TEXT("schematic lock"));return;}
        if(Crew==1)Act(0,107);
        break;
    case 5:
        if(State->StoryStep!=8)return;
        Act(4,400+S::EnergyModule);
        if(State->Mission!=S::ReadMeter||R.Runs){Fail(TEXT("energy board"));return;}
        break;
    case 6:
        Warp(State->Survey+FVector(0,0,12));
        break;
    case 7:
        if(!Mode->Deposit(H)||State->Mission!=S::EnergyModule||State->Required()!=Required)
        {Fail(TEXT("cell rating or crew scale"));return;}
        Warp(State->BonusSpot+FVector(0,0,12));
        break;
    case 8:
    {
        if(!State->BonusDone&&(!Mode->Deposit(H)||!State->BonusDone||Mode->Deposit(H)))
        {Fail(TEXT("under-cabinet beacon"));return;}
        Mode->CheckParts();
        auto* Part=FindPart();
        if(!Part||Part->GetActorLocation().X> -34220.||Part->IsHeavy()!=(Part->MissionPart==1))
        {Fail(TEXT("kitchen cargo"));return;}
        Warp(Part->GetActorLocation()+FVector(-145,0,98));
        break;
    }
    case 9:
    {
        auto* Part=FindPart();
        if(!Part||!H->GetCharacterMovement()->IsMovingOnGround()){Fail(TEXT("cargo surface"));return;}
        SetControlRotation((Part->GetActorLocation()-H->GetPawnViewLocation()).Rotation());
        if(H->Target()!=Part){Fail(TEXT("line of sight to part"));return;}
        H->ServerUse(Part);
        if(H->Carry!=Part||Mode->Deposit(H)){Fail(TEXT("grip or remote deposit"));return;}
        Warp(Bin);
        break;
    }
    case 10:
        if(!Mode->Deposit(H)||H->Carry||R.Runs){Fail(TEXT("component handoff"));return;}
        if(State->Mission==S::EnergyModule){TestStep=8;Duration=0.f;return;}
        if(State->Mission!=S::Extraction||FindPart()){Fail(TEXT("clear cargo"));return;}
        break;
    case 11:
        if(!Mode->Deposit(H)||Mode->Deposit(H)||State->StoryStep!=9){Fail(TEXT("settlement"));return;}
        Mode->RewardExpedition(H);
        break;
    case 12:
        Mode->StartExpedition();
        Act(0,109);
        if(State->StoryStep!=9){Fail(TEXT("lab tier bypass"));return;}
        Act(5,122);
        Act(0,109);
        if(State->StoryStep!=10||R.Crumbs!=Pay.Crumbs-165||R.Scrap!=Pay.Scrap-11||R.Core!=Pay.Core-2)
        {Fail(TEXT("module assembly"));return;}
        if(Render){BaseMenu();Pick(5);}
        break;
    case 13:
        if(Render){Shot(TEXT("EnergyModule.png"));break;}
        [[fallthrough]];
    case 14:
        Act(5,110);
        Act(5,110);
        if(Render)
        {
            ResumePlay();
            const FVector Eye(-2538,-5210,180),Aim(-2730,-5720,175);
            auto* Camera=GetWorld()->SpawnActor<ACameraActor>(Eye,(Aim-Eye).Rotation());
            Camera->GetCameraComponent()->SetFieldOfView(57.f);
            Camera->GetCameraComponent()->bConstrainAspectRatio=false;
            SetViewTarget(Camera);
        }
        break;
    case 15:
    {
        Shot(TEXT("EnergyLab.png"));
        auto* Disk=UExpeditionProfile::Open(this);
        if(Disk->Chapter!=11||Disk->Shelter!=3||Disk->Personal.Runs!=1||Disk->Personal.Scrap!=R.Scrap)
        {Fail(TEXT("saved experiment"));return;}
        break;
    }
    default:Pass();return;
    }
    UE_LOG(LogTemp,Display,TEXT("TD energy step=%d route=%d mission=%d chapter=%d seen=%d"),
        TestStep,State->Route,State->Mission,State->StoryStep,Samples);
    ++TestStep;
    Duration=0.f;
#endif
}
