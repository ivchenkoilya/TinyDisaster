#include "TinyMode.h"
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
    DOREPLIFETIME(ATinyState,Mission);
    DOREPLIFETIME(ATinyState,Fitted);
    DOREPLIFETIME(ATinyState,Order);
    DOREPLIFETIME(ATinyState,Tuned);
    DOREPLIFETIME(ATinyState,ReadyBits);
    DOREPLIFETIME(ATinyState,Survey);
    DOREPLIFETIME(ATinyState,bLobby);
    DOREPLIFETIME(ATinyState,DeliveredMask);
    DOREPLIFETIME(ATinyState,Round);
    DOREPLIFETIME(ATinyState,FinishSeconds);
    DOREPLIFETIME(ATinyState,StartedAt);
}
const TCHAR* ATinyState::Title(int Index,bool English)
{
    static const TCHAR* Ru[]={TEXT("Первый контакт"),TEXT("Тяжёлый груз"),TEXT("На высоте"),TEXT("Запас прочности"),TEXT("До конца уборки"),TEXT("Территория кота"),TEXT("Контакт с гигантом"),TEXT("Большая уборка"),TEXT("Шквал"),TEXT("Без света"),TEXT("Обратный импульс")};
    static const TCHAR* En[]={TEXT("First Contact"),TEXT("Heavy Load"),TEXT("High Ground"),TEXT("Spare Parts"),TEXT("Cleaning Rush"),TEXT("Cat Territory"),TEXT("Giant Contact"),TEXT("Cleaning Day"),TEXT("Windstorm"),TEXT("Blackout"),TEXT("Return Pulse")};
    return (English?En:Ru)[FMath::Clamp(Index,0,MissionCount-1)];
}
const TCHAR* ATinyState::Task(bool English) const
{
    static const TCHAR* Ru[]={TEXT("Доставить компоненты"),TEXT("Доставить тяжёлую батарейку"),TEXT("Исследовать высоту"),TEXT("Сдать гайки из рюкзака"),TEXT("Сдать батарейку во время уборки"),TEXT("Унести чип из логова кота"),TEXT("Сдать груз при хозяине"),TEXT("Сдать гайки при уборке"),TEXT("Доставить чип при ветре"),TEXT("Осмотреть метку в темноте"),TEXT("Собрать преобразователь")};
    static const TCHAR* En[]={TEXT("Deliver parts"),TEXT("Deliver the heavy battery"),TEXT("Survey the high ground"),TEXT("Deliver nuts from your pack"),TEXT("Deliver a battery while cleaning"),TEXT("Retrieve the chip from the cat"),TEXT("Deliver while the owner is home"),TEXT("Deliver nuts during cleaning"),TEXT("Deliver the chip in the wind"),TEXT("Survey the marker in the dark"),TEXT("Assemble the converter")};
    return (English?En:Ru)[FMath::Min<int32>(Mission,MissionCount-1)];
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
        TArray<uint8> Saved;
        if(Issued.RemoveAndCopyValue(Seat,Saved))Hero->Pack->Restore(Saved,IssuedCondition.FindRef(Seat));
        if(IsTitle()||GetGameState<ATinyState>()->bLobby)Hero->GetCharacterMovement()->DisableMovement();
    }
}
// PawnLeavingGame may destroy the pawn before Logout. The first callback
// returns the loadout. RestartPlayer consumes it once for the next occupant.
void ATinyMode::ReturnPack(ATinyCharacter* Hero)
{
    if(!Hero||!Hero->Pack||Issued.Contains(Hero->Seat))return;
    IssuedCondition.Add(Hero->Seat,Hero->Pack->Condition);
    auto& Left=Issued.Add(Hero->Seat,Hero->Pack->Cells);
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
        // Spare kits on the rug, near the workshop and atop the coffee table.
        for(const auto& Spot:{FVector(-3160,-4930,142),FVector(-3710,-2950,150),FVector(-5500,2950,160),
            FVector(-7300,-2020,150),FVector(1860,-1220,1500),
            FVector(-27990,-6400,1810),FVector(-14340,-4920,2120)})
            AFieldDrop::Place(GetWorld(),4,Spot);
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
    State->Fitted=0;
    NewOrder();
    if(State->Mission==2)
    {
        // Verified flat furniture tops. Use an independent vertical check to prevent credit from the floor.
        const FVector High[]={{-27720,-6150,1737},{-14570,-4795,2074}};
        const int Index=FMath::RandRange(0,1);
        State->Survey=FVector::Dist2D(State->Survey,High[Index])<10.?High[1-Index]:High[Index];
    }
    if(State->Mission==9)
    {
        const FVector Spots[]={{-7010,-1370,92},{-12740,890,92},{-5350,3230,92}};
        int I=FMath::RandHelper(3);
        if(FVector::Dist2D(State->Survey,Spots[I])<100.)I=(I+1)%3;
        State->Survey=Spots[I];
    }
    if(State->Mission==3||State->Mission==7)
    {
        for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)if(It->Kind==7)It->Destroy();
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)It->Pack->ResetCargo();
        const FVector Caches[]={{-2440,-2220,160},{-4240,-1560,120},{-12740,890,120},{1051,-994,1470},
            {-15491,5569,2955},{-14570,-4795,2100},{-27720,-6150,1780}};
        int Offset=FMath::RandRange(0,6);
        int Count=0;
        for(int I=0;I<7&&Count<5;++I)
            if(AFieldDrop::Place(GetWorld(),7,Caches[(I+Offset)%7],State->Round))++Count;
        UE_LOG(LogTemp,Display,TEXT("TD salvage caches=%d"),Count);
    }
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
    const int Num=(State->Mission==0||State->Mission==10)?3:((State->Mission==1||State->Mission==4||State->Mission==5||State->Mission==6||State->Mission==8)?1:0);
    for(int32 I=0;I<Num;++I)
    {
        FLooseItem Spec;
        int32 Slot=FMath::RandRange(0,2);
        if(State->Mission==10&&I==0)
        {
            // The power cell now lives on a raised lookout across the apartment.
            static const FVector Perches[]={{-27720,-6150,1645},{-14570,-4795,1982},{-27990,-6400,1645}};
            for(int Attempt=0;Attempt<3;++Attempt)
            {
                const FVector High=Perches[(Slot+Attempt)%3];
                FHitResult Floor;
                if(GetWorld()->LineTraceSingleByObjectType(Floor,High+FVector(0,0,180),High-FVector(0,0,140),
                    FCollisionObjectQueryParams(ECC_WorldStatic))&&Floor.ImpactNormal.Z>.9&&
                    (State->Round==1||FVector::Dist2D(Homes[I].GetLocation(),High)>125))
                {Spec.Center=Floor.ImpactPoint+FVector(0,0,Raise[I]+4);break;}
            }
        }
        if(State->Round>1 && FVector::DistSquared2D(Homes[I].GetLocation(),Pools[I][Slot])<16.)Slot=(Slot+1)%3;
        Spec.Model=Models[I];
        Spec.Label=Names[I];
        Spec.Mass=Weights[I];
        if(Spec.Center.IsNearlyZero())Spec.Center=Pools[I][Slot]+FVector(0,0,Raise[I]);
        if(State->Mission==5||State->Mission==8)
        {
            const FVector CatSpots[]={{-7080,-1610,20},{-5540,1250,20},{-8310,430,20}};
            const FVector WindSpots[]={{-5430,1640,20},{-4370,740,20},{-6570,2640,20}};
            const auto* Options=State->Mission==5?CatSpots:WindSpots;
            if(State->Round>1&&FVector::Dist2D(Options[Slot],Homes[I].GetLocation())<16.)Slot=(Slot+1)%3;
            Spec.Center=Options[Slot];
            Spec.Model=Models[1];Spec.Label=Names[1];Spec.Mass=Weights[1];
        }
        Homes[I]=FTransform(FRotator(0,FMath::RandRange(30.f,150.f),0),Spec.Center);
        ATinyItem* NewPart=GetWorld()->SpawnActor<ATinyItem>(ATinyItem::StaticClass(),Homes[I]);
        if(!NewPart)continue;
        NewPart->MissionPart=I+1;
        if(State->Mission==1)
        {
            NewPart->bFreight=true;
            Spec.Mass=32.f;
            Spec.Label=TEXT("Тяжёлая батарейка");
        }
        NewPart->Setup(Spec);
        Parts[I]=NewPart;
        UE_LOG(LogTemp,Display,TEXT("TD component %d %s at %s"),I+1,*NewPart->Model,*Spec.Center.ToString());
    }
    State->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("TD expedition round=%d"),State->Round);
}
void ATinyMode::CheckParts()
{
    auto* State=GetGameState<ATinyState>();
    if(State->Calibrating())
    {
        if(GetWorld()->GetTimeSeconds()>WaitUntil)State->ReadyBits=0;
        if(auto* Device=APopDevices::Find(GetWorld());Device&&!State->Armed()&&!State->Order.IsEmpty()&&Device->Code.EndsWith(State->Order))
            State->Tuned=State->Order.Len();
    }
    if(State->Mission==4&&!State->bLobby&&State->DeliveredMask!=7)
        if(auto* Hazard=ADisasterManager::Find(GetWorld()))Hazard->StartWarning(4.f);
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
    if(!Hero||!State||!Hero->CanAct()||State->bLobby||State->DeliveredMask==7)return false;
    if(State->Armed()&&ATinyState::AtCrate(Hero->GetActorLocation())&&!Hero->Carry)
    {
        const double Time=GetWorld()->GetTimeSeconds();
        if(Time>WaitUntil)State->ReadyBits=0;
        WaitUntil=Time+8.;
        State->ReadyBits|=1<<Hero->Seat;
        int Ready=0;
        for(const auto& Pair:Seats)
            if(Pair.Key.IsValid()&&(State->ReadyBits&(1<<Pair.Value)))
                if(auto* Other=Cast<ATinyCharacter>(Pair.Key->GetPawn());Other&&Other->CanAct()&&!Other->Carry&&ATinyState::AtCrate(Other->GetActorLocation()))++Ready;
        if(Ready>=FMath::Min(2,Seats.Num()))Mark(7,Hero);
        State->ForceNetUpdate();
        return true;
    }
    if(State->Mission>=6&&State->Mission<=9)
    {
        const auto* Hazard=ADisasterManager::Find(GetWorld());
        if(!Hazard||!Hazard->Life->Window(State->Mission))
            return State->NearSurvey(Hero->GetActorLocation())||
                (ATinyState::AtCrate(Hero->GetActorLocation())&&(Hero->Carry||Hero->Pack->Has(7)));
    }
    if(State->NearSurvey(Hero->GetActorLocation())&&Hero->GetCharacterMovement()->IsMovingOnGround())
    {
        Mark(7,Hero);
        return true;
    }
    if((State->Mission==3||State->Mission==7)&&ATinyState::AtCrate(Hero->GetActorLocation())&&Hero->Pack->SubmitNut())
    {
        Mark(State->Progress()+1==State->Required()?7:(State->DeliveredMask<<1)|1,Hero);
        return true;
    }
    ATinyItem* Item=Hero->Carry.Get();
    if(!State||State->bLobby||!Item||Item->Holder!=Hero||!ATinyState::AtCrate(Hero->GetActorLocation()))return false;
    return AcceptPart(Item,Hero);
}
bool ATinyMode::AcceptPart(ATinyItem* Item,ATinyCharacter* Hero)
{
    auto* State=GetGameState<ATinyState>();
    if(!HasAuthority()||!State||State->bLobby||State->DeliveredMask==7||!IsValid(Item)||!IsValid(Hero))return false;
    if(Item->Holder&&(Hero->Carry!=Item||Item->Holder!=Hero))return false;
    if(State->Mission==6||State->Mission==8)
    {
        auto* Hazard=ADisasterManager::Find(GetWorld());
        if(!Hazard||!Hazard->Life->Window(State->Mission))return false;
    }
    const int32 I=Item->MissionPart-1;
    if(I<0||I>2||Parts[I].Get()!=Item||(State->DeliveredMask&(1<<I)))return false;
    if(State->Mission==4)
    {
        auto* Hazard=ADisasterManager::Find(GetWorld());
        if(!Hazard||Hazard->Phase!=EDisasterPhase::Cleaning)return !!Item->Holder;
    }
    if(Item->Assistant)Item->Unpair();
    if(Hero->Carry==Item){Hero->Carry=nullptr;Hero->ForceNetUpdate();}
    Parts[I].Reset();
    Item->Destroy();
    if(State->Mission==10)
    {
        State->Fitted|=1<<I;
        if(State->Fitted==7)
        {
            if(auto* Devices=APopDevices::Find(GetWorld()))Devices->Code.Reset();
            State->ForceNetUpdate();
            return true;
        }
    }
    Mark(State->Required()==1?7:1<<I,Hero);
    return true;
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
void ATinyMode::Mark(uint8 Bits,ATinyCharacter* Hero)
{
    auto* State=GetGameState<ATinyState>();
    State->DeliveredMask|=Bits;
    UE_LOG(LogTemp,Display,TEXT("TD delivered mask=%d seat=%d"),State->DeliveredMask,Hero->Seat);
    if(State->DeliveredMask==7)
    {
        State->FinishSeconds=FMath::Max(1,FMath::RoundToInt(GetWorld()->GetTimeSeconds()-State->StartedAt));
        for(const auto& Entry:Seats)
            if(auto* C=Cast<ATinyController>(Entry.Key.Get()))C->ClientReward(State->FinishSeconds);
        if(auto* Hazard=ADisasterManager::Find(GetWorld()))Hazard->ReturnToDock();
    }
    State->ForceNetUpdate();
}
