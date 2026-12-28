#include "TinyController.h"
#include "TinyCharacter.h"
#include "DisasterManager.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TinyItem.h"
#include "GameFramework/CharacterMovementComponent.h"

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
    if(Manager->IsTrapped(Hero) && (Hero->GetCharacterMovement()->MovementMode==MOVE_None ||
        FVector::Dist2D(Manager->BinOrigin(),Hero->GetActorLocation())>1390.))
    {
        UE_LOG(LogTemp,Error,TEXT("TD vacuum invalid passenger mode or offset"));
        FPlatformMisc::RequestExit(false);
        return;
    }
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
                Duration=TimeInGame+1.1f;
                SetControlRotation(FRotator(-4,0,0));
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
                    UE_LOG(LogTemp,Display,TEXT("TD vacuum escaped via vent movement samples=%d"),Samples);
                    ++TestStep;
                }
                else
                {
                    UE_LOG(LogTemp,Error,TEXT("TD vacuum unexpected release samples=%d"),Samples);
                    FPlatformMisc::RequestExit(false);
                }
            }
            else if(TimeInGame>=Duration)
            {
                if(Samples==55)Capture(TEXT("DustRun.png"));
                Hero->AddMovementInput((Manager->BinOrigin()+FVector(1020,0,0)-Hero->GetActorLocation()).GetSafeNormal2D());
                ++Samples;
            }
            break;
        case 6:
            if(Hero->GetCharacterMovement()->MovementMode==MOVE_None || Hero->GetActorLocation().Z<0.)
            {
                UE_LOG(LogTemp,Error,TEXT("TD vacuum stuck after escape"));
                FPlatformMisc::RequestExit(false);
                return;
            }
            if(Manager->Phase==EDisasterPhase::Returning)
            {
                UE_LOG(LogTemp,Display,TEXT("TD vacuum returning"));
                ++TestStep;
            }
            break;
        case 7:
            if(Manager->Phase==EDisasterPhase::Docked)
            {
                // A returning robot can carry the explorer all the way to the dock.
                // Check grounded state after the ejection has simulated a landing.
                Duration=TimeInGame+.8f;
                ++TestStep;
            }
            break;
        case 8:
            if(TimeInGame>=Duration&&Manager->Phase==EDisasterPhase::Docked)
            {
                int32 Seen=0,Mask=0;
                for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
                {
                    if(It->MissionPart<1 || It->MissionPart>3)continue;
                    ++Seen;
                    if(It->GetActorLocation().Z>=-5. && !It->Holder)Mask|=1<<(It->MissionPart-1);
                }
                if(FVector::Dist(Manager->GetActorLocation(),FVector(-5256,7459.2,0))<3. && !Manager->IsTrapped(Hero)
                    && Seen==3 && Mask==7 && Hero->GetCharacterMovement()->IsMovingOnGround())
                {
                    UE_LOG(LogTemp,Display,TEXT("TD vacuum test PASS warning cleaning capture escape return dock t=%.2f"),TimeInGame);
                }
                else {UE_LOG(LogTemp,Error,TEXT("TD vacuum invalid final state parts=%d mask=%d"),Seen,Mask);}
                ++TestStep;
                FPlatformMisc::RequestExit(false);
            }
            break;
    }
#endif
}
