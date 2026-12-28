#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "DisasterManager.h"
#include "FieldPack.h"
#include "ExplorerVisual.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

// -TDPlay -TDGear. Warp only to establish starting positions. Inventory,
// transport, payment and state transitions go through the runtime authority.
void ATinyController::CheckGear(float Dt)
{
#if !UE_BUILD_SHIPPING
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!Hero||!State||!Mode||GetNetMode()!=NM_Standalone||TestStep<0)return;
    auto* Pack=Hero->Pack.Get();
    auto* Move=Hero->GetCharacterMovement();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    auto Shot=[&](const TCHAR* Name)
    {
        if(Render)FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    auto Fail=[&](const TCHAR* What)
    {
        UE_LOG(LogTemp,Error,TEXT("TD gear FAIL step=%d reason=%s weight=%d hp=%.0f pos=%s"),
            TestStep,What,Pack->Weight(),Hero->Health,*Hero->GetActorLocation().ToString());
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    auto Warp=[&](FVector To,FRotator Aim)
    {
        Move->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(To,FRotator(0,Aim.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(Aim);
        Move->SetMovementMode(MOVE_Falling);
    };
    auto Begin=[&](int32 Type)
    {
        State->Mission=Type;
        Mode->StartExpedition();
    };
    auto Load=[&]()
    {
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            if(It->MissionPart!=1||It->Holder)continue;
            if(!It->SetGrip(Hero))return false;
            Hero->Carry=*It;
            return true;
        }
        return false;
    };
    TimeInGame+=Dt;
    Duration+=Dt;
    if(Duration>75.f){Fail(TEXT("timeout"));return;}
    if(TimeInGame<(TestStep==0?3.8f:.65f))return;
    switch(TestStep)
    {
        case 0:
            if(!Profile||!Move->IsMovingOnGround()||Pack->Weight()!=1130){Fail(TEXT("stock"));return;}
            Inventory();
            // Keep this test clock ticking while the inventory is displayed.
            SetPause(false);
            if(Screen!=4){Fail(TEXT("open"));return;}
            break;
        case 1:
            Shot(TEXT("Backpack.png"));
            break;
        case 2:
        {
            Quick(1);
            if(Pack->At(1)!=1||Pack->At(0)!=2){Fail(TEXT("swap"));return;}
            const FString Slot=FString::Printf(TEXT("TD_Test_%u"),FPlatformProcess::GetCurrentProcessId());
            auto* Saved=Cast<UExpeditionProfile>(UGameplayStatics::LoadGameFromSlot(Slot,0));
            if(!Saved||Saved->Loadout!=Pack->Cells){Fail(TEXT("reload"));return;}
            Quick(0);
            ResumePlay();
            Warp(FVector(-4400,-1120,96),FRotator(-46,0,0));
            break;
        }
        case 3:
            Pack->ServerDrop(3,4,false);
            Pack->ServerDrop(3,4,false);
            if(Pack->Has(4)||!Pack->Nearest()){Fail(TEXT("drop"));return;}
            break;
        case 4:
            Hero->Interact();
            if(!Pack->Has(4)||Pack->Weight()!=1130||Pack->Nearest()){Fail(TEXT("pickup"));return;}
            Quick(1);
            if(!Pack->bLight){Fail(TEXT("lamp"));return;}
            Warp(FVector(-2980,-5162,112),FRotator(-10,-62,0));
            break;
        case 5:
            if(!Hero->Explorer->LightInHand()||
               FVector::DotProduct(Hero->Explorer->LampPose().GetRotation().GetForwardVector(),GetControlRotation().Vector())<.995)
            {Fail(TEXT("lamp orientation"));return;}
            Shot(TEXT("Flashlight.png"));
            break;
        case 6:
            if(Render&&TimeInGame<2.5f)
            {
                if(!Hero->bOrbit&&!Hero->bFirstPerson)
                {
                    Hero->StartOrbit();
                    Hero->OrbitAngles=FRotator(-5.,-152.,0.);
                }
                if(TimeInGame>=1.12f&&TimeInGame-Dt<1.12f)Shot(TEXT("LampGrip.png"));
                if(TimeInGame>=1.38f&&!Hero->bFirstPerson)
                {
                    Hero->EndOrbit();
                    Hero->ToggleView();
                }
                if(TimeInGame>=2.16f&&TimeInGame-Dt<2.16f)Shot(TEXT("LampEyes.png"));
                return;
            }
            if(Hero->bFirstPerson)Hero->ToggleView();
            Quick(1);
            if(Pack->bLight){Fail(TEXT("switch off"));return;}
            // TDChaos already exercises the original contract. Replace its
            // unsolved fixture without credit before testing other tasks.
            for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart)It->Destroy();
            State->DeliveredMask=7;
            Begin(1);
            break;
        case 7:
            if(!Load()||!Hero->Carry->IsHeavy()){Fail(TEXT("freight"));return;}
            Warp(FVector(-2102,-5430,106),FRotator(-19,-90,0));
            break;
        case 8:
            Hero->Interact();
            if(State->DeliveredMask!=7||Hero->Carry||Profile->Completed!=1){Fail(TEXT("freight payment"));return;}
            Begin(2);
            break;
        case 9:
            Warp(State->Survey+FVector(0,0,16),FRotator(-19,-90,0));
            break;
        case 10:
            Hero->Interact();
            if(State->DeliveredMask!=7||Profile->Completed!=2){Fail(TEXT("survey"));return;}
            Begin(3);
            break;
        case 11:case 14:case 17:
        {
            AFieldDrop* Supply=nullptr;
            for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
                if(It->Kind==7){Supply=*It;break;}
            if(!Supply){Fail(TEXT("caches"));return;}
            Warp(Supply->GetActorLocation()+FVector(-115,0,98),FRotator(-50,0,0));
            break;
        }
        case 12:case 15:case 18:
            Hero->Interact();
            if(!Pack->Has(7)||Pack->Fits(4)){Fail(TEXT("salvage pickup"));return;}
            Warp(FVector(-2102,-5430,106),FRotator(-19,-90,0));
            break;
        case 13:case 16:case 19:
            Hero->Interact();
            if(Pack->Has(7)||State->Progress()!=(TestStep-10)/3){Fail(TEXT("salvage turn-in"));return;}
            if(TestStep==19)
            {
                if(Profile->Completed!=3){Fail(TEXT("salvage payment"));return;}
                Begin(4);
            }
            break;
        case 20:
            if(!Load()){Fail(TEXT("vacuum cargo"));return;}
            Warp(FVector(-2102,-5430,106),FRotator(-19,-90,0));
            break;
        case 21:
        {
            auto* Robot=ADisasterManager::Find(GetWorld());
            if(!Robot){Fail(TEXT("robot"));return;}
            if(Robot->Phase!=EDisasterPhase::Cleaning)
            {
                Hero->Interact();
                if(State->DeliveredMask||!Hero->Carry){Fail(TEXT("early turn-in"));return;}
                TimeInGame=0.f;
                return;
            }
            Hero->Interact();
            // The survey always crosses one landmark. Random nut caches can
            // cross others. Each distinct location pays once on return.
            const int Places=FMath::CountBits(uint32(Profile->Personal.Finds));
            UE_LOG(LogTemp,Display,TEXT("TD gear paid sites=%d crumbs=%d scrap=%d xp=%d"),Places,Profile->Crumbs,Profile->Scrap,Profile->Experience);
            if(Places<1||Places>3||State->DeliveredMask!=7||Profile->Completed!=4||Profile->Experience!=1000+50*Places||
                Profile->Scrap!=24+2*Places||Profile->Crumbs!=480+25*Places||bSaveError){Fail(TEXT("rewards"));return;}
            break;
        }
        default:
            UE_LOG(LogTemp,Display,TEXT("TD gear PASS swap reload drop pickup lamp freight survey salvage vacuum rewards=4"));
            FPlatformMisc::RequestExit(false);
            TestStep=-1;
            return;
    }
    UE_LOG(LogTemp,Display,TEXT("TD gear step=%d mission=%d mask=%d stock=%d"),TestStep,State->Mission,State->DeliveredMask,Pack->Weight());
    ++TestStep;
    TimeInGame=0.f;
#endif
}
