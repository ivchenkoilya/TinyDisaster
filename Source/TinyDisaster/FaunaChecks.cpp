#include "NightFauna.h"
#if !UE_BUILD_SHIPPING
#include "DisasterManager.h"
#include "HouseLife.h"
#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ANightFauna::Check(double T)
{
    if(TestStep<0)return;
    auto* PC=Cast<ATinyController>(GetWorld()->GetFirstPlayerController());
    auto* H=PC?Cast<ATinyCharacter>(PC->GetPawn()):nullptr;
    if(!H||!PC->Profile||T<1.45)return;
    if(PC->InIntro()){PC->SkipIntro();return;}
    using Action=EFaunaMotion;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD fauna FAIL step=%d %s pos=%s hp=%.1f"),TestStep,Reason,
            *H->GetActorLocation().ToString(),H->Health);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    const double Time=T-TestAt;
    if(TestStep>0&&Time>6.){Fail(TEXT("timeout"));return;}
    auto Next=[&](){++TestStep;TestAt=T;};
    auto Shot=[](const TCHAR* File)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),File),true,false);
    };
    const FVector Origin(-24970,100,0);
    auto Move=[&](FVector P)
    {
        H->GetCharacterMovement()->StopMovementImmediately();
        H->SetActorLocationAndRotation(P,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        H->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        PC->SetControlRotation(FRotator(-13,0,0));
    };
    auto Stage=[&](int Index)
    {
        for(int J=0;J<Count;++J)
        {
            Tracks[J]=FFaunaTrack{};
            Minds[J]=FMind{};
        }
        auto& B=Tracks[Index];
        B.Nest=B.From=B.To=Origin+FVector(0,0,.6);
        B.Facing=128;
        B.Motion=Action::Rest;
        Minds[Index].Goal=B.Nest;
        Minds[Index].NextTurn=T+8.;
    };
    switch(TestStep)
    {
    case 0:
    {
        if(!UExpeditionProfile::Slot().StartsWith(TEXT("TD_Test_"))){Fail(TEXT("save isolation"));return;}
        for(int I=0;I<Count;++I)
            if(Tracks[I].Nest.IsNearlyZero()||!Art[I]){Fail(TEXT("nest or model"));return;}
        FVector Blocked(-35100,-2470,0);
        if(Step({-33300,-2470,0},Blocked,22.)||
            House->Life->ClearSight({-33300,-2470,38},{-35100,-2470,38}))
        {Fail(TEXT("shared wall"));return;}
        House->Life->QuietUntil=T+120.;
        House->Life->bPreviewNight=true;
        PC->bSimpleSpider=false;
        Move(Origin+FVector(-1320,0,99));
        Stage(0);
        auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
        TestCamera=Cam;
        Cam->GetCameraComponent()->SetFieldOfView(49.f);
        const FVector Eye=Origin+FVector(-255,219,132);
        Cam->SetActorLocationAndRotation(Eye,(Origin+FVector(51,0,24)-Eye).Rotation());
        PC->SetViewTarget(Cam);
        Next();
        break;
    }
    case 1:
        if(Time<1.6)return;
        if(Hunting()){Fail(TEXT("stationary detection"));return;}
        PC->Torch();
        if(!H->Pack->bLight){Fail(TEXT("torch"));return;}
        Shot(TEXT("Stalker.png"));
        Next();break;
    case 2:
        if(Tracks[0].Motion!=Action::Bolt)return;
        Shot(TEXT("Silk.png"));
        Next();break;
    case 3:
        if(Time<.7)return;
        PC->Torch();
        PC->bSimpleSpider=true;
        Stage(0);
        Move(Origin+FVector(-118,0,98));
        TestHealth=H->Health;
        Next();break;
    case 4:
        if(Tracks[0].Motion!=Action::Rear)return;
        if(!Hunting()||H->Health!=TestHealth){Fail(TEXT("telegraph"));return;}
        Next();break;
    case 5:
        if(H->Health>=TestHealth)return;
        PC->bSimpleSpider=false;
        Stage(4);
        Move(Origin+FVector(-1220,0,99));
        Next();break;
    case 6:
        if(Time<1.05)return;
        PC->Torch();
        Shot(TEXT("Feelers.png"));
        Next();break;
    case 7:
        if(Tracks[4].Motion!=Action::Bolt)return;
        Shot(TEXT("Skitter.png"));
        TestHealth=H->Health;
        Next();break;
    case 8:
        if(Time<.6)return;
        if(H->Health<TestHealth||FVector::Dist2D(Origin,Tracks[4].To)<195.)
        {Fail(TEXT("roach escape"));return;}
        PC->Torch();
        PC->SetViewTarget(H);
        Move(ATinyState::Crate()+FVector(0,0,95));
        Stage(0);
        Tracks[0].Nest=Tracks[0].From=Tracks[0].To=ATinyState::Crate();
        Next();break;
    case 9:
        if(Time<1.6)return;
        if(Hunting()||H->Health<TestHealth){Fail(TEXT("safe base"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD fauna PASS nests=%d occlusion=1 torch=1 spider=1 cocoon=1 roach=1 refuge=1"),Count);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
        break;
    }
}
#endif
