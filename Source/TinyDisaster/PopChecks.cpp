#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "HouseLife.h"
#include "DisasterManager.h"
#include "PopDevices.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"

void ATinyController::CheckPop(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(TestStep<0)return;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* D=ADisasterManager::Find(GetWorld());
    auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* PC=APopDevices::Find(GetWorld());
    TimeInGame+=Dt;Duration+=Dt;
    int Count=1;
    FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Count);
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD pop FAIL step=%d seen=%d reason=%s"),TestStep,Samples,Why);
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>65||Count<1||Count>4){Fail(TEXT("timeout or count"));return;}
    if(!H||!State||!D||!PC||!Profile)return;
    auto* Life=D->Life.Get();
    const auto T=Life->Now();
    if(PC->Code.Contains(TEXT("5")))Samples|=1;
    if(State->Fitted==7)Samples|=2;
    if(State->Armed())Samples|=4;
    if(!Mode&&H->Seat==1&&State->Armed()&&(State->ReadyBits&1)&&!(State->ReadyBits&2)&&T>NextInput)
    {
        H->Interact();NextInput=T+.45;
    }
    if(Profile->Completed>=1&&State->DeliveredMask==7)
    {
        if(TestStep!=90){TestStep=90;Duration=0;return;}
        if(Duration<(Mode?2.4:.9))return;
        if(Profile->Completed!=1||bSaveError||Samples!=7||State->Order.Len()!=FMath::Clamp(2+Count,5,6)||
           Profile->Experience!=250||Profile->Scrap!=6||Profile->Crumbs!=120)
        {Fail(TEXT("replication or profile"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD pop PASS seat=%d players=%d seen=7 rewards=1"),H->Seat,Count);
        TestStep=-1;FPlatformMisc::RequestExit(false);return;
    }
    if(!Mode)return;
    ATinyCharacter* Team[4]={};
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)if(It->Seat<4)Team[It->Seat]=*It;
    for(int I=0;I<Count;++I)if(!Team[I])return;
    auto Next=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("TD pop stage=%d parts=%d order=%s tuned=%d keys=%s"),TestStep,State->Fitted,*State->Order,State->Tuned,*PC->Code);
        ++TestStep;Duration=0;
    };
    auto Warp=[&](ATinyCharacter* Hero,FVector P)
    {
        auto* Move=Hero->GetCharacterMovement();
        Move->StopMovementImmediately();Move->ClearAccumulatedForces();
        Hero->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        if(auto* C=Cast<APlayerController>(Hero->GetController());C&&!C->IsLocalController())
            C->ClientSetLocation(P,FRotator(0,-90,0));
        Hero->ForceNetUpdate();
    };
    auto Shot=[&](const TCHAR* File)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),File),true,false);
    };
    auto Aim=[&](FVector Eye,FVector Goal,float Lens=72.f)
    {
        if(!FilmCamera)FilmCamera=GetWorld()->SpawnActor<ACameraActor>();
        FilmCamera->SetActorLocationAndRotation(Eye,(Goal-Eye).Rotation());
        FilmCamera->GetCameraComponent()->SetFieldOfView(Lens);
        SetViewTarget(FilmCamera);
    };
    if(Duration<.85)return;
    const FVector Bin(-2102,-5420,112);
    switch(TestStep)
    {
    case 0:
        if(TimeInGame<4.5f)return;
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart)It->Destroy();
        State->Mission=10;State->Round=0;Mode->StartExpedition();Mode->Launch();
        Life->ResetRound(State,T);Life->NextVisit=T+200;Life->NextEvent=T+200;
        bHasPlayedIntro=true;IntroLeft=8.5f;
        Next();break;
    case 1:Shot(TEXT("PopIntro.png"));Next();break;
    case 2:
        H->Interact();
        if(InIntro()){Fail(TEXT("intro skip"));return;}
        Next();break;
    case 3:Warp(H,{-3740,-3460,124});Aim({-3100,-4920,158},{-2650,-5751,204},83);Next();break;
    case 4:Shot(TEXT("PopBase.png"));Next();break;
    case 5:Aim({-2100,-1300,120},{-850,-640,-56});Next();break;
    case 6:Shot(TEXT("PopRug.png"));Next();break;
    case 7:
        {
            FLooseItem Spec;Spec.Model=TEXT("Dice");Spec.Label=TEXT("Игральный кубик");
            Spec.Center={-4040,-1880,45};
            auto* Die=GetWorld()->SpawnActor<ATinyItem>(Spec.Center,FRotator(0,20,0));
            Die->Setup(Spec);
            Aim({-4200,-1860,109},{-4040,-1880,30},49);Next();break;
        }
    case 8:Shot(TEXT("PopDie.png"));Next();break;
    case 9:
        Life->OwnerTrip.Pose=4;Life->OwnerTrip.Start=T;Life->OwnerTrip.Seconds=12;Life->OwnerTrip.Yaw=90;
        Life->OwnerTrip.From=Life->OwnerTrip.To=FVector(-18355,3890,0);
        Life->Sync();
        Warp(H,APopDevices::KeyPoint('5')+FVector(0,0,132));
        Aim({-16540,4320,3940},{-18355,5810,3380},73);Next();break;
    case 10:
        if(Duration<1.55)return;
        Shot(TEXT("PopMonitor.png"));Next();break;
    case 11:
        if(!(Samples&1)||PC->Document.IsEmpty()){Fail(TEXT("key weight or typing"));return;}
        Aim({-15120,4780,3950},{-18355,4940,3710},75);Next();break;
    case 12:Shot(TEXT("PopResident.png"));Next();break;
    case 13:
        Life->OwnerTrip=FHomeTrip();Life->Sync();
        Warp(H,{-1870,-4973,1910});
        Aim({-2910,-4230,2260},{-1870,-5010,1750},65);
        TestStep=30;Duration=0;break;
    case 30:
        if(!PC->TVOn){Fail(TEXT("remote pressure"));return;}
        Shot(TEXT("PopRemote.png"));Next();break;
    case 31:
        Life->OwnerTrip.From=Life->OwnerTrip.To=FVector(-32160,2910,0);
        Life->OwnerTrip.Start=T;Life->OwnerTrip.Seconds=2;Life->OwnerTrip.Yaw=180;Life->OwnerTrip.Pose=10;Life->Sync();
        Aim({-31200,-920,5800},{-33250,2330,5220},67);Next();break;
    case 32:
        if(Duration<1.2)return;
        if(PC->LightOn){Fail(TEXT("switch"));return;}
        Shot(TEXT("PopSwitch.png"));Next();break;
    case 33:
        PC->LightOn=true;
        Life->OwnerTrip.From=Life->OwnerTrip.To=FVector(-9600,4350,0);
        Life->OwnerTrip.Start=T;Life->OwnerTrip.Seconds=3;Life->OwnerTrip.Yaw=90;Life->OwnerTrip.Pose=12;Life->Sync();
        Aim({-12800,3230,4430},{-9900,5250,4080},68);Next();break;
    case 34:
        if(Duration<1.55f)return;
        Shot(TEXT("PopBook.png"));Next();break;
    case 35:
        Life->OwnerTrip.From=Life->OwnerTrip.To=FVector(-1760,-5910,0);
        Life->OwnerTrip.Start=T;Life->OwnerTrip.Seconds=5;Life->OwnerTrip.Yaw=90;Life->OwnerTrip.Pose=3;Life->Sync();
        Aim({-3310,-3220,3750},{-2310,-4520,2900},51);Next();break;
    case 36:
        if(Duration<1.85f)return;
        if(!PC->TVOn){Fail(TEXT("remote grip or power"));return;}
        Shot(TEXT("PopTVGrip.png"));Next();break;
    case 37:
        Life->OwnerTrip=FHomeTrip();Life->Sync();
        Warp(H,{-4010,-3530,120});
        Aim({-3850,-3290,290},{-7100,2100,1400},82);
        bGuideOpen=true;TestStep=14;Duration=0;break;
    case 14:Shot(TEXT("PopGuide.png"));Next();break;
    case 15:bGuideOpen=false;Life->bPreviewNight=true;Next();break;
    case 16:if(Duration<2.4)return;Shot(TEXT("PopNight.png"));Next();break;
    case 17:Life->bPreviewNight=false;Inventory();if(GetNetMode()==NM_Standalone)SetPause(false);Next();break;
    case 18:Shot(TEXT("PopPack.png"));Next();break;
    case 19:Warp(H,Bin);ResumePlay();SetViewTarget(H);SetControlRotation({0,-90,0});Next();break;
    case 20:case 21:case 22:
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            if(It->MissionPart==TestStep-19&&!It->Holder&&It->SetGrip(H))
            {
                H->Carry=*It;
                H->Interact();
                if(H->Carry){Fail(TEXT("install"));return;}
                Next();break;
            }
        break;
    case 23:
        if(!State->Calibrating()){Fail(TEXT("calibration"));return;}
        if(Count>1)Warp(Team[1],Bin+FVector(-162,0,0));
        Quick(State->Order[0]-'1');
        Quick(State->Order[1]=='1'?1:0);
        if(State->Tuned!=0){Fail(TEXT("wrong pulse accepted"));return;}
        bGuideOpen=true;Next();break;
    case 24:
        Shot(TEXT("PopPulse.png"));
        if(FParse::Param(FCommandLine::Get(),TEXT("TDKeyboard")))
        {
            TestStep=40;Duration=0;
            Warp(H,APopDevices::KeyPoint(State->Order[0])+FVector(0,0,120));
        }
        else Next();
        break;
    case 40:case 41:case 42:case 43:case 44:case 45:
        if(!PC->Code.EndsWith(State->Order.Left(TestStep-39))){Fail(TEXT("keyboard mismatch"));return;}
        Next();
        if(State->Order.IsValidIndex(TestStep-40))Warp(H,APopDevices::KeyPoint(State->Order[TestStep-40])+FVector(0,0,120));
        else TestStep=46;
        break;
    case 46:
        if(Duration>3&&!State->Armed()){Fail(TEXT("no remote calibration"));return;}
        if(!State->Armed())return;
        Warp(H,Bin);TestStep=25;Duration=0;break;
    case 25:
        if(!State->Armed()){Quick(State->Order[State->Tuned]-'1');Duration=.5f;return;}
        bGuideOpen=false;Next();break;
    case 26:
        H->Interact();
        if(Count>1&&State->DeliveredMask==7){Fail(TEXT("missing second operator"));return;}
        Next();break;
    case 27:if(Duration>2){H->Interact();Duration=0;}break;
    }
#endif
}
