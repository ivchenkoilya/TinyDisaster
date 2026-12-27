#include "TinyMode.h"
#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameSession.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

void ATinyState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATinyState,bLobby);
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
    if(auto* BP=LoadClass<ATinyCharacter>(nullptr,TEXT("/Game/Room/BP_Explorer.BP_Explorer_C")))DefaultPawnClass=BP;
    GetGameState<ATinyState>()->bLobby=UGameplayStatics::HasOption(OptionsString,TEXT("Room"));
}
void ATinyMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error)
{
    Super::PreLogin(Options,Address,Id,Error);
    if(Seats.Num()>=4)Error=TEXT("Room full");
}
void ATinyMode::PostLogin(APlayerController* NewPlayer)
{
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
    const FVector P(-3924.+(Seat==3?-235:0),-3780.+(Seat==1?240.:(Seat==2?-295.:0.)),96);
    RestartPlayerAtTransform(NewPlayer,FTransform(FRotator(0,IsTitle()?24:20,0),P));
    NewPlayer->SetControlRotation(FRotator(2.5,IsTitle()?24:20,0));
    if(auto* Hero=Cast<ATinyCharacter>(NewPlayer->GetPawn()))
    {
        Hero->Seat=Seat;
        if(IsTitle()||GetGameState<ATinyState>()->bLobby)Hero->GetCharacterMovement()->DisableMovement();
    }
}
void ATinyMode::Logout(AController* Exiting)
{
    if(auto* Hero=Cast<ATinyCharacter>(Exiting->GetPawn()))Hero->Drop(false);
    Seats.Remove(Exiting);
    Super::Logout(Exiting);
    UE_LOG(LogTemp,Display,TEXT("TD logout players=%d"),Seats.Num());
}
void ATinyMode::Launch()
{
    GetGameState<ATinyState>()->bLobby=false;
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
}
