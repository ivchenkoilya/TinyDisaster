#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "IntroStudio.h"
#include "PopSet.h"
#include "PopDevices.h"
#include "HouseLife.h"
#include "DisasterManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckWorkshop(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(TestStep<0)return;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* Robot=ADisasterManager::Find(GetWorld());
    Duration+=Dt;TimeInGame+=Dt;
    auto Fail=[&](const TCHAR* Message)
    {
        UE_LOG(LogTemp,Error,TEXT("TD workshop FAIL step=%d reason=%s location=%s"),TestStep,Message,
            H?*H->GetActorLocation().ToString():TEXT("no pawn"));
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>55.f){Fail(TEXT("timeout"));return;}
    if(!H||!Robot||!Robot->Life||!Profile)return;
    auto* Life=Robot->Life.Get();
    Life->NextVisit=Life->NextEvent=Life->Now()+200;
    auto Next=[&](){++TestStep;Duration=0;};
    auto Shot=[](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    auto Aim=[&](FVector Eye,FVector Focus,float Lens=72.f)
    {
        if(!FilmCamera)FilmCamera=GetWorld()->SpawnActor<ACameraActor>();
        FilmCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        FilmCamera->GetCameraComponent()->SetFieldOfView(Lens);
        SetViewTarget(FilmCamera);
    };
    auto Warp=[&](FVector P)
    {
        auto* Move=H->GetCharacterMovement();
        Move->StopMovementImmediately();
        Move->ClearAccumulatedForces();
        H->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
    };
    if(TestStep==0)
    {
        if(TimeInGame<3.f)return;
        bHasPlayedIntro=true;IntroLeft=32.f;Next();return;
    }
    if(TestStep<6)
    {
        constexpr float Times[]={0.f,2.4f,8.26f,11.5f,16.43f,21.2f};
        static const TCHAR* Files[]={TEXT(""),TEXT("Lab.png"),TEXT("LabStart.png"),TEXT("LabField.png"),
                                      TEXT("Shrink.png"),TEXT("Arrival.png")};
        // Capture before mutating the cinematic clock. HUD captions are
        // evaluated later in the render frame than the camera transform.
        if(TestStep>1&&Samples!=TestStep)
        {
            Samples=TestStep;
            IntroLeft=32.f-Times[TestStep];
            return;
        }
        if(Duration<(TestStep==1?Times[1]:.74f))return;
        if(TestStep<=4)
        {
            if(!IsValid(Studio)){Fail(TEXT("missing laboratory"));return;}
            TInlineComponentArray<UStaticMeshComponent*> Parts(Studio);
            for(const auto* C:Parts)if(!C->GetStaticMesh()){Fail(TEXT("missing laboratory prop"));return;}
            if(Parts.Num()<8){Fail(TEXT("incomplete set"));return;}
        }
        Shot(Files[TestStep]);
        Next();return;
    }
    if(TestStep==6&&InIntro()){SkipIntro();return;}
    if(TestStep==7||TestStep==9)
    {
        const bool East=TestStep==7;
        const auto P=H->GetActorLocation();
        if(Duration>6.5f||P.Z<50.){Fail(TEXT("curtain blocked pawn or missing floor"));return;}
        if(East?P.X<6380.:P.Y> -7820.)
        {
            H->AddMovementInput(East?FVector(1,0,0):FVector(0,-1,0),1.f,true);
            if(East&&Life->Contacts.IsValidIndex(H->Seat)&&Life->Contacts[H->Seat].Z>0&&!Samples)
            {
                Samples=1;Shot(TEXT("Drape.png"));
            }
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("TD workshop walked window=%d xyz=%s"),TestStep,*P.ToString());
        Next();return;
    }
    if(Duration<.84f)return;
    switch(TestStep)
    {
    case 6:
        if(IsValid(Studio)||InIntro()){Fail(TEXT("intro cleanup"));return;}
        Samples=0;Warp({5250,-3810,111});Aim({4831,-3224,164},{5800,-3810,136});Next();break;
    case 8:Warp({-14550,-6800,111});Next();break;
    case 10:
    {
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(TDWorkshopProbe),false,H);
        if(!GetWorld()->LineTraceSingleByChannel(Hit,{6350,-3810,110},{7500,-3810,110},ECC_Pawn,Params))
        {Fail(TEXT("window wall absent"));return;}
        if(!GetWorld()->LineTraceSingleByChannel(Hit,{619,-107,114},{619,-107,-60},ECC_Pawn,Params))
        {Fail(TEXT("rug floor absent"));return;}
        Warp({-3780,-3300,131});
        Aim({-3075,-4890,173},{-2580,-5700,201},87);Next();break;
    }
    case 11:Shot(TEXT("Workshop.png"));Next();break;
    case 12:Aim({-2482,-5246,223},{-1981,-5268,236},63);Next();break;
    case 13:Shot(TEXT("Board.png"));Next();break;
    case 14:Aim({-2791,-5313,284},{-2466,-5769,233},65);Next();break;
    case 15:Shot(TEXT("ToolRack.png"));Next();break;
    case 16:Aim({-2262,-5095,297},{-2138,-5670,141},55);Next();break;
    case 17:Shot(TEXT("Receiver.png"));Next();break;
    case 18:Aim({-559,660,2910},{-170,-7900,4650},64);Next();break;
    case 19:Shot(TEXT("Prints.png"));Next();break;
    case 20:Aim({3160,3870,1870},{2570,4210,1622},62);Next();break;
    case 21:Shot(TEXT("SeatBridge.png"));Next();break;
    case 22:Aim({-27100,-770,5000},{-34000,-430,5570},58);Next();break;
    case 23:Shot(TEXT("Valley.png"));Next();break;
    case 24:Aim({-9620,-3210,6270},{-9421,-8066,7720},56);Next();break;
    case 25:Shot(TEXT("Folio.png"));Next();break;
    case 26:
    {
        auto* Devices=APopDevices::Find(GetWorld());
        if(!Devices||!Life->Broadcast){Fail(TEXT("missing broadcast"));return;}
        Devices->TVOn=true;
        Aim({-262,1940,3262},{299,7365,3654},58);Next();break;
    }
    case 27:
        if(!Life->Screen->IsVisible()||Life->BroadcastFrame==INDEX_NONE){Fail(TEXT("TV did not start"));return;}
        Samples=Life->BroadcastFrame;
        Shot(TEXT("Broadcast.png"));Next();break;
    case 28:
        if(Samples==Life->BroadcastFrame){Fail(TEXT("TV frame stalled"));return;}
        Shot(TEXT("BroadcastNext.png"));Next();break;
    case 29:Aim({3640,-6534,7428},{6700,-6649,7427},52);Next();break;
    case 30:
        UE_LOG(LogTemp,Display,TEXT("TD workshop clock %02d:%02d"),Life->MinutesOfDay()/60,Life->MinutesOfDay()%60);
        Shot(TEXT("Clock.png"));Next();break;
    case 31:
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(TDShelter),false,H);
        for(FVector P:{FVector(2650,4750,112),FVector(-11200,-3360,112),FVector(-14900,3520,112),FVector(-25000,-4100,112)})
        {
            if(!UPopSet::ShelterAt(P)||UPopSet::ShelterAt(P+FVector(0,350,0))||
               !GetWorld()->LineTraceTestByChannel(P,P+FVector(0,0,315),ECC_Pawn,Query)||
               GetWorld()->SweepTestByChannel(P-FVector(0,416,0),P+FVector(0,416,0),FQuat::Identity,
                   ECC_Pawn,H->GetCapsuleComponent()->GetCollisionShape(),Query))
            {Fail(TEXT("shelter geometry"));return;}
        }
        Aim({-10920,-2430,210},{-11200,-3360,135},67);Next();break;
    }
    case 32:Shot(TEXT("Refuge.png"));Next();break;
    case 33:
        UE_LOG(LogTemp,Display,TEXT("TD workshop PASS lab=1 cleanup=1 windows=2 walls=1 tv=1 shelters=4"));
        TestStep=-1;FPlatformMisc::RequestExit(false);break;
    }
#endif
}
