#include "TinyController.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "FieldPack.h"
#include "HouseLife.h"
#include "DisasterManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckHideout(float Dt)
{
#if !UE_BUILD_SHIPPING
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* S=GetWorld()->GetGameState<ATinyState>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!H||!S||!Mode||!Profile||!Visitor.IsValid()||TestStep<0)return;
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    Duration+=Dt;
    if(Duration<(TestStep?Render?2.3f:.32f:3.f))return;
    Duration=0;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD hideout FAIL step=%d why=%s page=%d level=%d chapter=%d"),TestStep,Why,Page,S->BaseLevel,S->StoryStep);
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    auto Shot=[&](const TCHAR* Name)
    {
        if(Render)FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    auto Camera=[&](FVector Eye,FVector Target,float Lens)
    {
        auto* View=GetWorld()->SpawnActor<ACameraActor>(Eye,(Target-Eye).Rotation());
        View->GetCameraComponent()->SetFieldOfView(Lens);
        View->GetCameraComponent()->bConstrainAspectRatio=false;
        SetViewTarget(View);
    };
    auto& R=Profile->Personal;
    auto Act=[&](int Station,int Id){ServerTrade(Station,Id,R.Revision,S->StoryStep+10*S->BaseLevel);};
    auto* Pack=H->Pack.Get();
    switch(TestStep++)
    {
    case 0:
    {
        UExpeditionProfile* Old=NewObject<UExpeditionProfile>(this);
        Old->Crumbs=87;Old->Experience=260;Old->Loadout={2,1,3,5,0,4};
        Old->Condition={61,88,74,100,100,100};
        Old->NetworkOrder={4,1,4,7,0,2};
        if(!UExpeditionProfile::Slot().StartsWith(TEXT("TD_Test_"))||!Old->Write()){Fail(TEXT("fixture"));return;}
        auto* Migrated=UExpeditionProfile::Open(this);
        Migrated->Migrate();
        const auto& FromDisk=Migrated->Personal;
        if(Migrated->Version!=2||FromDisk.Kit!=Old->Loadout||FromDisk.Condition!=Old->Condition||
           FromDisk.Crumbs!=87||FromDisk.Level()!=2||FromDisk.SharedKit.Num()!=6||
           FromDisk.SharedKit!=TArray<uint8>({4,1,3,5,0,2})){Fail(TEXT("migration"));return;}
        Migrated->Version=3;
        Migrated->Migrate();
        if(Migrated->Write()||!LocalBook->Write()){Fail(TEXT("version guard"));return;}
        if(!S->AtBase(H->GetActorLocation())){Fail(TEXT("spawn"));return;}
        Act(1,301);
        if(R.Tiers[1]){Fail(TEXT("empty balance"));return;}
        R.Crumbs=870;R.Scrap=46;R.XP=720;R.Core=4;
        CommitRecord(0);
        Act(5,100);
        Act(0,101);
        if(S->StoryStep!=2||R.Scrap!=44){Fail(TEXT("circuit"));return;}
        const int Before=R.Revision;
        Act(1,301);
        ServerTrade(1,301,Before,21);
        if(Pack->Rank(1)!=1||R.Crumbs!=790||R.Scrap!=41){Fail(TEXT("replay"));return;}
        Act(1,306);
        if(Pack->MaxSlots()!=7){Fail(TEXT("upgrade"));return;}
        Act(0,224);
        if(R.Crafted){Fail(TEXT("free kit"));return;}
        Act(2,204);Act(0,224);
        if(R.Materials[4]||R.Crafted!=1||!Pack->Cells.Contains(4)){Fail(TEXT("recipe"));return;}
        Pack->Condition[0]=32;Act(0,260);
        if(Pack->HealthAt(0)!=100||R.Repairs!=1){Fail(TEXT("repair"));return;}
        H->Health=60.f;Act(3,160);
        if(H->Health!=100){Fail(TEXT("clinic"));return;}
        Act(6,344);
        if(R.Dress[1]!=1||Pack->Bag!=1){Fail(TEXT("dye"));return;}
        Torch();
        if(!Pack->bLight){Fail(TEXT("lamp"));return;}
        Camera({-2675,-4900,195},{-2650,-5630,190},98);
        break;
    }
    case 1:
        Torch();
        Shot(TEXT("ShelterI.png"));
        break;
    case 2:
        BaseMenu();Pick(1);Pick(13);
        if(Screen!=5){Fail(TEXT("base panel"));return;}
        break;
    case 3: Shot(TEXT("Outfitter.png"));break;
    case 4: Pick(4);break;
    case 5: Shot(TEXT("Board.png"));break;
    case 6: Pick(6);Pick(14);break;
    case 7: Shot(TEXT("Threads.png"));break;
    case 8:
    {
        ResumePlay();
        Act(5,121);
        if(S->BaseLevel!=2){Fail(TEXT("bench"));return;}
        Act(4,413);
        if(S->Route!=13){Fail(TEXT("mission"));return;}
        // TDContracts traverses the actual route. Here stage only the final
        // completion, then try the same settlement twice.
        S->DeliveredMask=7;S->FinishSeconds=951;
        int Previous=R.Crumbs;
        Mode->RewardExpedition(H); Mode->RewardExpedition(H);
        if(R.Runs!=1||R.Crumbs-Previous!=Hideout::Payout(13,false).Crumbs||S->StoryStep!=3){Fail(TEXT("settlement"));return;}
        Mode->StartExpedition();
        BaseMenu();Pick(0);
        break;
    }
    case 9: Shot(TEXT("Blueprint.png"));break;
    case 10:
        Approve();
        if(S->StoryStep!=4){Fail(TEXT("module"));return;}
        Act(5,122);Act(5,104);Act(5,105);
        if(S->StoryStep!=6||S->BaseLevel!=3){Fail(TEXT("experiment"));return;}
        Pick(5);break;
    case 11: Shot(TEXT("Chapter.png"));break;
    case 12:
        ResumePlay();
        Camera({-2515,-5222,223},{-2822,-5738,201},67);
        break;
    case 13: Shot(TEXT("Converter.png"));break;
    case 14:
        Camera({-2675,-4900,195},{-2650,-5630,190},98);
        break;
    case 15: Shot(TEXT("ShelterIII.png"));break;
    case 16:
        if(Render)
        {
            if(auto* D=ADisasterManager::Find(GetWorld()))D->Life->bPreviewNight=true;
            Camera({-3924,-3780,170},{1200,-800,540},87);
            break;
        }
        [[fallthrough]];
    case 17:
        if(Render){Shot(TEXT("Evening.png"));break;}
        [[fallthrough]];
    case 18:
        if(Render)
        {
            if(auto* D=ADisasterManager::Find(GetWorld()))D->Life->bPreviewNight=false;
            SetViewTarget(H);
            SetControlRotation(FRotator(-3,-77,0));
            break;
        }
        [[fallthrough]];
    case 19:
        if(Render){Shot(TEXT("AtHome.png"));break;}
        [[fallthrough]];
    case 20:
        if(Render){Camera({-2640,-4950,181},{-3370,-5290,174},77);break;}
        [[fallthrough]];
    case 21:
        if(Render){Shot(TEXT("Stations.png"));break;}
        [[fallthrough]];
    case 22:
    {
        auto* Saved=UExpeditionProfile::Open(this);
        if(bSaveError||Saved->Chapter!=6||Saved->Shelter!=3||Saved->Personal.Crumbs!=R.Crumbs||
            Saved->Personal.Repairs!=1||Saved->Personal.Dress!=R.Dress||Saved->Personal.Tiers!=R.Tiers||
            Saved->Personal.Kit!=Pack->Cells||Saved->Key!=Visitor){Fail(TEXT("disk"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD hideout PASS stage=6 base=3 crafted=1 repair=1 revision=%d saved=1"),R.Revision);
        TestStep=-1;FPlatformMisc::RequestExit(false);
        break;
    }
    }
#endif
}
