#include "TinyController.h"
#include "TinyCharacter.h"
#include "DisasterManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Engine/World.h"

void ATinyController::CheckVacuum(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(!HasAuthority() || !IsLocalController())return;
    TimeInGame+=Dt;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    auto* Manager=ADisasterManager::Find(GetWorld());
    if(TimeInGame>42.f)
    {
        UE_LOG(LogTemp,Error,TEXT("TD vacuum test timeout step=%d phase=%d"),TestStep,Manager?int(Manager->Phase):-1);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(!Manager||!Hero)return;
    auto Capture=[&](const TCHAR* Label)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Label),true,false);
        UE_LOG(LogTemp,Display,TEXT("TD vacuum test t=%.2f %s phase=%d hero=%s robot=%s trapped=%d"),
            TimeInGame,Label,int(Manager->Phase),*Hero->GetActorLocation().ToString(),*Manager->GetActorLocation().ToString(),Manager->IsTrapped(Hero));
    };
    switch(TestStep)
    {
        case 0:
            if(TimeInGame>.8f)
            {
                Hero->SetActorLocation(FVector(-5256,1200,96),false,nullptr,ETeleportType::TeleportPhysics);
                Hero->SetActorRotation(FRotator(0,90,0));
                SetControlRotation(FRotator(2,90,0));
                ++TestStep;
            }
            break;
        case 1:
            if(Manager->Phase==EDisasterPhase::Warning&&Manager->Remaining()<2.4f)
            {
                Capture(TEXT("VacuumWarning.png"));
                ++TestStep;
            }
            break;
        case 2:
            if(Manager->Phase==EDisasterPhase::Cleaning && Manager->GetActorLocation().Y<3500.)
            {
                Capture(TEXT("VacuumCleaning.png"));
                ++TestStep;
            }
            break;
        case 3:
            if(Manager->IsTrapped(Hero))
            {
                Duration=TimeInGame+.42f;
                SetControlRotation(FRotator(-9,67,0));
                ++TestStep;
            }
            break;
        case 4:
            if(TimeInGame>=Duration && Manager->IsTrapped(Hero))
            {
                Capture(TEXT("VacuumTrapped.png"));
                Duration=TimeInGame+.38f;
                Samples=0;
                ++TestStep;
            }
            break;
        case 5:
            if(!Manager->IsTrapped(Hero))
            {
                if(Samples>=6 && Manager->Phase==EDisasterPhase::Cleaning)
                {
                    UE_LOG(LogTemp,Display,TEXT("TD vacuum escaped via E presses=%d"),Samples);
                    ++TestStep;
                }
                else
                {
                    UE_LOG(LogTemp,Error,TEXT("TD vacuum unexpected release presses=%d"),Samples);
                    FPlatformMisc::RequestExit(false);
                }
            }
            else if(TimeInGame>=Duration)
            {
                Hero->Interact();
                ++Samples;
                Duration=TimeInGame+.21f;
            }
            break;
        case 6:
            if(Manager->Phase==EDisasterPhase::Returning)
            {
                UE_LOG(LogTemp,Display,TEXT("TD vacuum returning"));
                ++TestStep;
            }
            break;
        case 7:
            if(Manager->Phase==EDisasterPhase::Docked)
            {
                if(FVector::Dist(Manager->GetActorLocation(),FVector(-5256,7459.2,0))<3. && !Manager->IsTrapped(Hero))
                {
                    UE_LOG(LogTemp,Display,TEXT("TD vacuum test PASS warning cleaning capture escape return dock t=%.2f"),TimeInGame);
                }
                else {UE_LOG(LogTemp,Error,TEXT("TD vacuum invalid final state"));}
                ++TestStep;
                FPlatformMisc::RequestExit(false);
            }
            break;
    }
#endif
}
