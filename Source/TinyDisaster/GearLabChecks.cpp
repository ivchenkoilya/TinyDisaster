#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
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
    if(!Hero||!Profile||!Visitor.IsValid())return;
    if(TestStep==11)
    {
        const FVector Stroke=Hero->Pack->ApplyWater(50.f,FVector::ZeroVector,Dt);
        Samples=FMath::Max(Samples,FMath::RoundToInt(Stroke.Size2D()));
    }
    if(TimeInGame<(TestStep?.58f:1.4f))return;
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
    case 7:
        if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
        if(FMath::Abs(Hero->GetActorLocation().Z-1442.)>15.||TimeInGame>2.4f)
        {Fail(TEXT("pull speed"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD gearlab hook=%.2fs"),TimeInGame);
        if(Hero->bFirstPerson)Hero->ToggleView();
        Hero->Recover(true);
        break;
    case 8:
    {
        auto& Record=Profile->Personal;
        const auto* State=GetWorld()->GetGameState<ATinyState>();
        if(!State||!State->AtBase(Hero->GetActorLocation())){Fail(TEXT("workshop position"));return;}
        Record.Crumbs=2400;Record.Scrap=200;Record.XP=1200;Record.Core=12;
        Pack->Restore({0,0,0,0,0,0});
        CommitRecord(0);
        const auto Trade=[&](int Station,int Id){
            ServerTrade(Station,Id,Record.Revision,State->StoryStep+10*State->BaseLevel);
        };
        for(int Id=8;Id<=13;++Id)
        {
            if(!Pack->Icons.IsValidIndex(Id)||!Pack->Icons[Id]){Fail(TEXT("gear icon"));return;}
            const TCHAR* Key=Pack->Spec(Id).Asset;
            if(!LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Gear/SM_%s.SM_%s"),Key,Key)))
            {Fail(TEXT("gear mesh"));return;}
            if(Id%2){Trade(2,200+Id);Trade(0,220+Id);}
            else Trade(1,320+Id);
            Trade(1,300+Id);Trade(0,300+Id);
            if(Pack->At(Id-8)!=Id||Pack->Rank(Id)!=2||Record.Materials[Id])
            {Fail(TEXT("kitchen shop / blueprint / tier"));return;}
        }
        const auto Before=Pack->Cells;
        Pack->Restore({8,9,10,11,12,255});
        if(Pack->Cells!=Before||Pack->Supply(UFieldPack::ToolCount)){Fail(TEXT("invalid tool accepted"));return;}
        Pack->ServerUse(3,11);
        Pack->Scorch(4.f);
        Pack->ServerMove(3,6,11);
        if(!Pack->IsFitted(6)){Fail(TEXT("foil slot binding"));return;}
        if(Pack->HealthAt(6)!=95){Fail(TEXT("foil wear"));return;}
        if(!FMath::IsNearlyEqual(Pack->Insulation(),.15f,UE_KINDA_SMALL_NUMBER))
        {Fail(TEXT("foil exposure"));return;}
        break;
    }
    case 9:
    {
        Pack->ServerUse(0,8);
        const FVector Flow=Pack->ApplyWater(50.f,FVector(100,0,0),5.f);
        if(!Pack->Afloat()||!FMath::IsNearlyEqual(Flow.X,40.,.01)||Pack->HealthAt(0)!=96)
        {Fail(TEXT("foam raft drift"));return;}
        break;
    }
    case 10:
        Pack->ApplyWater(50.f,FVector::ZeroVector,Dt);
        Pack->ServerUse(2,10);
        Pack->ServerUse(2,10);
        if(Pack->HealthAt(2)!=97){Fail(TEXT("paddle stroke replay"));return;}
        Samples=0;
        break;
    case 11:
    {
        if(Samples<540){Fail(TEXT("paddle thrust"));return;}
        Pack->ServerUse(1,9);
        const FVector Flow=Pack->ApplyWater(50.f,FVector(100,0,0),Dt);
        if(!Pack->Afloat()||Pack->IsFitted(0)||!Pack->IsFitted(1)||!FMath::IsNearlyEqual(Flow.X,18.,.01))
        {Fail(TEXT("cap skiff drift"));return;}
        break;
    }
    case 12:
    {
        Pack->ServerUse(5,13);
        if(Pack->Afloat()||Pack->HaulSpeed()!=300.f){Fail(TEXT("shore or sling"));return;}
        auto* Disk=UExpeditionProfile::Open(this);
        if(!Disk||Disk->Personal.Tiers!=Profile->Personal.Tiers||Disk->Personal.Kit!=Pack->Cells||
           Disk->Personal.Condition!=Pack->Condition)
        {Fail(TEXT("kitchen gear reload"));return;}
        Inventory();SetPause(false);Selection=2;
        if(Screen!=4){Fail(TEXT("kitchen inventory"));return;}
        break;
    }
    case 13:
        Shot(TEXT("KitchenKit.png"));
        break;
    case 14:
    {
        ResumePlay();
        // Known open staging area from the LAN shared lift check.
        Hero->SetActorLocationAndRotation(FVector(-4400,-1120,105),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Move->StopMovementImmediately();
        Move->SetMovementMode(MOVE_Falling);
        auto* TestMate=GetWorld()->SpawnActor<ATinyCharacter>(FVector(-3840,-1120,105),FRotator::ZeroRotator);
        if(!TestMate){Fail(TEXT("casualty spawn"));return;}
        TestMate->Seat=252;
        TestMate->GetCharacterMovement()->bRunPhysicsWithNoController=true;
        TestMate->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        TestMate->Health=0.f;
        TestMate->WakeAt=GetWorld()->GetTimeSeconds()+20.;
        break;
    }
    case 15:
    case 16:
    {
        ATinyCharacter* Target=nullptr;
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)if(It->Seat==252)Target=*It;
        if(!Target){Fail(TEXT("lifeline target"));return;}
        if(TestStep==15)
        {
            SetControlRotation((Target->GetActorLocation()-Hero->GetPawnViewLocation()).Rotation());
            Pack->ServerUse(4,12);
            if(Pack->HealthAt(4)!=94){Fail(TEXT("lifeline cast"));return;}
            break;
        }
        if(!Target->IsDown()||FVector::Dist2D(Target->GetActorLocation(),Hero->GetActorLocation())>420.)
        {Fail(TEXT("casualty tow"));return;}
        Target->Destroy();
        Hero->Recover(true);
        break;
    }
    case 17:
    {
        auto& Record=Profile->Personal;
        const auto* State=GetWorld()->GetGameState<ATinyState>();
        if(!State||!State->AtBase(Hero->GetActorLocation())||Pack->Spares!=2){Fail(TEXT("cell pocket"));return;}
        Record.Crumbs=2400;Record.Scrap=200;Record.XP=1200;Record.Core=12;
        Pack->Restore({0,0,0,0,0,0});
        CommitRecord(0);
        const auto Trade=[&](int Station,int Id){
            ServerTrade(Station,Id,Record.Revision,State->StoryStep+10*State->BaseLevel);
        };
        for(int Id=UFieldPack::Searchlight;Id<UFieldPack::DryCell;++Id)
        {
            if(!Pack->Icons[Id]){Fail(TEXT("night gear icon"));return;}
            if(Id%2){Trade(2,200+Id);Trade(0,220+Id);}
            else Trade(1,320+Id);
            Trade(1,300+Id);Trade(0,300+Id);
            if(Pack->At(Id-UFieldPack::Searchlight)!=Id||Pack->Rank(Id)!=2||Record.Materials[Id])
            {Fail(TEXT("night kit purchase / crafting"));return;}
        }
        Trade(1,359);
        if(Pack->Spares!=3||!Pack->Icons[UFieldPack::DryCell]){Fail(TEXT("buy battery"));return;}
        Inventory();SetPause(false);Selection=1;
        break;
    }
    case 18:
        Shot(TEXT("NightPack.png"));
        break;
    case 19:
    {
        ResumePlay();
        Hero->SetActorLocationAndRotation(FVector(-4400,-1120,105),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Move->StopMovementImmediately();
        Move->SetMovementMode(MOVE_Falling);
        SetControlRotation(FRotator::ZeroRotator);
        Torch();
        if(!Pack->bLight||Pack->BeamRange()!=5240){Fail(TEXT("searchlight"));return;}
        auto* Run=GetWorld()->GetGameState<ATinyState>();
        const auto Mask=Run->DeliveredMask;
        Run->DeliveredMask=7;
        Pack->DrainBattery(600.f,1.f);
        Run->DeliveredMask=Mask;
        if(!Pack->bLight||Pack->LampCharge()!=100){Fail(TEXT("depleted on reward screen"));return;}
        Pack->DrainBattery(451.f,1.f);
        if(Pack->LampCharge()>10||Pack->BeamPower()>=1.f||Pack->BeamPower()<=0.f){Fail(TEXT("low voltage"));return;}
        Pack->DrainBattery(50.f,1.f);
        if(Pack->bLight||Pack->LampCharge()||Pack->BeamPower()!=0.f){Fail(TEXT("cutoff"));return;}
        break;
    }
    case 20:
        Torch();
        Pack->ServerBattery(false,3,0,true);
        if(!Pack->bLight||Pack->LampCharge()!=100||Pack->Spares!=2){Fail(TEXT("cell replacement"));return;}
        break;
    case 21:
    {
        Pack->ServerUse(4,UFieldPack::Shell);
        const float Hit=Pack->Absorb(25.f);
        UE_LOG(LogTemp,Display,TEXT("TD gearlab armor active=%d rank=%d damage=%.3f left=%d"),int(Pack->IsFitted(4)),Pack->Rank(UFieldPack::Shell),Hit,Pack->HealthAt(4));
        if(!Pack->IsFitted(4)||!FMath::IsNearlyEqual(Hit,15.f,UE_KINDA_SMALL_NUMBER)||Pack->HealthAt(4)!=80)
        {Fail(TEXT("plating"));return;}
        break;
    }
    case 22:
        Pack->ServerUse(5,UFieldPack::Felt);
        Pack->ServerMove(5,6,UFieldPack::Felt);
        if(!Pack->IsFitted(6)||!FMath::IsNearlyEqual(Pack->StealthFactor(),.35f,UE_KINDA_SMALL_NUMBER))
        {Fail(TEXT("felt"));return;}
        break;
    case 23:
        Pack->ServerUse(1,UFieldPack::Lantern);
        if(Pack->HealthAt(1)!=75||UFieldPack::AreaLight(GetWorld(),Hero->GetActorLocation())<.5f)
        {Fail(TEXT("lantern"));return;}
        break;
    case 24:
        SetControlRotation(FRotator(0,90,0));
        Pack->ServerUse(2,UFieldPack::Beacon);
        if(Pack->HealthAt(2)!=80){Fail(TEXT("beacon"));return;}
        break;
    case 25:
    {
        SetControlRotation(FRotator::ZeroRotator);
        Pack->ServerUse(3,UFieldPack::Rattle);
        FVector Source;
        if(Pack->HealthAt(3)!=66||!UFieldPack::Decoy(GetWorld(),Hero->GetActorLocation(),Source))
        {Fail(TEXT("lure"));return;}
        auto* Disk=UExpeditionProfile::Open(this);
        if(!Disk||Disk->Personal.Spares!=2||Disk->Personal.Kit!=Pack->Cells||Disk->Personal.Condition!=Pack->Condition)
        {Fail(TEXT("night persistence"));return;}
        int Lounge=0,Kitchen=0;
        for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
            if(It->Kind==UFieldPack::DryCell){if(It->GetActorLocation().X< -34220.)++Kitchen;else ++Lounge;}
        if(!Lounge||!Kitchen){Fail(TEXT("battery sites"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD nightgear PASS spares=2 field=%d+%d recharge cutoff armor felt lantern beacon lure"),Lounge,Kitchen);
        UE_LOG(LogTemp,Display,TEXT("TD gearlab PASS grades=3 slots=8 condition repair supply healing pads save wardrobe lamp hook kitchen=6 paddle=%d lifeline night=6"),Samples);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    }
    ++TestStep;
    TimeInGame=0.f;
#endif
}
