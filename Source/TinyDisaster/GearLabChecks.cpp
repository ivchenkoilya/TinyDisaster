#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"

// -TDPlay -TDGearLab. Test the equipment path independently of shop prices.
// Use field actions on the isolated profile, including a real grapnel traversal.
void ATinyController::CheckGearLab(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(TestStep<0||!IsLocalController()||GetNetMode()!=NM_Standalone)return;
    TimeInGame+=Dt;
    Duration+=Dt;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD gearlab FAIL step=%d %s"),TestStep,Reason);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Duration>30.f){Fail(TEXT("timeout"));return;}
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero||!Profile||!Visitor.IsValid()||TimeInGame<(TestStep?.58f:1.4f))return;
    if(InIntro()){SkipIntro();return;}
    auto* Pack=Hero->Pack.Get();
    auto* Move=Hero->GetCharacterMovement();
    auto Shot=[&](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    switch(TestStep)
    {
    case 0:
    {
        const TArray<uint8> Legacy={1,2,3,4,5,0};
        Pack->Restore(Legacy);
        if(Pack->MaxWeight()!=1500||Pack->MaxSlots()!=6||Pack->HealthAt(0)!=100||Pack->Healing()!=65)
        {Fail(TEXT("baseline"));return;}
        Pack->Configure({0,1,1,1,1,1,1},1,2,1,2);
        if(Pack->MaxWeight()!=1900||Pack->Cells.Num()!=7||Pack->BeamRange()!=3250||Pack->LampMinutes()!=15)
        {Fail(TEXT("workshop"));return;}
        auto& R=Profile->Personal;
        R.Tiers={0,2,2,2,2,2,2};
        R.Dress={2,1,2,1};
        RefreshGear();
        Pack->Restore(Legacy,{60,0,85,0,53,0});
        if(Pack->MaxWeight()!=2300||Pack->Cells.Num()!=8||Pack->Has(2)||!Pack->Has(4)||
           Pack->HookRange()!=9360||Pack->HookSpeed()!=1360||Pack->LampMinutes()!=20||Pack->SinkRate()!=196)
        {Fail(TEXT("lab"));return;}
        Pack->ServerUse(1,2);
        if(Pack->bLight||!Pack->Repair(1)||Pack->Repair(1)||Pack->Repair(3)||Pack->Repair(255))
        {Fail(TEXT("repair"));return;}
        if(!Pack->Supply(2)||!Pack->Supply(4)||!Pack->Supply(5)||Pack->Supply(4)||Pack->Supply(7))
        {Fail(TEXT("craft capacity"));return;}
        Pack->ServerMove(0,7,1);
        Pack->ServerMove(0,7,1);
        if(Pack->At(7)!=1||Pack->HealthAt(7)!=60||Pack->HealthAt(0)!=100)
        {Fail(TEXT("slot durability"));return;}
        Hero->Health=6.f;
        Pack->ServerUse(3,4);
        if(Hero->Health!=97.f||Pack->At(3)!=0){Fail(TEXT("healing"));return;}
        Hero->Harm(50.f);
        if(!FMath::IsNearlyEqual(Hero->Health,56.f)){Fail(TEXT("pads"));return;}
        auto* Loaded=UExpeditionProfile::Open(this);
        if(!Loaded||Loaded->Loadout!=Pack->Cells||Loaded->Condition!=Pack->Condition||
           Loaded->Personal.Dress!=R.Dress||Loaded->Personal.Tiers!=R.Tiers)
        {Fail(TEXT("save roundtrip"));return;}
        Inventory();
        SetPause(false);
        if(Screen!=4){Fail(TEXT("inventory"));return;}
        Selection=7;
        break;
    }
    case 1:
    {
        auto* Skin=Hero->FindComponentByClass<UPoseableMeshComponent>();
        if(!Skin||!Cast<UMaterialInstanceDynamic>(Skin->GetMaterial(0)))
        {Fail(TEXT("wardrobe shader"));return;}
        Shot(TEXT("LabPack.png"));
        break;
    }
    case 2:
        ResumePlay();
        Torch();
        if(!Pack->bLight){Fail(TEXT("F"));return;}
        break;
    case 3:
        Shot(TEXT("LabWardrobe.png"));
        break;
    case 4:
        Torch();
        Move->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(FVector(1051,-2750,127),FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(26,90,0));
        Move->SetMovementMode(MOVE_Falling);
        break;
    case 5:
    {
        if(!Move->IsMovingOnGround())return;
        if(!Hero->bFirstPerson)Hero->ToggleView();
        const FVector Eye=Hero->GetPawnViewLocation();
        FCollisionQueryParams Q(SCENE_QUERY_STAT(LabAim),true,Hero);
        for(double Offset:{70.,46.,25.,105.,130.,159.,196.})
        {
            const FVector Start(Eye.X,Eye.Y,1350.-Offset);
            FHitResult Face;
            if(!GetWorld()->LineTraceSingleByChannel(Face,Start,Start+FVector(0,760,0),ECC_Visibility,Q)||
                Face.bStartPenetrating||FMath::Abs(Face.ImpactNormal.Z)>.4)continue;
            SetControlRotation((Face.ImpactPoint-Eye).Rotation());
            ++TestStep;
            TimeInGame=0.f;
            return;
        }
        Fail(TEXT("no fascia"));return;
    }
    case 6:
        Quick(7);
        if(!Hero->Climb->IsOnLine()||Pack->HealthAt(7)!=56)
        {Fail(TEXT("upgraded hook"));return;}
        Hero->Climb->ServerDrive(1);
        break;
    default:
        if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
        if(FMath::Abs(Hero->GetActorLocation().Z-1442.)>15.||TimeInGame>2.4f)
        {Fail(TEXT("pull speed"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD gearlab PASS grades=3 slots=8 condition repair supply healing pads save wardrobe lamp hook=%.2fs"),TimeInGame);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    ++TestStep;
    TimeInGame=0.f;
#endif
}
