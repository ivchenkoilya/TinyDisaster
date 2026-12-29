#include "TinyMode.h"
#include "AfterDarkRuns.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "TinyController.h"
#include "TinyItem.h"
#include "Sound/SoundBase.h"
#include "TinyCharacter.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "GameFramework/GameSession.h"
#include "Kismet/GameplayStatics.h"

void FExplorerRecord::Normalize()
{
    Tiers.SetNumZeroed(UFieldPack::ToolCount);
    Dress.SetNumZeroed(4);
    Materials.SetNumZeroed(UFieldPack::ToolCount);
    Spares=FMath::Min<uint8>(Spares,UFieldPack::SpareLimit);
    for(auto& Value:Tiers)Value=FMath::Min<uint8>(2,Value);
    for(auto& Value:Dress)Value=FMath::Min<uint8>(2,Value);
    Crumbs=FMath::Max(0,Crumbs);
    XP=FMath::Max(0,XP);
    Scrap=FMath::Max(0,Scrap);
    Core=FMath::Max(0,Core);
    if(Runs>0)Medals|=1;
    if(Crafted>=3)Medals|=2;
    if((Finds&7)==7)Medals|=4;
    if(Medals&1)Paint|=1<<1;
    if(Medals&2)Paint|=1<<5;
    if(Medals&4)Paint|=1<<7;
}
FString UExpeditionProfile::Slot()
{
#if !UE_BUILD_SHIPPING
    for(const TCHAR* Check:{TEXT("TDBotCheck"),TEXT("TDWorkshop"),TEXT("TDAfterglow"),TEXT("TDPop"),TEXT("TDRoutine"),TEXT("TDHouse"),TEXT("TDSurvivorCheck"),TEXT("TDTeamGear"),
        TEXT("TDGear"),TEXT("TDChaos"),TEXT("TDLan"),TEXT("TDNetTest"),TEXT("TDShowcase"),TEXT("TDShots"),
        TEXT("TDPerf"),TEXT("TDVacuum"),TEXT("TDFooting"),TEXT("TDSmoke"),TEXT("TDHideout"),
        TEXT("TDGearLab"),TEXT("TDContracts"),TEXT("TDEnergy"),TEXT("TDOrders"),TEXT("TDHomeNet"),
        TEXT("TDKitchen"),TEXT("TDKitchenCook"),TEXT("TDKitchenTransit"),TEXT("TDKitchenNet"),
        TEXT("TDRunChecks"),TEXT("TDFauna"),TEXT("TDNight"),TEXT("TDNightGear")})
        if(FParse::Param(FCommandLine::Get(),Check))
            return FString::Printf(TEXT("TD_Test_%u"),FPlatformProcess::GetCurrentProcessId());
#endif
    return TEXT("TinyExplorer_AfterDark");
}
void UExpeditionProfile::Apply(const FExplorerRecord& R)
{
    Personal=R;
    Crumbs=R.Crumbs; Scrap=R.Scrap; Experience=R.XP;
    Completed=R.Runs; BestSeconds=R.Best;
    Loadout=R.Kit; Condition=R.Condition; NetworkOrder=R.SharedKit;
}
void UExpeditionProfile::Migrate()
{
    if(Version>4)
    {
        // Unknown saves must stay on disk untouched. Keep read-only UI
        // indexes valid even when later versions use a longer chapter list.
        bReadOnly=true;
        Personal.Normalize();
        Chapter=FMath::Min<uint8>(Chapter,16);
        Shelter=FMath::Clamp(Shelter,1,3);
        return;
    }
    if(Version==0)
    {
        Personal.Crumbs=Crumbs; Personal.Scrap=Scrap;
        Personal.XP=Experience; Personal.Runs=Completed; Personal.Best=BestSeconds;
        Personal.Kit=Loadout; Personal.Condition=Condition;
        // LAN slot order in 0.3 was a preference, not proof of ownership.
        if(NetworkOrder.Num()==6)
        {
            TArray<uint8> Issued={1,2,3,4,5};
            Personal.SharedKit.Init(0,6);
            for(int I=0;I<6;++I)
                if(Issued.RemoveSingle(NetworkOrder[I]))Personal.SharedKit[I]=NetworkOrder[I];
            for(auto Id:Issued)Personal.SharedKit[Personal.SharedKit.Find(0)]=Id;
        }
    }
    if(!Key.IsValid())Key=FGuid::NewGuid();
    if(!WorldKey.IsValid())WorldKey=FGuid::NewGuid();
    // Older slots could only have completed chapter one. A stray byte must
    // never grant a power module during migration.
    Chapter=FMath::Min<uint8>(Chapter,Version<3?6:Version==3?11:16);
    Version=4;
    Shelter=FMath::Clamp(Shelter,1,3);
    Personal.Normalize();
    Personal.Calendar(AfterDark::Today());
    Apply(Personal);
}
UExpeditionProfile* UExpeditionProfile::Open(UObject* Outer)
{
    FString Source=Slot();
    if(!UGameplayStatics::DoesSaveGameExist(Source,0)&&!Source.StartsWith(TEXT("TD_Test_")))
        Source=UGameplayStatics::DoesSaveGameExist(TEXT("TinyExplorer_KitchenChaos"),0)?
            TEXT("TinyExplorer_KitchenChaos"):UGameplayStatics::DoesSaveGameExist(TEXT("TinyExplorer_Hideout"),0)?
            TEXT("TinyExplorer_Hideout"):TEXT("TinyExplorer_01");
    bool Exists=UGameplayStatics::DoesSaveGameExist(Source,0);
#if !UE_BUILD_SHIPPING
    // Windows may recycle a process id from an older test run.
    static bool FreshTest=true;
    if(Source.StartsWith(TEXT("TD_Test_"))&&FreshTest)
    {
        Exists=false;
        FreshTest=false;
    }
#endif
    auto* Result=Exists?Cast<UExpeditionProfile>(UGameplayStatics::LoadGameFromSlot(Source,0)):nullptr;
    if(!Result)
    {
        Result=NewObject<UExpeditionProfile>(Outer);
        Result->bReadOnly=Exists;
    }
    Result->Migrate();
    return Result;
}
bool UExpeditionProfile::Write()
{
    if(bReadOnly)return false;
    return UGameplayStatics::SaveGameToSlot(this,Slot(),0);
}

void ATinyController::ServerIdentify_Implementation(FGuid Key)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!Mode||!Mode->Book||Visitor.IsValid()||!Key.IsValid()||!GetPawn())return;
    auto* Book=Mode->Book.Get();
    if(!IsLocalController())
    {
        for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
            if(auto* Other=Cast<ATinyController>(It->Get());Other&&Other!=this&&Other->Visitor==Key)
            {
                Mode->GameSession->KickPlayer(this,FText::FromString(TEXT("Explorer already in this room")));
                return;
            }
        Profile=NewObject<UExpeditionProfile>(this);
        auto& Card=Book->Visitors.FindOrAdd(Key);
        Card.Normalize();
        Card.Calendar(AfterDark::Today());
        Profile->Apply(Card);
    }
    else Profile=Book;
    Visitor=Key;
    RefreshGear(true);
    CommitRecord(0);
}
void ATinyController::RefreshGear(bool Restore)
{
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero||!Profile||!HasAuthority())return;
    auto* P=Hero->Pack.Get();
    const auto& R=Profile->Personal;
    P->Configure(R.Tiers,R.Dress[0],R.Dress[1],R.Dress[2],R.Dress[3]);
    if(!Restore)return;
    P->Spares=R.Spares;
    if(GetNetMode()==NM_Standalone)
    {
        P->Restore(R.Kit,R.Condition);
        for(uint8 Id:{1,2,3,5})if(!P->Cells.Contains(Id))
            AFieldDrop::Place(GetWorld(),Id,FVector(-3160+Id*130,-5350,160));
    }
    else if(R.SharedKit.Num()>=6)
        P->Restore(R.SharedKit,R.SharedCondition);
}
void ATinyController::StorePack(const TArray<uint8>& Items,const TArray<uint8>& Health)
{
    if(!HasAuthority()||!Profile||!Visitor.IsValid()||Items.Num()<6||Items.Num()>8)return;
    auto& R=Profile->Personal;
    const bool Local=GetNetMode()==NM_Standalone;
    auto& Stored=Local?R.Kit:R.SharedKit;
    auto& Wear=Local?R.Condition:R.SharedCondition;
    TArray<uint8> Clean=Items;
    for(auto& Id:Clean)if(Id==7)Id=0;
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    const uint8 Pocket=Hero&&Hero->Pack?Hero->Pack->Spares:R.Spares;
    if(Stored==Clean&&Wear==Health&&R.Spares==Pocket)return;
    R.Spares=Pocket;
    Stored=MoveTemp(Clean);
    Wear=Health;
    if(!bTransacting)CommitRecord(0);
}

void ATinyController::CommitRecord(uint8 Feedback)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!Mode||!State||!Profile||!Visitor.IsValid())return;
    auto* Book=Mode->Book.Get();
    auto& R=Profile->Personal;
    R.Normalize();
    ++R.Revision;
    Profile->Apply(R);
    if(!IsLocalController())Book->Visitors.Add(Visitor,R);
    Book->Chapter=State->StoryStep;
    Book->Shelter=State->BaseLevel;
    bool Saved=Book->Write();
    ClientJournal(R,Book->WorldKey,Feedback,Saved);
}

void ATinyController::ClientJournal_Implementation(const FExplorerRecord& Record,FGuid WorldId,uint8 Feedback,bool Saved)
{
    if(!HasAuthority())
    {
        if(!Profile||!LocalBook)return;
        if(Record.Revision<Profile->Personal.Revision)return;
        Profile->Apply(Record);
        LocalBook->Journeys.Add(WorldId,Record);
        Saved=LocalBook->Write()&&Saved;
    }
    bSaveError=!Saved;
    if(!Feedback)return;
    Receipt=Feedback;
    ReceiptAt=FPlatformTime::Seconds();
    if(Feedback==1)
    {
        UE_LOG(LogTemp,Display,TEXT("TD reward completions=%d saved=%d"),Profile->Completed,int(!bSaveError));
#if !UE_BUILD_SHIPPING
        if(UExpeditionProfile::Slot().StartsWith(TEXT("TD_Test_")))
        {
            auto* Disk=Cast<UExpeditionProfile>(UGameplayStatics::LoadGameFromSlot(UExpeditionProfile::Slot(),0));
            const auto* Written=Disk?(HasAuthority()?&Disk->Personal:Disk->Journeys.Find(WorldId)):nullptr;
            const bool Match=Written&&Written->Revision==Record.Revision&&Written->Runs==Record.Runs&&Written->Crumbs==Record.Crumbs&&Written->Scrap==Record.Scrap&&Written->XP==Record.XP;
            UE_LOG(LogTemp,Display,TEXT("TD isolated profile reload=%d"),int(Match));
        }
#endif
    }
    const TCHAR* Clips[]={TEXT("Click"),TEXT("Confirm"),TEXT("Change"),TEXT("Ratchet"),TEXT("Bandage"),TEXT("Satchel"),TEXT("SwitchOn"),TEXT("Confirm"),TEXT("Coil")};
    if(Feedback<UE_ARRAY_COUNT(Clips))
        UGameplayStatics::PlaySound2D(this,TinyAudio::Find(Clips[Feedback]),Feedback==2?.8f:.54f,FMath::FRandRange(.94f,1.07f));
}

void ATinyMode::RewardExpedition(ATinyCharacter* Hero)
{
    auto* S=GetGameState<ATinyState>();
    if(!Hero||!S||S->DeliveredMask!=7||PaidRound==S->Round)return;
    PaidRound=S->Round;
    if(S->Route==ATinyState::Electronics&&S->StoryStep==2)S->StoryStep=3;
    if(S->Route==ATinyState::EnergyModule&&S->StoryStep==8)S->StoryStep=9;
    auto& Plan=S->RunPlan;
    if(Plan.Card==4&&S->StoryStep==12)S->StoryStep=13;
    const auto* Danger=ADisasterManager::Find(GetWorld());
    const bool NightJob=Plan.Card==1&&Danger&&Danger->Life&&Danger->Life->Night()>.62f;
    if(NightJob&&!Plan.Deaths)Plan.Loot|=16;
    if(Plan.Endless()&&Plan.Difficulty==2&&S->BonusDone)Plan.Loot|=32;
    const auto Pay=Plan.Settlement(S->BonusDone);
    for(const auto& Entry:Seats)
        if(auto* C=Cast<ATinyController>(Entry.Key.Get());C&&C->Visitor.IsValid()&&C->Profile)
        {
            auto& R=C->Profile->Personal;
            R.Crumbs+=Pay.Crumbs; R.Scrap+=Pay.Scrap; R.Core+=Pay.Core; R.XP+=Pay.XP;
            ++R.Runs;
            if(Plan.Endless())++R.EndlessRuns;
            R.Routes|=1<<(Plan.Card?Plan.Main:S->Route);
            R.LastFinds=Plan.Loot&~R.Collection;
            R.Collection|=Plan.Loot;
            if(R.Collection&16)R.Paint|=1<<11;
            R.Tally(AfterDark::Jobs);
            if(Plan.Rescues)R.Tally(AfterDark::Rescue);
            if(Plan.Loot&1)R.Tally(AfterDark::Rare);
            if(Plan.Loot&4)R.Tally(AfterDark::Blackout);
            if(NightJob)R.Tally(AfterDark::Night);
            if(Plan.Grade()>=1)R.Tally(AfterDark::Difficult);
            if(!R.Best||S->FinishSeconds<R.Best)R.Best=S->FinishSeconds;
            C->CommitRecord(1);
        }
}
