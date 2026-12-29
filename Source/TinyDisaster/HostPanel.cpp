#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "KitchenLife.h"
#include "PopDevices.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"

void ATinyController::EndFlight()
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(ScoutCamera)
    {
        if(H)SetViewTarget(H);
        ScoutCamera->Destroy();
        ScoutCamera=nullptr;
    }
    if(H&&bHostFlight)
    {
        auto* M=H->GetCharacterMovement();
        M->MaxFlySpeed=SavedFlySpeed;
        if(M->IsFlying())
        {
            M->StopMovementImmediately();
            H->bHostLanding=true;
            M->SetMovementMode(MOVE_Falling);
        }
    }
    bHostFlight=false;
}

bool ATinyController::AdminKey(FKey K,EInputEvent Event)
{
    if(!IsRoomHost()||Screen||InIntro())return false;
    const bool Hot=K==EKeys::F5||K==EKeys::F7||K==EKeys::F8||K==EKeys::F9||K==EKeys::F10;
    if(!Hot&&!bAdminPanel&&!ScoutCamera&&!bHostFlight)return false;
    auto* S=GetWorld()->GetGameState<ATinyState>();
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* D=ADisasterManager::Find(GetWorld());
    if(!H||!S||S->bLobby||!S->Round||S->DeliveredMask==7||!D||!D->Life)return false;
    if(Event==IE_Released)return false;
    if(K==EKeys::Escape&&(bAdminPanel||ScoutCamera||bCleanView))
    {
        if(Event==IE_Pressed)
        {
            if(bAdminPanel)bAdminPanel=false;
            else if(bCleanView)bCleanView=false;
            else EndFlight();
        }
        return true;
    }
    if(ScoutCamera&&(K==EKeys::Q||K==EKeys::Tab||K==EKeys::B||K==EKeys::F||K==EKeys::CapsLock||K==EKeys::LeftMouseButton))return true;
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,
        EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
    int CommandIndex=-1;
    if(bAdminPanel)for(int I=0;I<10;++I)if(K==Keys[I])CommandIndex=I;
    const int Delta=bAdminPanel?(K==EKeys::Right?15:K==EKeys::Left?-15:0):0;
    if(!Hot&&CommandIndex<0&&!Delta)return false;
    if(Event!=IE_Pressed&&!(Delta&&Event==IE_Repeat))return true;
    AdminRound=S->Round;
    if(K==EKeys::F8){bAdminPanel=!bAdminPanel;bCleanView=false;bGuideOpen=false;return true;}
    if(K==EKeys::F10){bAdminPanel=false;bCleanView=!bCleanView;return true;}
    if(K==EKeys::F5||K==EKeys::F9)
    {
        const bool Body=K==EKeys::F9;
        const bool Stop=Body?bHostFlight:ScoutCamera!=nullptr;
        EndFlight();
        if(Stop||!H->CanAct()||H->Carry||H->Casualty||H->bGliding||D->IsTrapped(H))return true;
        auto* M=H->GetCharacterMovement();
        if(!Body&&!M->IsMovingOnGround())return true;
        FlushPressedKeys();
        H->UnCrouch();
        M->StopMovementImmediately();
        if(Body)
        {
            SavedFlySpeed=M->MaxFlySpeed;
            bHostFlight=true;
            M->SetMovementMode(MOVE_Flying);
        }
        else
        {
            FVector Eye;FRotator View;
            GetPlayerViewPoint(Eye,View);
            ScoutCamera=GetWorld()->SpawnActor<ACameraActor>(Eye,View);
            if(ScoutCamera)
            {
                ScoutCamera->GetCameraComponent()->bConstrainAspectRatio=false;
                ScoutCamera->GetCameraComponent()->SetFieldOfView(FOV);
                SetViewTarget(ScoutCamera);
            }
        }
        return true;
    }
    auto& Clock=S->HostClock;
    const float Now=D->Life->SolarMinute();
    if(Clock.Round!=S->Round)Clock=FHostClock{};
    Clock.Round=S->Round;
    Clock.Minute=Now;
    Clock.Epoch=S->GetServerWorldTimeSeconds();
    auto Lamps=[&](bool On)
    {
        if(auto* P=APopDevices::Find(GetWorld())){P->LightOn=On;P->ForceNetUpdate();}
        if(D->Kitchen)D->Kitchen->Set(EKitchenDevice::Lamp,On);
    };
    if(K==EKeys::F7)CommandIndex=5;
    if(Delta)Clock.Minute=FMath::Fmod(Now+1440.f+Delta,1440.f);
    else if(CommandIndex>=0&&CommandIndex<6)
    {
        constexpr int Times[]={330,480,780,1110,1215,1380};
        Clock.Minute=Times[CommandIndex];
        if(CommandIndex==5)Lamps(false);
    }
    else if(CommandIndex==6)Clock.Rate=Clock.Rate?0:1;
    else if(CommandIndex==7)Clock.Rate=Clock.Rate==1?4:Clock.Rate==4?12:1;
    else if(CommandIndex==8){if(auto* P=APopDevices::Find(GetWorld()))Lamps(!P->LightOn);}
    else if(CommandIndex==9)Clock=FHostClock{};
    S->ForceNetUpdate();
    return true;
}

void ATinyController::AdminTick(float Dt)
{
    if(!bHostFlight&&!ScoutCamera&&!bAdminPanel&&!bCleanView)return;
    auto* S=GetWorld()->GetGameState<ATinyState>();
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(!S||!H||S->Round!=AdminRound||S->DeliveredMask==7||S->bLobby||InIntro()||!H->CanAct())
    {
        EndFlight();
        bCleanView=bAdminPanel=false;
        return;
    }
    auto* M=H->GetCharacterMovement();
    if(H->bHostLanding&&!M->IsFalling())H->bHostLanding=false;
    if(bHostFlight&&!M->IsFlying())EndFlight();
    if(Screen){if(bHostFlight)M->StopMovementImmediately();bCleanView=bAdminPanel=false;return;}
    if(!bHostFlight&&!ScoutCamera)return;
    const FRotator View=ScoutCamera?ScoutCamera->GetActorRotation():GetControlRotation();
    auto Axis=[&](FKey A,FKey B){return double(IsInputKeyDown(A))-double(IsInputKeyDown(B));};
    const FVector Dir=(View.Vector()*Axis(EKeys::W,EKeys::S)+FRotator(0,View.Yaw+90,0).Vector()*Axis(EKeys::D,EKeys::A)
        +FVector::UpVector*Axis(EKeys::SpaceBar,EKeys::LeftControl)).GetSafeNormal();
    const float Speed=IsInputKeyDown(EKeys::LeftShift)?5600.f:1450.f;
    if(ScoutCamera)ScoutCamera->AddActorWorldOffset(Dir*Speed*Dt);
    else
    {
        M->MaxFlySpeed=Speed;
        M->Velocity=Dir*Speed;
    }
}


void ATinyController::CheckAdmin(float Dt)
{
#if !UE_BUILD_SHIPPING
    TimeInGame+=Dt;
    Duration+=Dt;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* S=GetWorld()->GetGameState<ATinyState>();
    auto* D=ADisasterManager::Find(GetWorld());
    if(!H||!D||!S||!S->Round||Duration<1.3f||TestStep<0)return;
    if(InIntro()){SkipIntro();return;}
    auto Press=[&](FKey K){return InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Pressed,1.f));};
    auto Lift=[&](bool Down){InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::SpaceBar,Down?IE_Pressed:IE_Released,Down?1.f:0.f));};
    auto Fail=[&](){
        UE_LOG(LogTemp,Error,TEXT("TD admin FAIL step=%d screen=%d"),TestStep,Screen);
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    auto Shot=[&](const TCHAR* File){
        if(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),File),true,false);
    };
    static double Start=0.,Height=0.,Gain=0.;
    switch(TestStep)
    {
    case 0:
        Start=S->StartedAt;
        if(!Press(EKeys::F8)||!Press(EKeys::F7)||!Press(EKeys::Seven)||!bAdminPanel){Fail();return;}
        break;
    case 1:
        if(D->Life->MinutesOfDay()!=1380||S->HostClock.Rate||Start!=S->StartedAt){Fail();return;}
        Shot(TEXT("HostPanel.png"));break;
    case 2:
        Press(EKeys::Left);
        if(D->Life->MinutesOfDay()!=1365){Fail();return;}
        Press(EKeys::Three);Press(EKeys::Eight);Press(EKeys::Eight);
        if(S->HostClock.Rate!=4||D->Life->Night()>.01f){Fail();return;}
        Press(EKeys::F8);Press(EKeys::F5);
        if(!ScoutCamera||GetViewTarget()!=ScoutCamera){Fail();return;}
        ScoutCamera->SetActorLocationAndRotation(FVector(-10900,1200,4260),FRotator(-20,-18,0));
        Press(EKeys::F10);
        break;
    case 3:
        if(!bCleanView||!ScoutCamera){Fail();return;}
        Shot(TEXT("HostScout.png"));break;
    case 4:
        Press(EKeys::F10);Press(EKeys::F5);
        H->SetActorLocation(FVector(-3924,-3780,110),false,nullptr,ETeleportType::TeleportPhysics);
        Press(EKeys::F9);
        if(ScoutCamera||!bHostFlight||!H->GetCharacterMovement()->IsFlying()){Fail();return;}
        Height=H->GetActorLocation().Z;
        Lift(true);
        break;
    case 5:
        Lift(false);
        Gain=H->GetActorLocation().Z-Height;
        if(!bHostFlight||Gain<400.){Fail();return;}
        Press(EKeys::F9);Press(EKeys::F8);Press(EKeys::Zero);Press(EKeys::F8);break;
    default:
        if(Duration<5.f&&H->GetCharacterMovement()->IsFalling())return;
        UE_LOG(LogTemp,Display,TEXT("TD admin grounded=%d gain=%.1f hp=%.1f round=%d"),H->GetCharacterMovement()->IsMovingOnGround(),Gain,H->Health,S->HostClock.Round);
        if(S->HostClock.Round!=-1||S->StartedAt!=Start||bHostFlight||bAdminPanel||GetViewTarget()!=H||H->Health<99.f||!H->GetCharacterMovement()->IsMovingOnGround()){Fail();return;}
        UE_LOG(LogTemp,Display,TEXT("TD admin PASS clock freeze rate restore camera HUD fly land gain=%.1f"),Gain);
        TestStep=-1;FPlatformMisc::RequestExit(false);return;
    }
    Duration=0; ++TestStep;
#endif
}
