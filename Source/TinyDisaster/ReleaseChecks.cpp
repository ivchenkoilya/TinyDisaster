#include "TinyController.h"
#include "TinyCharacter.h"
#include "PopDevices.h"
#include "FieldPack.h"
#include "TinyMode.h"
#include "TinyMenu.h"
#include "DisasterManager.h"
#include "KitchenLife.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckRelease(float Dt)
{
#if !UE_BUILD_SHIPPING
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero||!Hero->IsLocallyControlled())return;
    TimeInGame+=Dt;
    const auto Shot=[&](const TCHAR* Part)
    {
        const FString File=FString::Printf(TEXT("%s_%s.png"),Part,bEnglish?TEXT("EN"):TEXT("RU"));
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),File),true,false);
        UE_LOG(LogTemp,Display,TEXT("TD release shot=%s screen=%d"),*File,Screen);
    };
    auto Warp=[&](FVector Pos,float Yaw,float Pitch,bool Eyes)
    {
        if(Hero->bFirstPerson!=Eyes)Hero->ToggleView();
        Hero->GetCharacterMovement()->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(Pos,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Hero->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        SetControlRotation(FRotator(Pitch,Yaw,0));
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("TDShowcase")))
    {
        static bool DidTravel=false;
        if(!DidTravel)
        {
            if(TestStep==0){Warp({-3924,-3780,96},20,2.5,false);ShowScreen(1);++TestStep;}
            if(TestStep==1&&TimeInGame>4.f){Shot(TEXT("Menu"));++TestStep;}
            if(TestStep==2&&TimeInGame>5.f&&Menu){Menu->CheckPage(2);++TestStep;}
            if(TestStep==3&&TimeInGame>6.f){Shot(TEXT("Settings"));++TestStep;}
            if(TestStep==4&&TimeInGame>7.f&&Menu){Escape();Menu->CheckPage(3);++TestStep;}
            if(TestStep==5&&TimeInGame>8.f){Shot(TEXT("Controls"));++TestStep;}
            if(TestStep==6&&TimeInGame>9.f&&Menu){Escape();Menu->CheckPage(1);Join(TEXT("999.0.0.1"));++TestStep;}
            if(TestStep==7&&TimeInGame>10.f){Shot(TEXT("Connect"));++TestStep;}
            if(TestStep==8&&TimeInGame>11.f){Escape();DidTravel=true;StartSolo();}
            return;
        }
        bShouldPerformFullTickWhenPaused=true;
        if(TestStep==0&&TimeInGame>1.85f){Shot(TEXT("Home"));++TestStep;}
        if(TestStep==1&&TimeInGame>3.f){bPreviewGuide=true;++TestStep;}
        if(TestStep==2&&TimeInGame>4.f){Shot(TEXT("Guide"));++TestStep;}
        if(TestStep==3&&TimeInGame>5.f){bPreviewGuide=false;Warp({-3924,-3780,96},20,2.5,false);++TestStep;}
        if(TestStep==4&&TimeInGame>7.f){Shot(TEXT("Lounge"));++TestStep;}
        if(TestStep==5&&TimeInGame>8.f){ShowScreen(2);++TestStep;}
        if(TestStep==6&&TimeInGame>9.1f){Shot(TEXT("Pause"));++TestStep;}
        if(TestStep==7&&TimeInGame>10.f){ResumePlay();++TestStep;}
        if(TestStep==8&&TimeInGame>10.6f)
        {
            UE_LOG(LogTemp,Display,TEXT("TD showcase completed lang=%s screen=%d"),bEnglish?TEXT("en"):TEXT("ru"),Screen);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    static const bool AfterDark=FParse::Param(FCommandLine::Get(),TEXT("TDNightPerf"));
    if(AfterDark&&TimeInGame<5.f)
    {
        if(auto* State=GetWorld()->GetGameState<ATinyState>())
        {
            State->RunPlan.StartMinute=1340;
            if(auto* Room=UKitchenLife::Find(GetWorld());Room&&Room->On(EKitchenDevice::Lamp))Room->Set(EKitchenDevice::Lamp,false);
            if(auto* Devices=APopDevices::Find(GetWorld()))Devices->LightOn=false;
            if(!Hero->Pack->bLight&&TimeInGame>1.f)Torch();
        }
    }
    // Sample wall time, including stalls. Log each camera section separately
    // and the full sequence including changes of view. Real elapsed time, including waits for the selected frame limit.
    static TArray<double> Total,Segment;
    static double Last=0.;
    static const TCHAR* Areas[]={TEXT("lounge"),TEXT("rug"),TEXT("desk"),TEXT("armchair"),TEXT("library"),TEXT("vacuum"),TEXT("threshold"),TEXT("table"),TEXT("flood"),TEXT("hob")};
    const double Now=FPlatformTime::Seconds();
    auto Report=[&](const TCHAR* Section,TArray<double>& Series)
    {
        if(Series.IsEmpty())return;
        Series.Sort();
        const int32 N=Series.Num();
        double Sum=0;
        int32 Over=0,Stalls=0;
        for(double MS:Series){Sum+=MS;Over+=MS>1000./60.;Stalls+=MS>33.34;}
        UE_LOG(LogTemp,Display,TEXT("TD perf q=%d section=%s frames=%d seconds=%.2f FPS=%.2f p50=%.2f p95=%.2f p99=%.2f worst=%.2f over16=%d over33=%d"),
            QualityLevel,Section,N,Sum/1000.,N*1000./Sum,Series[N/2],Series[N*95/100],Series[N*99/100],Series.Last(),Over,Stalls);
    };
    if(TimeInGame<5.f){Last=Now;return;}
    const float Elapsed=TimeInGame-5.f;
    const int32 Index=FMath::FloorToInt(Elapsed/6.f);
    const float Phase=FMath::Fmod(Elapsed,6.f);
    if(Last>0 && TestStep>0)
    {
        const double MS=(Now-Last)*1000.;
        if(MS>1000./60.)UE_LOG(LogTemp,Display,TEXT("TD slow section=%s phase=%.3f ms=%.2f"),Areas[TestStep-1],Elapsed-(TestStep-1)*6.f,MS);
        Total.Add(MS);
        Segment.Add(MS);
    }
    Last=Now;
    if(Index>=int32(UE_ARRAY_COUNT(Areas)))
    {
        Report(Areas[UE_ARRAY_COUNT(Areas)-1],Segment);
        Report(TEXT("all"),Total);
        FPlatformMisc::RequestExit(false);
        return;
    }
    static constexpr double Heading[]={20.,28.,118.,-111.,80.,90.,180.,-90.,-130.,-169.};
    if(TestStep!=Index+1)
    {
        if(TestStep)Report(Areas[TestStep-1],Segment);
        Segment.Reset();
        TestStep=Index+1;
        switch(Index)
        {
        case 0:Warp({-3924,-3780,96},20,2.5,false);break;
        case 1:Warp({-2340,-2480,132},28,7,true);break;
        case 2:Warp({-14868,2070,94},118,17,false);break;
        case 3:Warp({-15480,2016,94},-111,12,true);break;
        case 4:
            Warp({-10324,1110,94},80,12,false);
            if(auto* D=ADisasterManager::Find(GetWorld()))D->StartWarning(3.f);
            break;
        case 5:Warp({-5256,1200,94},90,0,false);break;
        case 6:Warp({-33400,-5508,105},180,13,false);break;
        case 7:
            Warp({-43120,-2500,2820},-90,13,false);
            if(auto* Room=UKitchenLife::Find(GetWorld()))Room->Begin(EKitchenEvent::Flood,1);
            break;
        case 8:Warp({-41400,-5830,107},-130,16,false);break;
        case 9:
            Warp({-37990,-10166,3350},-169,8,true);
            if(auto* Room=UKitchenLife::Find(GetWorld()))Room->Set(EKitchenDevice::Stove,true);
            break;
        }
        if(Index==0)Hero->Sprint(true);
        if(Index==1)Hero->Sprint(false);
    }
    if(Phase<3.5f&&Index!=5&&Index<7)Hero->AddMovementInput(FRotator(0,Heading[Index],0).Vector(),1);
    const double Pitch[]={2.5,7.,17.,12.,12.,0.,13.,13.,16.,8.};
    SetControlRotation(FRotator(Pitch[Index],Heading[Index]+(Index==5?4.:20.)*FMath::Sin(Phase*1.0472),0));
#endif
}
