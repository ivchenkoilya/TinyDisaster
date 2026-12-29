#include "TinyController.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "FieldPack.h"
#include "HouseLife.h"
#include "DisasterManager.h"
#include "PopDevices.h"
#include "KitchenLife.h"
#include "NightFauna.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckNight(float Dt)
{
#if !UE_BUILD_SHIPPING
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* D=ADisasterManager::Find(GetWorld());
    auto* Devices=APopDevices::Find(GetWorld());
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!Hero||!Hero->Pack||!State||!D||!Devices||TestStep<0)return;
    auto* Life=D->Life.Get();
    auto& Plan=State->RunPlan;
    TimeInGame+=Dt;Duration+=Dt;
    int Crew=1;
    FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Crew);
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD night FAIL step=%d reason=%s"),TestStep,Reason);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>64.f){Fail(TEXT("timeout"));return;}
    auto Next=[&](){++TestStep;Duration=0.f;};
    if(TestStep==0)
    {
        if(Mode)
        {
            int Players=0;
            for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
                if(auto* PC=Cast<ATinyController>(It->Get());PC&&PC->Visitor.IsValid()&&PC->GetPawn())++Players;
            if(Players!=Crew)return;
            if(State->bLobby)LaunchRoom();
            if(!Mode->ConfigureRun(1)||!Mode->ChooseCard(1)){Fail(TEXT("draw"));return;}
        }
        Next();return;
    }
    if(TestStep==1)
    {
        if(State->bLobby||Plan.Card!=1||Plan.Crew!=Crew||Duration<2.f||Plan.Offers.Num()!=3)return;
        if(Plan.Difficulty!=1||Plan.Risk!=1||Plan.Tempo!=1||Plan.Scarcity!=1||Plan.Steps.Num()<2||
            Plan.Steps.Last()!=ATinyState::Extraction||!Hero->Pack->Spares||Hero->Pack->LampSlot()<0)
        {Fail(TEXT("plan or starter kit"));return;}
        if(Life->PhaseOfDay()!=ESunPhase::Night||Life->Night()<.99f||Devices->LightOn||
            D->Kitchen->On(EKitchenDevice::Lamp)||Life->Illumination(State->Crate())<1.f)
        {Fail(TEXT("night power"));return;}
        int Cells=0;
        uint32 Nests=0;
        for(TActorIterator<ANightFauna> It(GetWorld());It;++It)Nests=It->NestSignature();
        for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
            if(It->Kind==UFieldPack::DryCell&&It->Contract==State->Round)++Cells;
        if(Cells<2||!Nests)return;
        FString List;
        for(auto Id:Plan.Steps)List+=FString::Printf(TEXT("-%d"),Id);
        UE_LOG(LogTemp,Display,TEXT("TD night agreed seat=%d round=%d seed=%d minute=%d crew=%d risk=%d event=%d cells=%d nests=%u steps=%s"),
            Hero->Seat,State->Round,Plan.Seed,Plan.StartMinute,Plan.Crew,Plan.Risk,Plan.Hazard,Cells,Nests,*List);
        Next();return;
    }
    if(Crew>1)
    {
        if(TestStep==2&&Mode&&Duration>.7f)
        {
            AdminKey(EKeys::F8,IE_Pressed);
            AdminKey(EKeys::F7,IE_Pressed);
            AdminKey(EKeys::Seven,IE_Pressed);
            ++TestStep;
        }
        if(!Mode&&AdminKey(EKeys::F7,IE_Pressed)){Fail(TEXT("guest clock privilege"));return;}
        const bool Received=State->HostClock.Round==State->Round&&!State->HostClock.Rate&&Life->MinutesOfDay()==1380;
        if(!Mode&&!Received&&Duration<8.f)return;
        if(Duration>(Mode?5.f:2.f))
        {
            if(State->HostClock.Round!=State->Round||State->HostClock.Rate||Life->MinutesOfDay()!=1380)
            {Fail(TEXT("host clock mismatch"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD night PASS seat=%d hostclock=1380"),Hero->Seat);
            TestStep=-1;FPlatformMisc::RequestExit(false);
        }
        return;
    }
    auto Warp=[&](FVector P,float Yaw,float Pitch,bool Eyes)
    {
        if(Hero->bFirstPerson!=Eyes)Hero->ToggleView();
        auto* Move=Hero->GetCharacterMovement();
        Move->StopMovementImmediately();Move->ClearAccumulatedForces();
        Hero->SetActorLocationAndRotation(P,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        SetControlRotation(FRotator(Pitch,Yaw,0));
    };
    auto Shot=[&](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    if(TestStep==2)
    {
        // Sweep a full cycle through the same sampling path used by both clients and AI.
        const double Saved=State->StartedAt;
        uint8 Seen=0;
        float Last=Life->Night();
        int DarkSeconds=0;
        for(int I=0;I<=1920;++I)
        {
            State->StartedAt=Life->Now()-I;
            Seen|=1<<int(Life->PhaseOfDay());
            const float Current=Life->Night();
            if(FMath::Abs(Last-Current)>.014f){Fail(TEXT("light discontinuity"));return;}
            if(I<1920&&Life->PhaseOfDay()==ESunPhase::Night)++DarkSeconds;
            Last=Current;
        }
        State->StartedAt=Saved;
        if(Seen!=63||DarkSeconds!=640||Life->MayEscalate()){Fail(TEXT("clock or home rest"));return;}
        if(Life->ClearSight({-6900,-2220,310},{-6900,-2220,-350})||
            !Life->ClearSight({-6900,-2220,310},{-6900,-2120,310}))
        {Fail(TEXT("occlusion"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD night cycle phases=%d night=%d s"),Seen,DarkSeconds);
        Shot(TEXT("DarkShelter.png"));
        Next();return;
    }
    if(Duration<1.8f)return;
    switch(TestStep)
    {
    case 3:Warp({-3924,-3780,96},20,4,false);break;
    case 4:Shot(TEXT("DarkLiving.png"));break;
    case 5:Torch();break;
    case 6:if(!Hero->Pack->bLight){Fail(TEXT("flashlight"));return;}
        Shot(TEXT("DarkBeam.png"));break;
    case 7:Torch();Warp({-14868,2070,94},118,17,false);break;
    case 8:Shot(TEXT("DarkDesk.png"));break;
    case 9:Warp({-43120,-2500,2820},-90,12,false);break;
    case 10:Shot(TEXT("DarkKitchen.png"));break;
    case 11:D->Kitchen->Set(EKitchenDevice::Fridge,true);Torch();break;
    case 12:Shot(TEXT("DarkCold.png"));break;
    case 13:Warp({-3924,-3780,96},20,4,false);Torch();Plan.StartMinute=1100;break;
    case 14:Shot(TEXT("DarkEvening.png"));break;
    case 15:Plan.StartMinute=740;break;
    case 16:Shot(TEXT("DarkDay.png"));break;
    default:
        UE_LOG(LogTemp,Display,TEXT("TD night PASS seat=%d"),Hero->Seat);
        TestStep=-1;FPlatformMisc::RequestExit(false);return;
    }
    Next();
#endif
}
