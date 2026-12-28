#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "Camera/CameraComponent.h"

void ATinyController::CheckAfterglow(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(TestStep<0)return;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* State=GetWorld()->GetGameState<ATinyState>();
    TimeInGame+=Dt;Duration+=Dt;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD afterglow FAIL step=%d %s"),TestStep,Reason);
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>22.f){Fail(TEXT("timeout"));return;}
    if(!Hero||!State||!Profile||!Mode||Duration<.65f)return;
    auto* Pack=Hero->Pack.Get();
    auto Shot=[](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    auto Next=[&](){++TestStep;Duration=0;};
    ATinyItem* Chip=nullptr;
    for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart==2)Chip=*It;
    switch(TestStep)
    {
    case 0:
    {
        FString Code=Mode->Invitation(),Endpoint=Mode->DecodeRoom(Code),Host,Options,Error;
        if(!Endpoint.Split(TEXT("?"),&Host,&Options)||!Mode->DecodeRoom(Code+TEXT("?bad")).IsEmpty())
        {Fail(TEXT("room code"));return;}
        FUniqueNetIdRepl Empty;
        Mode->PreLogin(TEXT("?Invite=invalid"),TEXT("127.0.0.1"),Empty,Error);
        if(!Error.Contains(TEXT("Invalid invitation"))){Fail(TEXT("wrong ticket admitted"));return;}
        Error.Reset();
        Mode->PreLogin(TEXT("?")+Options,TEXT("127.0.0.1"),Empty,Error);
        if(!Error.IsEmpty()){Fail(TEXT("ticket rejected"));return;}
        Pack->Wear(1,32);
        Pack->ServerMove(0,5,1);
        if(Pack->HealthAt(5)!=68||Profile->Condition!=Pack->Condition){Fail(TEXT("wear changed after reorder"));return;}
        Pack->Wear(1,80);
        if(Pack->Has(1)){Fail(TEXT("broken hook"));return;}
        Pack->ServerRepair(5,1);
        if(Pack->Has(1)||Profile->Personal.Repairs){Fail(TEXT("unpaid repair"));return;}
        Profile->Personal.Scrap=1;
        Pack->ServerRepair(5,1);
        if(!Pack->Has(1)||Pack->HealthAt(5)!=100||Profile->Personal.Scrap||Profile->Personal.Repairs!=1)
        {Fail(TEXT("bench repair"));return;}
        Pack->Wear(1,16);Selection=5;Inventory();SetPause(false);Next();break;
    }
    case 1:
        Shot(TEXT("Repair.png"));Next();break;
    case 2:
        ResumePlay();Hero->SetActorLocationAndRotation(FVector(-2105,-4980,116),FRotator(0,-90,0),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(8,-90,0));Next();break;
    case 3:
        if(!Chip||!Chip->SetGrip(Hero)){Fail(TEXT("chip unavailable"));return;}
        Hero->Carry=Chip;
        Next();break;
    case 4:
        Hero->Drop(true,false);
        if(Hero->Carry){Fail(TEXT("throw clearance"));return;}
        Next();break;
    case 5:
        if(Chip)
        {
            if(Duration>2.f)
            {
                UE_LOG(LogTemp,Display,TEXT("TD afterglow end %s"),*Chip->GetActorLocation().ToString());
                Fail(TEXT("tray missed"));
            }
            return;
        }
        if(State->DeliveredMask!=2){Fail(TEXT("wrong credit"));return;}
        Shot(TEXT("Delivery.png"));Next();break;
    case 6:
        // Exercise the actual MouseY binding, including mapping modifiers.
        // SceneViewport reports positive values for upward mouse movement.
        if(Hero->bFirstPerson)Hero->ToggleView();
        SetControlRotation(FRotator::ZeroRotator);
        Next();break;
    case 7: case 8: case 9: case 10:
    case 11: case 12: case 13: case 14:
    case 15:
    {
        constexpr float Delta=80.f;
        const int32 PoseSample=TestStep-7;
        if(PoseSample>0)
        {
            const bool Orbit=((PoseSample-1)&2)!=0;
            const float Expected=(PoseSample&1)?Delta*Sensitivity:0.f;
            const double Pitch=Hero->Camera->GetComponentRotation().Pitch;
            const double Aim=FRotator::NormalizeAxis(GetControlRotation().Pitch);
            UE_LOG(LogTemp,Display,TEXT("TD mouse first=%d alt=%d expected=%.3f camera=%.3f aim=%.3f"),
                Hero->bFirstPerson,Hero->bOrbit,Expected,Pitch,Aim);
            if(Hero->bOrbit!=Orbit||Hero->bFirstPerson!=(PoseSample>4)||
                FMath::Abs(Pitch-Expected)>.04||FMath::Abs(Aim-(Orbit?0.f:Expected))>.04)
            {Fail(TEXT("vertical mouse direction or sensitivity"));return;}
        }
        if(PoseSample==8)
        {
            Hero->EndOrbit();
            UE_LOG(LogTemp,Display,TEXT("TD mouse PASS up/down in both views and Alt"));
            Next();break;
        }
        if(PoseSample==4){Hero->EndOrbit();Hero->ToggleView();}
        if((PoseSample%4)==2)Hero->StartOrbit();
        InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY,IE_Axis,(PoseSample&1)?-Delta:Delta,1));
        Next();break;
    }
    case 16:
        ResetControls(false);
        if(!Reassign(EKeys::W,EKeys::I,false)||!Reassign(EKeys::E,EKeys::G,false)||
           Binding(EKeys::G)!=EKeys::E||Binding(EKeys::E)!=EKeys::G||Reassign(EKeys::E,EKeys::Escape,false))
        {Fail(TEXT("controls swap or reserved key"));return;}
        InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::I,IE_Pressed,1.f));
        Next();break;
    case 17:
        if(!IsInputKeyDown(EKeys::W)||IsInputKeyDown(EKeys::I)){Fail(TEXT("remapped forward"));return;}
        InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::I,IE_Released,0.f));
        Next();break;
    case 18:
        if(IsInputKeyDown(EKeys::W)){Fail(TEXT("stuck remapped key"));return;}
        LoadControls();
        UE_LOG(LogTemp,Display,TEXT("TD bindings PASS held, release, swap, reserved key"));
        UE_LOG(LogTemp,Display,TEXT("TD afterglow PASS invite gate, broken gear, repair, inventory order, physics delivery"));
        TestStep=-1;FPlatformMisc::RequestExit(false);break;
    }
#endif
}
