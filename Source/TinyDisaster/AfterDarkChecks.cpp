#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "AfterDarkRuns.h"
#include "ContractDeck.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckRuns(float Dt)
{
#if !UE_BUILD_SHIPPING
    using S=ATinyState;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* State=GetWorld()->GetGameState<S>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!H||!State||!Mode||!Profile||!Visitor.IsValid()||TestStep<0)return;
    TimeInGame+=Dt;
    Duration+=Dt;
    const bool Render=FApp::CanEverRender()&&!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD runs FAIL step=%d card=%d mission=%d story=%d runs=%d pos=%s why=%s"),
            TestStep,State->RunPlan.Card,State->Mission,State->StoryStep,Profile->Completed,*H->GetActorLocation().ToString(),Why);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>82.f||!UExpeditionProfile::Slot().StartsWith(TEXT("TD_Test_"))){Fail(TEXT("timeout or slot"));return;}
    if(Duration<(TestStep==0?2.5f:Render?1.45f:.65f))return;
    Duration=0;
    auto Warp=[&](FVector Position)
    {
        auto* Move=H->GetCharacterMovement();
        Move->ClearAccumulatedForces();
        Move->StopMovementImmediately();
        H->SetActorLocationAndRotation(Position,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
    };
    auto Shot=[&](const TCHAR* Name)
    {
        if(Render)FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    auto& R=Profile->Personal;
    auto& Plan=State->RunPlan;
    const FVector Bin(-2102,-5430,106);
    auto Act=[&](int Station,int Id){ServerTrade(Station,Id,R.Revision,State->StoryStep+10*State->BaseLevel);};
    auto Carry=[&]()
    {
        // SetGrip stages the approach only. Dropping, server custody,
        // delivery, ledger updates and repeat attempts use the game code.
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            if(It->MissionPart&&It->SetGrip(H))
            {
                H->Carry=*It;
                return true;
            }
        return false;
    };
    switch(TestStep)
    {
    case 0:
    {
        for(int N=1;N<=4;++N)
            for(int Seed=0;Seed<256;++Seed)
                for(int Grade=0;Grade<3;++Grade)
                    for(int Card=1;Card<=3;++Card)
                    {
                        TDContracts::FCrew Crew{N,bool(Seed&1),bool(Seed&2),false,bool(Seed&4),bool(Seed&8),bool(Seed&16),bool(Seed&32)};
                        FTDRunRules Rules;
                        Rules.Risk=Rules.Scarcity=Rules.Tempo=Grade;
                        const auto O=AfterDark::Generate(Seed,Card,Crew,Rules);
                        if(O.Steps.Num()<2||O.Steps.Last()!=S::Extraction||O.Steps.Find(S::Extraction)!=O.Steps.Num()-1||
                           (!Crew.bCanClimb&&(O.Steps.Contains(2)||O.Steps.Contains(S::HighSalvage)))||
                           (!Crew.bCold&&O.Main==S::ColdSurvey)||(!Crew.bRaft&&O.Main==S::FloodRescue)||
                           (!Crew.bPockets&&(O.Steps.Contains(S::MaterialRun)||O.Steps.Contains(3)))||
                           (!Crew.bHasLamp&&(O.Steps.Contains(9)||O.Optional==1))||
                           (Card==1&&O.StartMinute<1320)||(Card==2&&(O.StartMinute<360||O.StartMinute>900))||
                           ((Card==1||Card==2)&&((O.Main>=S::KitchenChip)!=((Card==1)==bool(Seed&64))))||
                           (Card==3&&O.Limit<360)||
                           O.Pay(true).Crumbs<=O.Pay(false).Crumbs)
                        {Fail(TEXT("draw or prerequisites"));return;}
                    }
        FExplorerRecord Trial;
        Trial.Calendar(700);Trial.Claims=15;Trial.Challenges={2,1,1,1};
        Trial.Calendar(701);
        if(Trial.Claims!=12||Trial.Challenges[0]||Trial.Challenges[2]!=1){Fail(TEXT("daily"));return;}
        Trial.Calendar(707);
        if(Trial.Claims||Trial.Challenges[2]||Trial.Calendar(700)){Fail(TEXT("weekly"));return;}
        if(Mode->ChooseCard(4)){Fail(TEXT("chapter gate"));return;}
        Act(4,613);Act(4,614);Act(4,615);
        if(Plan.Draft.Risk!=1||Plan.Draft.Tempo!=1||Plan.Risk!=0){Fail(TEXT("custom draft"));return;}
        if(Plan.Offers.Num()!=3){Fail(TEXT("custom board"));return;}
        const int32 StaleEntry=Plan.Offers[0].Entry();
        Act(4,612);
        if(Plan.Offers.Num()!=3||Plan.Draft.Scarcity!=2||Plan.Offers[0].Difficulty!=2||
           Plan.Offers[0].Entry()==StaleEntry||Mode->ChooseCard(1,StaleEntry)){Fail(TEXT("nightmare"));return;}
        if(Render){BaseMenu();Pick(4);}
        break;
    }
    case 1:
    {
        Shot(TEXT("AfterDarkBoard.png"));
        break;
    }
    case 2:
        if(Render)ResumePlay();
        Act(4,Plan.Offers[0].Entry());
        if(Plan.Card!=1||Plan.StartMinute<1320||Plan.Grade()!=2||Plan.Steps.Num()!=State->LegCount)
        {Fail(TEXT("accept night offer"));return;}
        break;
    case 3:
        // Test a late report without waiting for a wall-clock timeout.
        R.Crumbs=100;CommitRecord(0);
        Act(4,Plan.Offers[2].Entry());
        if(Plan.Card!=3||!Plan.Limit){Fail(TEXT("timed offer"));return;}
        Plan.Departed=.1; Plan.Limit=1;
        Mode->CheckParts();Mode->CheckParts();
        Mode->RewardExpedition(H);
        if(!Plan.Failed||R.Crumbs!=70||R.Runs||R.FailedRuns!=1){Fail(TEXT("failure fee"));return;}
        Mode->StartExpedition();
        if(Plan.Card!=3||Plan.Failed||Plan.Departed>=0.){Fail(TEXT("endless restart"));return;}
        break;
    case 4:
        Act(4,610);
        // Pick a normal one-lift rush job. Seed search changes only the
        // board, never the active assignment or its validation.
        for(int I=0;I<48&&Plan.Offers[2].Main!=1&&Plan.Offers[2].Main!=5;++I)
            Mode->ChooseRoute(0);
        Act(4,Plan.Offers[2].Entry());
        if(Plan.Card!=3||Plan.Grade()!=0||(State->Mission!=1&&State->Mission!=5))
        {Fail(TEXT("rush lift"));return;}
        break;
    case 5:Warp(Bin);break;
    case 6:
        if(!Carry()||!Mode->Deposit(H)||State->Mission!=S::Extraction||R.Runs)
        {Fail(TEXT("rush handoff"));return;}
        if(!Mode->Deposit(H)||Mode->Deposit(H)||R.EndlessRuns!=1||R.Runs!=1){Fail(TEXT("rush payout"));return;}
        break;
    case 7:
        Mode->StartExpedition();
        State->StoryStep=11;State->BaseLevel=3;CommitRecord(0);
        break;
    case 8:
        Act(5,111);Act(4,699);
        if(State->StoryStep!=12||Plan.Card!=4||State->Mission!=S::ReadMeter)
        {Fail(TEXT("experiment"));return;}
        break;
    case 9:Warp(State->Survey+FVector(0,0,12));break;
    case 10:
        if(!Mode->Deposit(H)||State->Mission!=S::KitchenChip){Fail(TEXT("reference"));return;}
        Warp(Bin);break;
    case 11:
        if(!Carry()||!Mode->Deposit(H)||State->Mission!=S::AmbientProbe){Fail(TEXT("counter"));return;}
        Warp(State->Survey+FVector(0,0,12));break;
    case 12:
        if(!Mode->Deposit(H)||State->Mission!=S::Extraction){Fail(TEXT("feedback"));return;}
        Warp(Bin);break;
    case 13:
        if(!Mode->Deposit(H)||Mode->Deposit(H)||State->StoryStep!=13||R.Runs!=2||!(R.Collection&8))
        {Fail(TEXT("report or blueprint"));return;}
        break;
    case 14:Shot(TEXT("AfterDarkReward.png"));break;
    case 15:
        Mode->StartExpedition();
        break;
    case 16:
    {
        const int Before=R.Crumbs;
        Act(7,710);Act(7,710);
        if(R.Crumbs-Before!=AfterDark::Prize(0).Crumbs||!(R.Claims&1)){Fail(TEXT("claim once"));return;}
        Act(0,113);Act(5,114);
        if(State->StoryStep!=15||State->SamplePulseAt<0.){Fail(TEXT("new sample"));return;}
        if(Render){BaseMenu();Pick(5);}
        break;
    }
    case 17: Shot(TEXT("AfterDarkLab.png"));break;
    case 18: Act(5,115);if(Render){Pick(7);Pick(11);}break;
    case 19: Shot(TEXT("AfterDarkTrials.png"));break;
    case 20: if(Render)Pick(18);break;
    case 21: Shot(TEXT("AfterDarkCollection.png"));break;
    default:
    {
        const auto* Disk=UExpeditionProfile::Open(this);
        if(bSaveError||Disk->Chapter!=16||Disk->Personal.Runs!=2||!(Disk->Personal.Collection&8)||
            Disk->Personal.EndlessRuns!=1||Disk->Personal.FailedRuns!=1||!(Disk->Personal.Claims&1))
        {Fail(TEXT("profile"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD runs PASS draws=9216 custom=1 expiry=1 restart=1 claim=1 chapter=16 settlement=2"));
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    }
    UE_LOG(LogTemp,Display,TEXT("TD runs step=%d card=%d mission=%d chapter=%d"),TestStep,Plan.Card,State->Mission,State->StoryStep);
    ++TestStep;
#endif
}
