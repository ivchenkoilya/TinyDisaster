#include "TinyMode.h"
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
    if(auto* BP=LoadClass<ATinyCharacter>(nullptr,TEXT("/Game/Room/BP_Explorer.BP_Explorer_C")))DefaultPawnClass=BP;
    GetGameState<ATinyState>()->bLobby=UGameplayStatics::HasOption(OptionsString,TEXT("Room"));
}
void ATinyMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& Id,FString& Error)
{
    Super::PreLogin(Options,Address,Id,Error);
    if(!Error.IsEmpty())return;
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
    if(!IsTitle())
    {
        StartExpedition();
        GetWorldTimerManager().SetTimer(RecoveryTimer,this,&ATinyMode::CheckParts,2.f,true);
    }
    GetWorld()->SpawnActor<ADisasterManager>();
}

void ATinyMode::StartExpedition()
{
    auto* State=GetGameState<ATinyState>();
    if(!State || (State->Round>0 && State->DeliveredMask!=7))return;
    State->DeliveredMask=0;
    State->FinishSeconds=0;
    State->StartedAt=GetWorld()->GetTimeSeconds();
    ++State->Round;
    // Landing surfaces in UE centimetres. Each pool is reachable without a second player.
    static const FVector Pools[3][3]={
        {FVector(-2440,-2220,33),FVector(-4240,-1560,0),FVector(-12740,890,0)},
        {FVector(-16110,5562,2835),FVector(-15491,5569,2835),FVector(1051,-994,1350)},
        {FVector(-479,6919,1976),FVector(-9000,6415,1411),FVector(806,6912,1976)}
    };
    static const TCHAR* Models[]={TEXT("Battery"),TEXT("Chip"),TEXT("Gear")};
    static const TCHAR* Names[]={TEXT("Батарейка"),TEXT("Микрочип"),TEXT("Шестерня")};
    static const float Weights[]={9.5f,2.f,6.f};
    static const float Raise[]={31,20,25};
    for(int32 I=0;I<3;++I)
    {
        int32 Slot=FMath::RandRange(0,2);
        if(State->Round>1 && FVector::DistSquared2D(Homes[I].GetLocation(),Pools[I][Slot])<16.)Slot=(Slot+1)%3;
        FLooseItem Spec;
        Spec.Model=Models[I];
        Spec.Label=Names[I];
        Spec.Mass=Weights[I];
        Spec.Center=Pools[I][Slot]+FVector(0,0,Raise[I]);
        Homes[I]=FTransform(FRotator(0,FMath::RandRange(30.f,150.f),0),Spec.Center);
        ATinyItem* NewPart=GetWorld()->SpawnActor<ATinyItem>(ATinyItem::StaticClass(),Homes[I]);
        if(!NewPart)continue;
        NewPart->MissionPart=I+1;
        NewPart->Setup(Spec);
        Parts[I]=NewPart;
        UE_LOG(LogTemp,Display,TEXT("TD component %d %s at %s"),I+1,Models[I],*Spec.Center.ToString());
    }
    State->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD expedition round=%d"),State->Round);
}
void ATinyMode::CheckParts()
{
    for(int32 I=0;I<3;++I)
    {
        auto* Item=Parts[I].Get();
        if(!Item||Item->Holder)continue;
        const FVector P=Item->GetActorLocation();
        if(P.Z>=-5 && P.Z<9500 && P.X>-34220 && P.X<6860 && FMath::Abs(P.Y)<8290)continue;
        Item->SetActorTransform(Homes[I],false,nullptr,ETeleportType::TeleportPhysics);
        Item->Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Item->Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        Item->ForceNetUpdate();
    }
}
bool ATinyMode::Deposit(ATinyCharacter* Hero)
{
    auto* State=GetGameState<ATinyState>();
    ATinyItem* Item=Hero?Hero->Carry.Get():nullptr;
    if(!State||State->bLobby||!Item||Item->Holder!=Hero||!ATinyState::AtCrate(Hero->GetActorLocation()))return false;
    const int32 I=Item->MissionPart-1;
    if(I<0||I>2||Parts[I].Get()!=Item||(State->DeliveredMask&(1<<I)))return false;
    Hero->Carry=nullptr;
    Hero->ForceNetUpdate();
    Parts[I].Reset();
    Item->Destroy();
    State->DeliveredMask|=1<<I;
    UE_LOG(LogTemp,Display,TEXT("TD delivered mask=%d seat=%d"),State->DeliveredMask,Hero->Seat);
    if(State->DeliveredMask==7)
    {
        State->FinishSeconds=FMath::Max(1,FMath::RoundToInt(GetWorld()->GetTimeSeconds()-State->StartedAt));
        for(const auto& Entry:Seats)
            if(auto* C=Cast<ATinyController>(Entry.Key.Get()))C->ClientReward(State->FinishSeconds);
        if(auto* Hazard=ADisasterManager::Find(GetWorld()))Hazard->ReturnToDock();
    }
    State->ForceNetUpdate();
    return true;
}
