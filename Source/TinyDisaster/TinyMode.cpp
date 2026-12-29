#include "TinyMode.h"
#include "NightFauna.h"
#include "HouseLife.h"
#include "PopDevices.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "DisasterManager.h"
#include "TimerManager.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameSession.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

void ATinyState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATinyState,HostClock);
    DOREPLIFETIME(ATinyState,RunPlan);
    DOREPLIFETIME(ATinyState,StoryStep);
    DOREPLIFETIME(ATinyState,SamplePulseAt);
    DOREPLIFETIME(ATinyState,BaseLevel);
    DOREPLIFETIME(ATinyState,Mission);
    DOREPLIFETIME(ATinyState,CargoCount);
    DOREPLIFETIME(ATinyState,Fitted);
    DOREPLIFETIME(ATinyState,Order);
    DOREPLIFETIME(ATinyState,Tuned);
    DOREPLIFETIME(ATinyState,ReadyBits);
    DOREPLIFETIME(ATinyState,Route);
    DOREPLIFETIME(ATinyState,Leg);
    DOREPLIFETIME(ATinyState,LegCount);
    DOREPLIFETIME(ATinyState,BonusSpot);
    DOREPLIFETIME(ATinyState,BonusDone);
    DOREPLIFETIME(ATinyState,RescueCargo);
    DOREPLIFETIME(ATinyState,Survey);
    DOREPLIFETIME(ATinyState,bLobby);
    DOREPLIFETIME(ATinyState,DeliveredMask);
    DOREPLIFETIME(ATinyState,Round);
    DOREPLIFETIME(ATinyState,FinishSeconds);
    DOREPLIFETIME(ATinyState,StartedAt);
}
ATinyMode::ATinyMode()
{
    GameStateClass=ATinyState::StaticClass();
    DefaultPawnClass=ATinyCharacter::StaticClass();
    PlayerControllerClass=ATinyController::StaticClass();
    HUDClass=ATinyHUD::StaticClass();
}
bool ATinyMode::IsTitle() const
{
    return GetNetMode()==NM_Standalone && !UGameplayStatics::HasOption(OptionsString,TEXT("Solo"))
        && !UGameplayStatics::HasOption(OptionsString,TEXT("listen")) && !FParse::Param(FCommandLine::Get(),TEXT("TDPlay"));
}
void ATinyMode::InitGameState()
{
    Super::InitGameState();
    if(UGameplayStatics::HasOption(OptionsString,TEXT("PrivateRoom")))
        Ticket=FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(24);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDAfterglow")))
        Ticket=FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(24);
#endif
    Book=UExpeditionProfile::Open(this);
    GetGameState<ATinyState>()->StoryStep=Book->Chapter;
    GetGameState<ATinyState>()->BaseLevel=Book->Shelter;
    if(auto* BP=LoadClass<ATinyCharacter>(nullptr,TEXT("/Game/Room/BP_Explorer.BP_Explorer_C")))DefaultPawnClass=BP;
    GetGameState<ATinyState>()->Mission=FMath::Clamp(UGameplayStatics::GetIntOption(OptionsString,TEXT("Mission"),0),0,ATinyState::MissionCount-1);
    GetGameState<ATinyState>()->bLobby=UGameplayStatics::HasOption(OptionsString,TEXT("Room"));
}
void ATinyMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error)
{
    Super::PreLogin(Options,Address,Id,Error);
    if(!Error.IsEmpty())return;
    if(!Ticket.IsEmpty()&&UGameplayStatics::ParseOption(Options,TEXT("Invite"))!=Ticket)
    {Error=TEXT("Invalid invitation");return;}
    if(const auto* State=GetGameState<ATinyState>();State && State->DeliveredMask==7)
    {
        Error=TEXT("Expedition finished");
        return;
    }
    if(Seats.Num()>=4)Error=TEXT("Room full");
}
void ATinyMode::PostLogin(APlayerController* NewPlayer)
{
    if(const auto* State=GetGameState<ATinyState>();State && State->DeliveredMask==7)
    {
        GameSession->KickPlayer(NewPlayer,FText::FromString(TEXT("Expedition finished")));
        return;
    }
    int32 Seat=0;
    while(Seats.FindKey(Seat))++Seat;
    if(Seat>=4){GameSession->KickPlayer(NewPlayer,FText::FromString(TEXT("Room full")));return;}
    Seats.Add(NewPlayer,Seat);
    static const TCHAR* Names[]={TEXT("Марк"),TEXT("Лена"),TEXT("Илья"),TEXT("Ася")};
    ChangeName(NewPlayer,Names[Seat],false);
    Super::PostLogin(NewPlayer);
    UE_LOG(LogTemp,Display,TEXT("TD login slot=%d players=%d"),Seat,Seats.Num());
}
void ATinyMode::RestartPlayer(AController* NewPlayer)
{
    if(!IsValid(NewPlayer)||NewPlayer->GetPawn())return;
    const int32 Seat=Seats.FindRef(NewPlayer);
    static const double Beds[]={-2980,-2740,-2500,-3189};
    const bool Preview=IsTitle()||FParse::Param(FCommandLine::Get(),TEXT("TDShots"));
    const FVector P=Preview?FVector(-3924,-3780,96):FVector(Beds[Seat],-5162,112);
    const FRotator Facing(0,Preview?20:-62,0);
    RestartPlayerAtTransform(NewPlayer,FTransform(Facing,P));
    NewPlayer->SetControlRotation(FRotator(Preview?2.5:0,Facing.Yaw,0));
    if(auto* Hero=Cast<ATinyCharacter>(NewPlayer->GetPawn()))
    {
        Hero->Seat=Seat;
        if(auto* PC=Cast<ATinyController>(NewPlayer);PC&&PC->Visitor.IsValid())PC->RefreshGear(true);
        if(IsTitle()||GetGameState<ATinyState>()->bLobby)Hero->GetCharacterMovement()->DisableMovement();
    }
}
// Clear cargo in place. PawnLeavingGame and Logout can both reach this path.
void ATinyMode::ReturnPack(ATinyCharacter* Hero)
{
    if(!Hero||Hero->Seat>=4||!Hero->Pack)return;
    auto& Left=Hero->Pack->Cells;
    auto* State=GetGameState<ATinyState>();
    for(uint8& Id:Left)
    {
        if(Id!=7)continue;
        Id=0;
        if(State&&!AFieldDrop::Place(GetWorld(),7,Hero->GetActorLocation(),State->Round))
            AFieldDrop::Place(GetWorld(),7,{-2440,-2220,156},State->Round);
    }
}
void ATinyMode::Logout(AController* Exiting)
{
    if(auto* Hero=Cast<ATinyCharacter>(Exiting->GetPawn()))
    {
        Hero->Drop(false);
        ReturnPack(Hero);
    }
    if(auto* State=GetGameState<ATinyState>())State->ReadyBits&=~(1<<Seats.FindRef(Exiting));
    Seats.Remove(Exiting);
    Super::Logout(Exiting);
    UE_LOG(LogTemp,Display,TEXT("TD logout players=%d"),Seats.Num());
}
void ATinyMode::Launch()
{
    NewOrder();
    // At map load only the host was present. Use the final roster when
    // drawing a generated contract, before enabling interaction.
    if(GetGameState<ATinyState>()->bLobby&&GetGameState<ATinyState>()->Route>=ATinyState::Circuit)
    {
        ClearObjectives();
        BuildRoute();
        StartLeg();
    }
    GetGameState<ATinyState>()->bLobby=false;
    GetGameState<ATinyState>()->StartedAt=GetWorld()->GetTimeSeconds();
    for(const auto& Pair:Seats)
        if(Pair.Key.IsValid())
            if(auto* Hero=Cast<ATinyCharacter>(Pair.Key->GetPawn()))Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    UE_LOG(LogTemp,Display,TEXT("TD launched players=%d"),Seats.Num());
}
void ATinyMode::BeginPlay()
{
    Super::BeginPlay();
    if(auto* Plan=LoadObject<UTinyLayout>(nullptr,TEXT("/Game/Room/Desk.Desk")))
    {
        for(const auto& Spec:Plan->Items)
        {
            auto* Item=GetWorld()->SpawnActor<ATinyItem>(Spec.Center,FRotator(0,Spec.Heading,0));
            if(Item)Item->Setup(Spec);
        }
        UE_LOG(LogTemp,Display,TEXT("TD layout items=%d"),Plan->Items.Num());
    }
    // Kitchen surfaces are registered by the household before the server
    // probes them for contract cargo, including direct starts from the menu.
    GetWorld()->SpawnActor<ADisasterManager>();
    if(!IsTitle())
    {
        // Spare kits on the rug, near the workshop and atop the coffee table.
        for(const auto& Spot:{FVector(-3160,-4930,142),FVector(-3710,-2950,150),FVector(-5500,2950,160),
            FVector(-7300,-2020,150),FVector(1860,-1220,1500),
            FVector(-27990,-6400,1810),FVector(-14340,-4920,2120)})
            AFieldDrop::Place(GetWorld(),4,Spot);
        StartExpedition();
        GetWorld()->SpawnActor<ANightFauna>();
        GetWorldTimerManager().SetTimer(RecoveryTimer,this,&ATinyMode::CheckParts,2.f,true);
    }
}

void ATinyMode::NewOrder()
{
    auto* State=GetGameState<ATinyState>();
    if(State->Mission!=10)return;
    State->Tuned=State->ReadyBits=0;
    State->Order.Empty();
    for(int Pass=0;Pass<2;++Pass)
    {
        FString Bank=TEXT("123");
        while(!Bank.IsEmpty()&&State->Order.Len()<FMath::Clamp(2+Seats.Num(),5,6))
        {
            int I=FMath::RandHelper(Bank.Len());
            if(!State->Order.IsEmpty()&&Bank[I]==State->Order[State->Order.Len()-1])I=(I+1)%Bank.Len();
            State->Order.AppendChar(Bank[I]);
            Bank.RemoveAt(I,1);
        }
    }
}
void ATinyMode::InputPulse(ATinyCharacter* Hero,int Key)
{
    auto* State=GetGameState<ATinyState>();
    if(!State||State->bLobby||!State->Calibrating()||!State->Order.IsValidIndex(State->Tuned)||
       !Hero||!Hero->CanAct()||Hero->Carry||!State->AtCrate(Hero->GetActorLocation())||Key<1||Key>3)return;
    State->Tuned=State->Order[State->Tuned]=='0'+Key?State->Tuned+1:0;
    State->ForceNetUpdate();
}
