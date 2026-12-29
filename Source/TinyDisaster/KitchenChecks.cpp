#include "TinyController.h"
#include "DisasterManager.h"
#include "KitchenLife.h"
#include "HouseLife.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyClimb.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckKitchen(float Dt)
{
#if !UE_BUILD_SHIPPING
    using D=EKitchenDevice;
    using E=EKitchenEvent;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* Manager=ADisasterManager::Find(GetWorld());
    if(!H||!Manager||!Manager->Kitchen||!IsLocalController()||TestStep<0)return;
    auto* K=Manager->Kitchen.Get();
    auto* M=H->GetCharacterMovement();
    if(InIntro()){SkipIntro();return;}
    TimeInGame+=Dt;
    Duration+=Dt;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD kitchen FAIL step=%d at=%s reason=%s"),TestStep,*H->GetActorLocation().ToString(),Why);
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    auto Next=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("TD kitchen check step=%d t=%.2f hp=%.1f pos=%s"),TestStep,TimeInGame,H->Health,*H->GetActorLocation().ToString());
        ++TestStep;Duration=0;
    };
    auto Set=[&](FVector P,double Yaw,double Pitch,bool First=false)
    {
        H->Climb->Cancel();
        M->StopMovementImmediately();
        H->SetActorLocationAndRotation(P,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        M->SetMovementMode(MOVE_Falling);
        SetControlRotation(FRotator(Pitch,Yaw,0));
        if(H->bFirstPerson!=First)H->ToggleView();
    };
    auto Shot=[&](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))return;
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    if(TimeInGame>99.f){Fail(TEXT("timeout"));return;}
    if(Duration<.45f)return;
    FVector Flow;
    const FVector Center(-44300,-8500,0);
    switch(TestStep)
    {
    case 0:
        if(Duration<2.f)return;
        Manager->Life->QuietUntil=K->Now()+300.;
        K->NextEvent=K->Now()+300.;
        Set({-33080,-5508,103},180,10);
        Next();break;
    case 1:
        if(Duration<1.7f)return;
        Shot(TEXT("KitchenDoor.png"));Next();break;
    case 2:
        if(Duration>9.f){Fail(TEXT("threshold"));return;}
        if(H->GetActorLocation().X> -35600){H->AddMovementInput(-FVector::ForwardVector);return;}
        Next();break;
    case 3:
        if(!M->IsMovingOnGround()||!K->Inside(H->GetActorLocation())){Fail(TEXT("kitchen footing"));return;}
        Set({-37800,-9564,101},-90,34);Next();break;
    case 4:
        if(!H->Climb->CanMount(1)){Fail(TEXT("tea towel unreachable"));return;}
        H->Climb->ServerDrive(1);
        Next();break;
    case 5:
        if(H->Climb->IsClimbing())return;
        if(H->GetActorLocation().Z<3300.){Fail(TEXT("tea towel exit"));return;}
        Set({-37920,-10155,3353},-163,7);Next();break;
    case 6:
        if(Duration<2.1f)return;
        if(H->GetActorLocation().Z<3300.||!M->IsMovingOnGround()){Fail(TEXT("worktop floor"));return;}
        Shot(TEXT("KitchenWorktop.png"));Next();break;
    case 7:
        K->Set(D::Microwave,true);K->Set(D::Oven,true);K->Set(D::Lamp,false);
        Set({-40874,-3100,101},180,28);Next();break;
    case 8:
        if(!H->Climb->CanMount(1)){Fail(TEXT("runner unreachable"));return;}
        H->Climb->ServerDrive(1);
        Next();break;
    case 9:
        if(H->Climb->IsClimbing())return;
        if(H->GetActorLocation().Z<2750.){Fail(TEXT("runner exit"));return;}
        K->Set(D::Lamp,true);K->Set(D::Microwave,false);K->Set(D::Oven,false);
        Set({-43120,-2380,2820},-90,11);Next();break;
    case 10:
        if(Duration<1.65f)return;
        Shot(TEXT("KitchenDining.png"));Next();break;
    case 11:
        Set({-48595,-9550,99},-90,5,true);Next();break;
    case 12:
        if(K->Focus(H)!=D::Fridge){Fail(TEXT("release focus"));return;}
        H->ServerAction();Next();break;
    case 13:
        if(Duration<1.2f)return;
        if(K->Motion(D::Fridge)<.99f){Fail(TEXT("fridge latch"));return;}
        Set({-49900,-10500,914},-90,8);Next();break;
    case 14:
        if(Duration<6.)return;
        Shot(TEXT("KitchenCold.png"));Next();break;
    case 15:
        if(Duration<6.7f)return;
        if(H->Health>=100||K->Chill[0]<150){Fail(TEXT("cold damage"));return;}
        Set({-41800,-10280,3350},-36,14);
        K->Set(D::Fridge,false);
        K->Begin(E::Hot);K->Set(D::Kettle,true);Next();break;
    case 16:
        if(Duration<10.f)return;
        if(K->Heat()<.95||!K->Venting({-39332,-10680,4050})){Fail(TEXT("thermal ramp"));return;}
        Shot(TEXT("KitchenHeat.png"));Next();break;
    case 17:
        Set({-41200,-10680,3430},0,10);
        Samples=FMath::RoundToInt(H->Health);Next();break;
    case 18:
        if(Duration<1.6f)return;
        if(H->Health>=Samples){Fail(TEXT("burn"));return;}
        K->Set(D::Stove,false);
        Set({-39335,-10680,3945},-104,7);
        Next();break;
    case 19:
        if(H->GetActorLocation().Z<4000){Fail(TEXT("steam lift"));return;}
        K->Begin(E::Dishes);
        Set({-38500,-2710,110},154,26);Next();break;
    case 20:
        if(Duration<5.)return;
        if(!K->bHitFloor||!K->Saucer||K->Saucer->GetComponentLocation().Z>8.){Fail(TEXT("impact"));return;}
        // Sample all four spill footprints before observing a live sink overflow.
        for(uint8 I=0;I<4;++I)
        {
            K->Incident.Source=I;
            K->Incident.Kind=E::Flood;
            K->Incident.Start=K->Now()-14.;
            FVector C,R;
            K->FloodShape(K->Now(),C,R);
            if(R.Z<100.||K->Water({C.X,C.Y,0.},Flow)<100.||
                K->Water({C.X+R.X*.99,C.Y,0.},Flow)>=50.||
                K->Water({C.X+R.X,C.Y,0.},Flow)!=0.f)
            {Fail(TEXT("spill boundary"));return;}
        }
        K->Begin(E::Flood,1);
        Set({-44550,-3530,2820},-84,-31,true);
        Samples=0;Next();break;
    case 21:
        if(!Samples)for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            if(It->Model!=TEXT("Berry")||!It->Body->IsSimulatingPhysics())continue;
            const FVector B=It->GetActorLocation();
            if(B.Z>100.&&B.Y> -7700.&&K->Water(B-FVector(0,0,60.),Flow)>90.)
            {
                Samples=1;
                UE_LOG(LogTemp,Display,TEXT("TD kitchen floating berry at %s"),*B.ToString());
                break;
            }
        }
        if(Duration<11.f)return;
        if(!Samples){Fail(TEXT("floating prop"));return;}
        if(K->Water(Center,Flow)<180.||Flow.Size2D()<100.||K->Heat()>.05f){Fail(TEXT("current or cooling"));return;}
        if(K->Water({-44300,-8500,530},Flow)>0||K->Water({-38500,-8900,0},Flow)>0){Fail(TEXT("dry ground"));return;}
        Shot(TEXT("KitchenFlood.png"));Next();break;
    case 22:
        Manager->Life->bPreviewNight=true;
        Set({-43700,-2200,2810},-92,14);Next();break;
    case 23:
        if(Duration<1.85f)return;
        Shot(TEXT("KitchenNight.png"));Next();break;
    case 24:
        Manager->Life->bPreviewNight=false;
        K->Begin(E::Calm);
        Set({-40000,-6650,99},-90,50,true);
        Next();break;
    case 25:
        SetControlRotation((FVector(-40000,-10855,5140)-H->GetPawnViewLocation()).Rotation());
        Next();break;
    case 26:
        H->Climb->FireHook(0);
        if(!H->Climb->IsOnLine()){Fail(TEXT("hook to open shelf"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD kitchen grapple anchor %s"),*H->Climb->AnchorPoint().ToString());
        H->Climb->ServerDrive(1);
        Next();break;
    case 27:
        if((H->Climb->IsClimbing()||M->IsFalling())&&Duration<9.f)return;
        if(H->GetActorLocation().Z<5300||!M->IsMovingOnGround()){Fail(TEXT("shelf landing"));return;}
        H->ToggleView();
        SetControlRotation(FRotator(-23,83,0));
        Next();break;
    case 28:
        if(Duration<1.f)return;
        Shot(TEXT("KitchenShelf.png"));Next();break;
    case 29:
        UE_LOG(LogTemp,Display,TEXT("TD kitchen PASS crossing=1 textiles=2 cold=1 burn=1 steam=1 impact=1 water=1 drift=1 hook=1"));
        TestStep=-1;FPlatformMisc::RequestExit(false);break;
    }
#endif
}
