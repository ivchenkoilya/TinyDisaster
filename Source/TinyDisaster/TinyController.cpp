#include "TinyController.h"
#include "Camera/CameraActor.h"
#include "FieldHud.h"
#include "HouseLife.h"
#include "FieldPack.h"
#include "TinyVoice.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TinyCharacter.h"
#include "TinyMenu.h"
#include "TinyMode.h"
#include "AfterDarkRuns.h"
#include "TinyItem.h"
#include "TinyClimb.h"
#include "DisasterManager.h"
#include "KitchenLife.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/LocalPlayer.h"
#include "AudioDevice.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"

namespace
{
    const FName RoomPackage(TEXT("/Game/Maps/LivingRoom"));
    const TCHAR* Prefs=TEXT("Tiny.Disaster");
    FString LastError;
}

ATinyController::ATinyController(){bAutoManageActiveCameraTarget=true;}
void ATinyController::SetupInputComponent()
{
    Super::SetupInputComponent();
    auto Bind=[&](FKey Key,void (ATinyController::*Action)(),EInputEvent Event=IE_Pressed)
    {
        auto& Binding=InputComponent->BindKey(Key,Event,this,Action);
        Binding.bExecuteWhenPaused=true;
        Binding.bConsumeInput=false;
    };
    Bind(EKeys::Tab,&ATinyController::Inventory);
    Bind(EKeys::CapsLock,&ATinyController::GuideToggle);
    Bind(EKeys::A,&ATinyController::StruggleLeft);
    Bind(EKeys::D,&ATinyController::StruggleRight);
    Bind(EKeys::B,&ATinyController::Inventory);
    Bind(EKeys::One,&ATinyController::Slot1);
    Bind(EKeys::Two,&ATinyController::Slot2);
    Bind(EKeys::Three,&ATinyController::Slot3);
    Bind(EKeys::Four,&ATinyController::Slot4);
    Bind(EKeys::Five,&ATinyController::Slot5);
    Bind(EKeys::Six,&ATinyController::Slot6);
    Bind(EKeys::Seven,&ATinyController::Slot7);
    Bind(EKeys::Eight,&ATinyController::Slot8);
    Bind(EKeys::MouseScrollUp,&ATinyController::Previous);
    Bind(EKeys::MouseScrollDown,&ATinyController::Next);
    Bind(EKeys::LeftMouseButton,&ATinyController::MouseDown);
    Bind(EKeys::LeftMouseButton,&ATinyController::CursorUp,IE_Released);
    Bind(EKeys::Left,&ATinyController::Left);
    Bind(EKeys::Right,&ATinyController::Right);
    Bind(EKeys::Up,&ATinyController::Up);
    Bind(EKeys::Down,&ATinyController::Vertical);
    Bind(EKeys::Enter,&ATinyController::Approve);
    Bind(EKeys::X,&ATinyController::DropSelection);
    Bind(EKeys::F,&ATinyController::Torch);
    Bind(EKeys::Q,&ATinyController::BaseMenu);
    InputComponent->BindAction(TEXT("Menu"),IE_Pressed,this,&ATinyController::Escape).bExecuteWhenPaused=true;
}
void ATinyController::BeginPlay()
{
    Super::BeginPlay();
    if(IsLocalController())LoadControls();
    if(!IsLocalController())return;
    GEngine->OnNetworkFailure().AddUObject(this,&ATinyController::NetworkFailure);
    // Warm short cues while the loading screen is still up. Ownership is
    // scoped to the local session so map changes and GC remain safe.
    for(const TCHAR* Clip:{TEXT("Click"),TEXT("Climb"),TEXT("Confirm"),TEXT("Impact"),TEXT("Jump"),TEXT("Land"),
        TEXT("Pickup"),TEXT("Room"),TEXT("StepRug1"),TEXT("StepRug2"),TEXT("StepWood1"),TEXT("StepWood2"),
        TEXT("Vacuum"),TEXT("VacuumAlert"),TEXT("VacuumCatch"),TEXT("Grapnel"),TEXT("Tension"),TEXT("Canopy"),
        TEXT("SwitchOn"),TEXT("Bandage"),TEXT("Satchel"),TEXT("Coil"),TEXT("Tumble"),TEXT("HouseStep1"),TEXT("HouseStep2"),TEXT("DoorOpen"),
        TEXT("HouseCloth"),TEXT("SeatCreak"),TEXT("CatCall"),TEXT("HouseFall"),TEXT("HouseRumble"),
        TEXT("FanLoop"),TEXT("CatPurr"),TEXT("Transfer"),TEXT("Change"),TEXT("Ratchet"),
        TEXT("NightStreet"),TEXT("NightBreath"),TEXT("NightSilk"),TEXT("NightHiss"),TEXT("NightSkitter")})
        if(auto* S=TinyAudio::Find(Clip))SoundBank.Add(S);
    UE_LOG(LogTemp,Display,TEXT("TD sound bank %d/41"),SoundBank.Num());
    auto* Authority=GetWorld()->GetAuthGameMode<ATinyMode>();
    LocalBook=Authority?Authority->Book.Get():UExpeditionProfile::Open(this);
    Profile=Authority?LocalBook.Get():NewObject<UExpeditionProfile>(this);
    bSaveError=LocalBook->bReadOnly;
    if(!Authority)
    {
        Profile->Personal.Normalize();
        if(!LocalBook->Write())bSaveError=true;
    }
    GConfig->GetInt(Prefs,TEXT("DotSize"),DotSize,GGameUserSettingsIni);
    GConfig->GetInt(Prefs,TEXT("DotColor"),DotColor,GGameUserSettingsIni);
    DotSize=FMath::Clamp(DotSize,0,7);DotColor=FMath::Clamp(DotColor,0,2);
    GConfig->GetFloat(Prefs,TEXT("ViewAngle"),FOV,GGameUserSettingsIni);
    GConfig->GetFloat(Prefs,TEXT("MouseSensitivity"),Sensitivity,GGameUserSettingsIni);
    Sensitivity=FMath::Clamp(Sensitivity,.013f,.13f);
    GConfig->GetFloat(Prefs,TEXT("Volume"),MasterVolume,GGameUserSettingsIni);
    MasterVolume=FMath::Clamp(MasterVolume,0.f,1.f);
    FOV=FMath::Clamp(FOV,70.f,110.f);
    GConfig->GetInt(Prefs,TEXT("Quality"),QualityLevel,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("SimpleSpider"),bSimpleSpider,GGameUserSettingsIni);
    GConfig->GetBool(Prefs,TEXT("English"),bEnglish,GGameUserSettingsIni);
    QualityLevel=FMath::Clamp(QualityLevel,0,3);
    GConfig->GetInt(Prefs,TEXT("FrameLimitIndex"),FrameLimitIndex,GGameUserSettingsIni);
    FrameLimitIndex=FMath::Clamp(FrameLimitIndex,0,4);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDUncapped")))FrameLimitIndex=4;
    if(FParse::Param(FCommandLine::Get(),TEXT("TDMedium"))) QualityLevel=1;
    if(FParse::Param(FCommandLine::Get(),TEXT("TDEnglish")))bEnglish=true;
    if(FParse::Param(FCommandLine::Get(),TEXT("TDLow"))) QualityLevel=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("TDHigh"))) QualityLevel=2;
    if(FParse::Param(FCommandLine::Get(),TEXT("TDEpic"))) QualityLevel=3;
#endif
    ApplySettings();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(Mode && Mode->IsTitle())
    {
        Notice=LastError;
        LastError.Reset();
        ShowScreen(1);
    }
    else ShowScreen(State && State->bLobby?3:0);
    if(auto* S=TinyAudio::Find(TEXT("Room")))UGameplayStatics::SpawnSound2D(this,S,.13f);
}
void ATinyController::NetworkFailure(UWorld* World,UNetDriver*,ENetworkFailure::Type,const FString& Error)
{
    if(World && World!=GetWorld())return;
    Notice=Error.Contains(TEXT("Room full")) ? L(TEXT("В комнате уже четыре игрока"),TEXT("Room full. All four places are taken.")) : L(TEXT("Связь потеряна. Проверьте адрес и доступность комнаты."),TEXT("Connection lost. Check the address and try again."));
    if(Error.Contains(TEXT("Invalid invitation")))Notice=L(TEXT("Код комнаты устарел"),TEXT("The invitation has expired"));
    if(Error.Contains(TEXT("Expedition finished")))
        Notice=L(TEXT("Экспедиция завершена. Дождитесь нового раунда."),TEXT("Expedition finished. Join when the next round starts."));
    LastError=Notice;
}
void ATinyController::ShowScreen(int32 Index)
{
    if(Index!=0)
    {
        bGuideOpen=false;
        if(auto* Hero=Cast<ATinyCharacter>(GetPawn())){Hero->Sprint(false); Hero->StopJumping();Hero->UnCrouch();}
    }
    if(Menu){Menu->RemoveFromParent();Menu=nullptr;}
    Screen=Index;
    if(GetNetMode()==NM_Standalone)SetPause(Index==2||Index==4);
    bShowMouseCursor=Index!=0;
    if(Index==4||Index==5)
    {
        SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        OpenedAt=FPlatformTime::Seconds();
        Drag=-1;
    }
    else if(Index)
    {
        Menu=CreateWidget<UTinyMenu>(this,UTinyMenu::StaticClass());
        Menu->AddToViewport();
        SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    }
    else
    {
        SetInputMode(FInputModeGameOnly());
        FlushPressedKeys();
    }
    UE_LOG(LogTemp,Display,TEXT("TD screen=%d"),Screen);
}
void ATinyController::Click(){UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Click")),.85f);}
void ATinyController::StartSolo(){UGameplayStatics::OpenLevel(this,RoomPackage,true,FString::Printf(TEXT("Solo?Mission=%d"),SelectedMission));}
void ATinyController::Host(){UGameplayStatics::OpenLevel(this,RoomPackage,true,FString::Printf(TEXT("listen?Room?PrivateRoom?Mission=%d"),SelectedMission));}
void ATinyController::ReturnToMenu()
{
    if(GetNetMode()==NM_Standalone)SetPause(false);
    UGameplayStatics::OpenLevel(this,RoomPackage,true);
}
void ATinyController::Join(const FString& Address)
{
    const FString Endpoint=ATinyMode::DecodeRoom(Address.TrimStartAndEnd().ToUpper());
    if(Endpoint.IsEmpty())
    {
        Notice=L(TEXT("Проверьте код приглашения"),TEXT("Check the invitation code"));
        return;
    }
    Notice=L(TEXT("Подключение…"),TEXT("Connecting…"));
    ClientTravel(Endpoint,TRAVEL_Absolute);
}
void ATinyController::Escape()
{
    if(bGuideOpen){bGuideOpen=false;return;}
    if(Menu&&Menu->BackToMain())return;
    if(Screen==2||Screen==4||Screen==5)ResumePlay();
    else if(Screen==0)ShowScreen(2);
}
void ATinyController::ResumePlay(){ShowScreen(0);}
bool ATinyController::IsRoomHost() const{return HasAuthority()&&IsLocalController();}
void ATinyController::LaunchRoom()
{
    if(IsRoomHost())
        if(auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>()){Mode->Launch();ShowScreen(0);}
}
void ATinyController::ApplyPreferences(float NewFOV,int32 Quality,float Volume,float NewSensitivity,int32 NewFrameLimitIndex)
{
    FOV=FMath::Clamp(NewFOV,70.f,110.f);
    Sensitivity=FMath::Clamp(NewSensitivity,.013f,.13f);
    MasterVolume=FMath::Clamp(Volume,0.f,1.f);
    QualityLevel=FMath::Clamp(Quality,0,3);
    FrameLimitIndex=FMath::Clamp(NewFrameLimitIndex,0,4);
    GConfig->SetInt(Prefs,TEXT("FrameLimitIndex"),FrameLimitIndex,GGameUserSettingsIni);
    ApplySettings();
    GConfig->SetBool(Prefs,TEXT("SimpleSpider"),bSimpleSpider,GGameUserSettingsIni);
    GConfig->SetInt(Prefs,TEXT("DotSize"),DotSize,GGameUserSettingsIni);
    GConfig->SetInt(Prefs,TEXT("DotColor"),DotColor,GGameUserSettingsIni);
    GConfig->SetFloat(Prefs,TEXT("ViewAngle"),FOV,GGameUserSettingsIni);
    GConfig->SetFloat(Prefs,TEXT("MouseSensitivity"),Sensitivity,GGameUserSettingsIni);
    GConfig->SetFloat(Prefs,TEXT("Volume"),MasterVolume,GGameUserSettingsIni);
    GConfig->SetInt(Prefs,TEXT("Quality"),QualityLevel,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    Notice=L(TEXT("Настройки сохранены"),TEXT("Settings saved"));
}
void ATinyController::SetEnglish(bool Enabled)
{
    bEnglish=Enabled;
    Notice.Reset();
    GConfig->SetBool(Prefs,TEXT("English"),bEnglish,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
void ATinyController::ApplySettings()
{
    if(auto* Settings=GEngine->GetGameUserSettings())
    {
        Settings->SetOverallScalabilityLevel(QualityLevel);
        static constexpr float Scale[]={72.f,100.f,100.f,100.f};
        Settings->SetResolutionScaleValueEx(Scale[QualityLevel]);
        if(GetWorld()->WorldType==EWorldType::Game)
            Settings->SetFrameRateLimit(float(FrameRateFor(FrameLimitIndex)));
        Settings->ApplyNonResolutionSettings();
        float Normalized,Actual,Minimum,Maximum;
        Settings->GetResolutionScaleInformationEx(Normalized,Actual,Minimum,Maximum);
        UE_LOG(LogTemp,Display,TEXT("TD graphics preset=%d scale=%.1f cap=%.0f"),QualityLevel,Actual,Settings->GetFrameRateLimit());
    }
    if(auto Device=GetWorld()->GetAudioDevice())Device->SetTransientPrimaryVolume(MasterVolume);
}
void ATinyController::Quit(){UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);}
void ATinyController::PlayerTick(float Dt)
{
    Super::PlayerTick(Dt);
    if(HasAuthority()&&GetWorld()->GetTimeSeconds()>=NextScan)
    {
        NextScan=GetWorld()->GetTimeSeconds()+.25;
        ScanSites();
    }
    if(!IsLocalController())return;
    UpdatePresentation(Dt);
    if(IsRoomHost())AdminTick(Dt);
    if(auto* State=GetWorld()->GetGameState<ATinyState>())
    {
        if(auto* Hero=Cast<ATinyCharacter>(GetPawn()); Hero&&Profile&&Screen!=1)
        {
            if(Initialized.Get()!=Hero)
            {
                Initialized=Hero;
#if !UE_BUILD_SHIPPING
                // The replacement test process shares the original peer's identity.
                if(FParse::Param(FCommandLine::Get(),TEXT("TDReconnect")))
                {
                    if(!HasAuthority()&&!Hero->Seat){Initialized.Reset();return;}
                    LocalBook->Key=FGuid(754,0,0,Hero->Seat+1);
                }
#endif
                ServerIdentify(LocalBook->Key);
            }
            HideoutTick();
            if((Screen==4||Screen==5)&&(Hero->IsDown()||!Hero->CanAct()||State->DeliveredMask==7))ResumePlay();
        }
        if(State->bLobby && Screen!=3)ShowScreen(3);
        if(!State->bLobby && Screen==3)ShowScreen(0);
        if(PreviousMask>=0 && State->DeliveredMask>PreviousMask)
            UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Confirm")),.7f);
        PreviousMask=State->DeliveredMask;
    }
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDAdmin"))){CheckAdmin(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDRunChecks"))){CheckRuns(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDHideout"))){CheckHideout(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDGearLab"))){CheckGearLab(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDKitchen"))){CheckKitchen(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDKitchenNet"))){CheckKitchenLan(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDContracts"))){ContractCheck(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDEnergy"))){CheckEnergy(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDAfterglow"))){CheckAfterglow(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDBotCheck"))){CheckBot(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDWorkshop"))){CheckWorkshop(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDPop"))){CheckPop(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDHouse"))||FParse::Param(FCommandLine::Get(),TEXT("TDRoutine"))){CheckHouse(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDSurvivorCheck"))){CheckSurvival(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDTeamGear"))){CheckTeamGear(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDGear"))){CheckGear(Dt);return;}
    static const bool bChaosTest=FParse::Param(FCommandLine::Get(),TEXT("TDChaos"));
    static const bool bVacTest=FParse::Param(FCommandLine::Get(),TEXT("TDVacuum"));
    static const bool bNetworkTest=FParse::Param(FCommandLine::Get(),TEXT("TDNetTest"));
    if(bNetworkTest){CheckNetwork(Dt);return;}
    static const bool bNightCheck=FParse::Param(FCommandLine::Get(),TEXT("TDNight"));
    if(bNightCheck){CheckNight(Dt);return;}
    static const bool bReleaseTest=FParse::Param(FCommandLine::Get(),TEXT("TDPerf"))||FParse::Param(FCommandLine::Get(),TEXT("TDShowcase"));
    if(bReleaseTest){CheckRelease(Dt);return;}
    if(bChaosTest){CheckChaos(Dt);return;}
    if(bVacTest){CheckVacuum(Dt);return;}
    CheckPlay(Dt);
#endif
}

void ATinyHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* C=Cast<ATinyController>(GetOwningPlayerController());
    auto* Hero=C?Cast<ATinyCharacter>(C->GetPawn()):nullptr;
    if(!Canvas||!Hero)return;
    if(C->Screen==0&&C->bCleanView&&!C->bAdminPanel)return;
    if(C->Screen==5){DrawHideout(C,Hero);return;}
    if(C->Screen==4){DrawPack(C,Hero);return;}
    if(C->Screen!=0)return;
    auto Tr=[C](const TCHAR* Ru,const TCHAR* En){return C->bEnglish?En:Ru;};
    auto Prop=[C](const ATinyItem* Part)->FString
    {
        if(!C->bEnglish)return Part->Label;
        if(const auto* MissionState=C->GetWorld()->GetGameState<ATinyState>();
            MissionState&&MissionState->Route>=ATinyState::KitchenChip&&Part->MissionPart)
            return MissionState->CargoName(Part->MissionPart-1,true);
        static const TMap<FString,FString> Names={
            {TEXT("Chip"),TEXT("Microchip")},{TEXT("Gear"),TEXT("Gear")},{TEXT("Battery"),TEXT("AA battery")},
            {TEXT("Clip"),TEXT("Paper clip")},{TEXT("Coin"),TEXT("Coin")},{TEXT("BottleCap"),TEXT("Bottle cap")},
            {TEXT("Button"),TEXT("Button")},{TEXT("Pencil"),TEXT("Pencil")},{TEXT("Dice"),TEXT("Die")},
            {TEXT("Eraser"),TEXT("Eraser")},{TEXT("Spool"),TEXT("Thread spool")},{TEXT("Nut"),TEXT("Hex nut")},
            {TEXT("Berry"),TEXT("Berry")},{TEXT("Lid"),TEXT("Jar lid")},
            {TEXT("Roll"),TEXT("Dish cloth")},{TEXT("Wafer"),TEXT("Wafer packet")},
            {TEXT("Marble"),TEXT("Glass marble")},{TEXT("Cork"),TEXT("Cork")}
        };
        if(const FString* Name=Names.Find(Part->Model))return *Name;
        return Part->Model;
    };
    float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Clamp(H/1000.f,.65f,2.f);
    const FLinearColor White(1.f,.95f,.85f),Dark(.008f,.006f,.023f,.79f),Amber(1.f,.365f,.136f);
    struct FMeasuredText : FCanvasTextItem
    {
        using FCanvasTextItem::FCanvasTextItem;
        using FCanvasTextItem::GetTextSize;
    };
    auto Font=[&](float Size){return FSlateFontInfo(GEngine->GetMediumFont(),FMath::Max(8,FMath::RoundToInt(Size*10.5f*S)),Size>1.43f?TEXT("Bold"):TEXT("Regular"));};
    auto Label=[&](const FString& Str,float X,float Y,float Size,FLinearColor Color,bool Center=false)
    {
        FCanvasTextItem Line(FVector2D(FMath::RoundToInt(X),FMath::RoundToInt(Y)),FText::FromString(Str),Font(Size),Color);
        Line.bCentreX=Center;
        Line.EnableShadow(FLinearColor(0,0,0,.78f*Color.A),FVector2D(0,1));
        Canvas->DrawItem(Line);
    };
    const auto P=Hero->GetActorLocation();
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State)return;
    const auto* Danger=ADisasterManager::Find(GetWorld());
    const auto* Home=Danger?Danger->Life.Get():nullptr;
    if(C->bAdminPanel&&Home)
    {
        const float U=FMath::Min(H/850.f,W/1440.f),X=W-460*U,Y=H*.5f-309*U;
        const int M=Home->MinutesOfDay();
        const int Rate=State->HostClock.Round==State->Round?State->HostClock.Rate:1;
        const FLinearColor Gold(1.f,.65f,.21f),Mint(.38f,.92f,.82f),Gray(.68f,.74f,.8f);
        DrawRect(FLinearColor(.006f,.013f,.022f,.96f),X,Y,428*U,618*U);
        DrawRect(Gold,X,Y,428*U,3*U);
        Label(Tr(TEXT("ПУЛЬТ ВЕДУЩЕГО"),TEXT("HOST CONTROLS")),X+22*U,Y+19*U,1.35f*U/S,Gold);
        Label(FString::Printf(TEXT("%02d:%02d"),M/60,M%60),X+22*U,Y+47*U,3.1f*U/S,White);
        Label(Rate?FString::Printf(TEXT("× %d"),Rate):C->L(TEXT("Пауза часов"),TEXT("Clock paused")),X+246*U,Y+65*U,1.4f*U/S,Mint);
        auto Row=[&](int Index,const TCHAR* Key,const FString& Name,bool Active=false)
        {
            const float Top=Y+(109+Index*33)*U;
            if(Active)DrawRect(FLinearColor(.025f,.095f,.1f,.95f),X+12*U,Top,404*U,32*U);
            Label(Key,X+22*U,Top+6*U,1.29f*U/S,Gold);
            Label(Name,X+102*U,Top+6*U,1.27f*U/S,Active?Mint:White);
        };
        Row(0,TEXT("1   2   3"),Tr(TEXT("Рассвет   /   Утро   /   День"),TEXT("Dawn   /   Morning   /   Day")));
        Row(1,TEXT("4   5   6"),Tr(TEXT("Вечер   /   Сумерки   /   Ночь"),TEXT("Evening   /   Dusk   /   Night")));
        Row(2,TEXT("←    →"),Tr(TEXT("Сдвиг на 15 минут"),TEXT("Adjust by 15 minutes")));
        Row(3,TEXT("7"),Rate?Tr(TEXT("Остановить часы"),TEXT("Pause clock")):Tr(TEXT("Запустить часы"),TEXT("Resume clock")),!Rate);
        Row(4,TEXT("8"),Tr(TEXT("Скорость часов   ×1   ×4   ×12"),TEXT("Clock speed   ×1   ×4   ×12")),Rate>1);
        Row(5,TEXT("9"),Tr(TEXT("Свет в обеих комнатах"),TEXT("Toggle both room lights")));
        Row(6,TEXT("0"),Tr(TEXT("Вернуть время контракта"),TEXT("Restore contract time")));
        Row(7,TEXT("F7"),Tr(TEXT("23:00   /   Погасить свет"),TEXT("23:00   /   Lights out")));
        Row(8,TEXT("F9"),C->bHostFlight?Tr(TEXT("Приземлиться"),TEXT("Land")):Tr(TEXT("Полёт героя"),TEXT("Fly character")),C->bHostFlight);
        Row(9,TEXT("F5"),C->ScoutCamera?Tr(TEXT("К герою"),TEXT("Back to character")):Tr(TEXT("Свободная камера с земли"),TEXT("Free camera from ground")),C->ScoutCamera!=nullptr);
        Row(10,TEXT("F10"),Tr(TEXT("Скрыть интерфейс"),TEXT("Hide HUD")));
        Row(11,TEXT("F8"),Tr(TEXT("Закрыть панель"),TEXT("Close panel")));
        DrawRect(FLinearColor(.12f,.15f,.18f),X+22*U,Y+515*U,384*U,U);
        Label(Tr(TEXT("WASD   Полёт      Shift   Ускорение"),TEXT("WASD   Fly      Shift   Boost")),X+22*U,Y+532*U,1.2f*U/S,Mint);
        Label(Tr(TEXT("Пробел   Вверх      Ctrl   Вниз"),TEXT("Space   Ascend      Ctrl   Descend")),X+22*U,Y+557*U,1.2f*U/S,Mint);
        Label(Tr(TEXT("Часы общие. Таймер задания идёт."),TEXT("Shared clock. Deadlines keep running.")),X+22*U,Y+585*U,1.07f*U/S,Gray);
        return;
    }
    if(C->ScoutCamera||C->bHostFlight)
    {
        Label(C->ScoutCamera?Tr(TEXT("F5   К герою"),TEXT("F5   Return")):Tr(TEXT("F9   Приземлиться"),TEXT("F9   Land")),W*.5f,H*.91f,1.32f,White,true);
        Label(TEXT("WASD    /    Space + Ctrl    /    Shift    /    F8    /    F10"),W*.5f,H*.95f,1.08f,Amber,true);
        return;
    }
    const bool HeldByResident=Home&&Home->InHand()&&Home->Pinned==Hero;
    const bool Trapped=HeldByResident||(Danger&&Danger->IsTrapped(Hero));
    const bool Nuts=State->NeedsNuts();
    const bool Locked=Home&&!Home->Window(State->Mission);
    const bool Complete=State->DeliveredMask==7;
    const bool AtBase=State->AtBase(P);
    const bool Deliver=(Hero->Carry&&Hero->Carry->MissionPart)||(Nuts&&Hero->Pack->Has(7));
    const auto* Pack=Hero->Pack.Get();
    const FString MissionTitle=State->RouteTitle(C->bEnglish);
    const bool Cinematic=C->GetViewTarget()!=Hero&&!Trapped;
    const bool Guide=(C->bGuideOpen||C->bPreviewGuide)&&!Trapped&&!Hero->IsDown();
    const FLinearColor Red(1,.26f,.13f),Sky(.4f,.63f,1.f),Ink(.011f,.009f,.03f,.94f);
    S=FMath::Min(S,W/1080.f);
    auto Clock=[](int32 Seconds){return FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60);};
    auto Banner=[&](const FString& Caption,float X,float Y,float Size,FLinearColor Color,FLinearColor Fill)
    {
        FMeasuredText Line(FVector2D::ZeroVector,FText::FromString(Caption),Font(Size),Color);
        const auto Box=Line.GetTextSize(1.f);
        DrawRect(Fill,X-Box.X*.5f-14*S,Y-7*S,Box.X+28*S,Box.Y+14*S);
        Label(Caption,X,Y,Size,Color,true);
    };
    if(C->InIntro())
    {
        const float T=32.f-C->IntroLeft;
        const float Cuts[]={0,6,10,15,19,24,28,32};
        int Cut=0;
        while(Cut<6&&T>=Cuts[Cut+1])++Cut;
        const float A=FMath::Clamp(FMath::Min(T-Cuts[Cut],Cuts[Cut+1]-T)*3.5f,0.f,1.f);
        const TCHAR* Story[]={
            Tr(TEXT("Лаборатория 04. Цель — перенести меня на соседнюю платформу."),TEXT("Lab 04. The goal is to teleport me to the other platform.")),
            Tr(TEXT("Два с половиной метра. Пускаю импульс."),TEXT("Two and a half metres. Starting the pulse.")),
            Tr(TEXT("Приёмник не отвечает. Стоп! Кольцо всё ещё под током!"),TEXT("No signal from the receiver. Stop! The ring is still live!")),
            Tr(TEXT("Сбой масштаба. Мой рост… пять сантиметров?"),TEXT("Scale error. I’m… five centimetres tall?")),
            Tr(TEXT("Это же гостиная… Куда меня выбросило?"),TEXT("A living room… Where did I land?")),
            Tr(TEXT("Под диваном мой аварийный модуль. Корпус цел."),TEXT("My emergency unit landed under the sofa. It’s intact.")),
            Tr(TEXT("Верну три детали на место и запущу обратный импульс."),TEXT("Replace the three missing parts, then fire the return pulse."))};
        const float Flash=FMath::Clamp(1.f-FMath::Abs(T-19.f)*1.65f,0.f,1.f);
        if(Flash>0)DrawRect(FLinearColor(1,.85f,.64f,Flash),0,0,W,H);
        DrawRect(FLinearColor(0,0,0,.87f),0,0,W,.074f*H);
        DrawRect(FLinearColor(0,0,0,.87f),0,H*.926f,W,.074f*H);
        Banner(Story[Cut],W*.5f,H*.845f,1.52f,FLinearColor(1,.97f,.88f,A),FLinearColor(0,.009f,.009f,.71f*A));
        Label(C->KeyText(EKeys::E)+Tr(TEXT("     Пропустить"),TEXT("     Skip")),W-167*S,H-51*S,1.19f,White);
        return;
    }
    UTinyVoice::DrawPreview(this,C,Hero,W,H,S);
    if(Complete&&!Trapped)
    {
        const auto& Plan=State->RunPlan;
        const float Mid=W*.5f,Top=H*.5f-224*S;
        DrawRect(Ink,Mid-312*S,Top,624*S,448*S);
        DrawRect(Amber,Mid-312*S,Top,624*S,3*S);
        Label(Plan.Failed?Tr(TEXT("СРОК ИСТЁК"),TEXT("DEADLINE MISSED")):State->Mission==10?Tr(TEXT("ИМПУЛЬС ПОЛУЧЕН"),TEXT("PULSE RECEIVED")):Tr(TEXT("ЭКСПЕДИЦИЯ ЗАВЕРШЕНА"),TEXT("EXPEDITION COMPLETE")),Mid,Top+31*S,1.25f,Amber,true);
        Label(MissionTitle,Mid,Top+65*S,2.55f,White,true);
        Label(FString(Tr(TEXT("Время экспедиции    "),TEXT("Expedition time    ")))+Clock(State->FinishSeconds),Mid,Top+121*S,1.23f,White,true);
        DrawLine(Mid-256*S,Top+166*S,Mid+256*S,Top+166*S,FLinearColor(1,1,1,.18f),S);
        const auto Pay=Plan.Settlement(State->BonusDone);
        const int32 Awards[]={Pay.Crumbs,Pay.Scrap,Pay.Core,Pay.XP};
        const TCHAR* Currency[]={TEXT("CRUMBS"),TEXT("SCRAP"),TEXT("CORE"),TEXT("XP")};
        for(int I=0;I<4;++I)
        {
            float X=Mid+138*S*(I-1.5f);
            Label(FString::Printf(TEXT("+%d"),Awards[I]),X,Top+181*S,2.1f,Amber,true);
            Label(Currency[I],X,Top+221*S,1.09f,White,true);
        }
        if(C->bSaveError)Label(Tr(TEXT("Не удалось сохранить профиль"),TEXT("Could not save your profile")),Mid,Top+257*S,1.16f,Red,true);
        else if(C->Profile)Label((C->bEnglish?FString::Printf(TEXT("Expeditions    %d      •      Best time    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds)):FString::Printf(TEXT("Пройдено экспедиций    %d      •      Рекорд    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds))),Mid,Top+257*S,1.16f,Sky,true);
        Label(FString::Format(Tr(TEXT("{0}     Этапы  {1}/{2}     Спасено  {3}     Гибели  {4}"),TEXT("{0}     Stages  {1}/{2}     Rescues  {3}     Deaths  {4}")),
            {FString(Plan.Name()),State->Leg+int(!Plan.Failed),int(State->LegCount),Plan.Rescues,Plan.Deaths}),Mid,Top+293*S,1.14f,White,true);
        FString Detail;
        if(Plan.Failed)Detail=FString::Format(Tr(TEXT("Расходы на эвакуацию до {0} CRUMBS"),TEXT("Evacuation cost up to {0} CRUMBS")),{15*Plan.Grade()});
        else if(C->Profile&&C->Profile->Personal.LastFinds)
        {
            const uint32 Finds=uint32(C->Profile->Personal.LastFinds);
            Detail=Tr(TEXT("Находка    "),TEXT("Found    "))+AfterDark::FindName(FMath::CountTrailingZeros(Finds),C->bEnglish);
            if(FMath::CountBits(Finds)>1)Detail+=FString::Printf(TEXT("   +%d"),int(FMath::CountBits(Finds))-1);
        }
        else if(State->BonusDone)Detail=Tr(TEXT("Дополнительная цель выполнена"),TEXT("Optional objective complete"));
        else Detail=Tr(TEXT("Испытания и находки в разделе «Трофеи»"),TEXT("See Trophies for challenges and finds"));
        Label(Detail,Mid,Top+331*S,1.19f,Amber,true);
        Label(C->IsRoomHost()?FString::Format(Tr(TEXT("{0}    Новая экспедиция         Esc    Меню"),TEXT("{0}    New expedition         Esc    Menu")),{C->KeyText(EKeys::R)}):Tr(TEXT("Ждём решения ведущего"),TEXT("Waiting for the host")),Mid,Top+391*S,1.38f,White,true);
        return;
    }
    const uint8 Mask=State->Mission==10?State->Fitted:State->DeliveredMask;
    const int Count=State->Progress(),Required=State->Required();
    const bool Console=State->Calibrating();
    const bool Here=State->AtCrate(P);
    const TCHAR* Modules[]={Tr(TEXT("Ток"),TEXT("Power")),Tr(TEXT("Чип"),TEXT("Chip")),Tr(TEXT("Оптика"),TEXT("Lens"))};
    FString Code;
    for(TCHAR Digit:State->Order)
    {
        if(!Code.IsEmpty())Code+=TEXT("  /  ");
        if(Digit>='1'&&Digit<='3')Code+=Modules[Digit-'1'];
    }
    if(!Guide&&!Trapped&&!Hero->IsDown())
    {
        const FString Title=Console?(State->Armed()?Tr(TEXT("Запустить установку"),TEXT("Fire the pulse")):Tr(TEXT("Настроить импульс"),TEXT("Tune the pulse"))):State->Task(C->bEnglish);
        const int Need=Console?State->Order.Len():Required;
        const int Reached=Console?State->Tuned:Count;
        const int Minutes=Home?Home->MinutesOfDay():0;
        const float X=34*S,Y=34*S;
        const bool Day=Minutes>=390&&Minutes<1170;
        const FLinearColor TimeColor=Day?Amber:Sky;
        FMeasuredText Line(FVector2D::ZeroVector,FText::FromString(Title),Font(1.23f),White);
        const float Length=Line.GetTextSize(1.f).X+34*S;
        DrawRect(Dark,X,Y,Length+109*S,51*S);
        Instinct::FPen{*this,Canvas,X+24*S,Y+25*S,S}.Dial(Minutes,TimeColor,Ink);
        Label(Clock(Minutes),X+72*S,Y+13*S,1.46f,White,true);
        DrawRect(FLinearColor(1,1,1,.24f),X+109*S,Y+11*S,S,29*S);
        Label(Title,X+125*S,Y+8*S,1.23f,White);
        if(Need>0)
        {
            const float Gap=(Length-29*S)/Need;
            for(int I=0;I<Need;++I)
                DrawRect(I<Reached?TimeColor:FLinearColor(.38f,.4f,.56f,.65f),X+125*S+I*Gap,Y+36*S,Gap-4*S,2.5f*S);
        }
        if(Pack&&Pack->LampSlot()>=0&&(Pack->bLight||Pack->LampCharge()<20))
        {
            Label(FString::Format(Tr(TEXT("Заряд {0}%   ·   запас {1}"),TEXT("Cell {0}%   ·   spare {1}")),{int(Pack->LampCharge()),int(Pack->Spares)}),X,Y+(AtBase?82:58)*S,1.03f,Pack->LampCharge()<20?Amber:White);
        }
        if(AtBase)Label(C->KeyText(EKeys::CapsLock)+Tr(TEXT("   Задания      "),TEXT("   Tasks      "))+C->KeyText(EKeys::Tab)+Tr(TEXT("   Рюкзак"),TEXT("   Pack")),X,Y+58*S,1.04f,White);
    }
    if(Home&&!Trapped&&!Hero->IsDown())
    {
        int Active=0;
        bool CatWindup=false;
        for(int I=0;I<2;++I)
        {
            const uint8 Stage=Home->Threat(Hero,I==1);
            if(I==1&&Stage==2)CatWindup=true;
            const float Seen=Home->Awareness(Hero,I==1);
            if(!Stage&&Seen<.035f)continue;
            const float X=W-(70+104*Active++)*S,Y=65*S;
            const auto Tint=Stage==3?Sky:(Stage==1||Stage==2||Seen>.78f)?Red:Amber;
            Instinct::FPen{*this,Canvas,X,Y,S}.Track(I==1,Seen,Stage,Tint);
            const TCHAR* Status=Stage==1?Tr(TEXT("Погоня"),TEXT("Pursuit")):Stage==2?
                (I?Tr(TEXT("Замах!"),TEXT("Swipe!")):Tr(TEXT("Уходи!"),TEXT("Dodge!"))):Stage==3?Tr(TEXT("Ищет"),TEXT("Searching")):
                I?Tr(TEXT("Кот"),TEXT("Cat")):Tr(TEXT("Жилец"),TEXT("Resident"));
            Banner(Status,X,Y+40*S,1.02f,Tint,Dark);
        }
        if(!AtBase&&Home->Sheltered(P)&&!Guide)
            Banner(Tr(TEXT("В укрытии"),TEXT("In cover")),W*.5f,H-63*S,1.06f,Sky,Dark);
        bool Urgent=false;
        FString Hint=Home->Warning(P,C->bEnglish,Urgent);
        if(Danger->Kitchen&&UKitchenLife::Inside(P))
        {
            const FString Effect=Danger->Kitchen->Exposure(Hero,C->bEnglish);
            if(!Effect.IsEmpty()){Hint=Effect;Urgent=true;}
        }
        if(Danger->DrawingIn(Hero))Hint=Tr(TEXT("Тяга пылесоса"),TEXT("Vacuum suction"));
        if(CatWindup&&!Urgent)
        {
            Hint=Tr(TEXT("В сторону! Кот бьёт лапой"),TEXT("Sidestep the cat's swipe!"));
            Urgent=true;
        }
        if(!Hint.IsEmpty())Banner(FString::Format(*Hint,{C->KeyText(EKeys::LeftControl),C->KeyText(EKeys::F)}),W*.5f,42*S,1.14f,Urgent?Red:Amber,Dark);
    }
    int32 TrackedEdges[2]={};
    auto Waypoint=[&](FVector Goal,const FString& Name,bool Caption,bool Track)
    {
        FVector2D XY;
        const bool Visible=C->ProjectWorldLocationToScreen(Goal,XY,true) && XY.X>92*S && XY.X<W-92*S && XY.Y>145*S && XY.Y<H-124*S;
        if(!Visible)
        {
            if(!Track)return;
            const auto Relative=C->GetControlRotation().UnrotateVector(Goal-P);
            const float Side=Relative.Y<0?-1.f:1.f;
            const int32 EdgeRow=TrackedEdges[Side>0.f?1:0]++;
            XY=FVector2D(W*.5f+(W*.5f-104*S)*Side,H*.46f+EdgeRow*56*S);
            DrawLine(XY.X+Side*16*S,XY.Y-6*S,XY.X+Side*22*S,XY.Y,Amber,2*S);
            DrawLine(XY.X+Side*16*S,XY.Y+6*S,XY.X+Side*22*S,XY.Y,Amber,2*S);
        }
        for(int I:{-1,1})for(int J:{-1,1})
        {
            DrawLine(XY.X+7*S*I,XY.Y,XY.X,XY.Y+8*S*J,Ink,4*S);
            DrawLine(XY.X+7*S*I,XY.Y,XY.X,XY.Y+8*S*J,Amber,2*S);
        }
        if(Caption)Label(Name,XY.X,XY.Y-36*S,1.18f,Amber,true);
    };
    if(Trapped&&!HeldByResident)
    {
        const int Bits=Danger->ContactMask()&3;
        const bool Open=Bits==3;
        const FString Job=Open?Tr(TEXT("Шлюз открыт    /    Бегите к люку"),TEXT("Seal open    /    Reach the hatch")):
            FString(Tr(TEXT("Встаньте на обе площадки    "),TEXT("Stand on both plates    ")))+(Bits?TEXT("1/2"):TEXT("0/2"));
        Banner(Job,W*.5f,48*S,1.27f,Open?Sky:White,Ink);
        if(Open)Waypoint(Danger->VentPoint()+FVector(0,0,74),Tr(TEXT("Люк"),TEXT("Exit")),true,true);
        else
        {
            const int First=Bits==1?1:Bits==2?0:
                (FVector::DistSquared(P,Danger->ContactPoint(1))<FVector::DistSquared(P,Danger->ContactPoint(0))?1:0);
            for(int I=0;I<2;++I)
                if(!(Bits&(1<<I)))Waypoint(Danger->ContactPoint(I)+FVector(0,0,42),I?TEXT("B"):TEXT("A"),true,I==First);
        }
        if(Danger->DraftPulse()>.56f)
            Banner(C->KeyText(EKeys::LeftControl)+Tr(TEXT("   Прижаться к полу"),TEXT("   Brace against suction")),W*.5f,H*.83f,1.24f,Amber,Dark);
        return;
    }
    const bool LostLight=Home&&Home->Night()>.6f&&!AtBase&&(Pack->LampSlot()<0||(!Pack->Spares&&Pack->LampCharge()<=0));
    if(LostLight&&!Deliver&&!Console&&State->Mission!=ATinyState::Extraction&&!Hero->Casualty)
    {
        const bool FromKitchen=UKitchenLife::Inside(P);
        Waypoint(FromKitchen?FVector(-33900,-5508,165):State->Crate(),Tr(TEXT("К убежищу"),TEXT("Shelter")),true,true);
    }
    if((Deliver||Console)&&!Here)Waypoint(State->Crate()+FVector(0,0,85),Tr(TEXT("Контейнер"),TEXT("Parts bin")),true,true);
    if(C->PinnedSite>=0&&C->Profile)
    {
        const bool Found=(C->Profile->Personal.Pending&(1<<C->PinnedSite))!=0;
        Waypoint(Found?State->Crate():Hideout::Landmark(C->PinnedSite),Found?Tr(TEXT("На базу"),TEXT("Return")):Tr(TEXT("Отметка"),TEXT("Landmark")),true,true);
    }
    if(State->Mission==ATinyState::SearchParty&&IsValid(State->RescueCargo))
        Waypoint(State->RescueCargo->Carrier?State->Crate():State->RescueCargo->GetActorLocation()+FVector(0,0,92),State->RescueCargo->Carrier?Tr(TEXT("На базу"),TEXT("Return")):Tr(TEXT("Сигнал SOS"),TEXT("SOS")),true,true);
    if(State->Mission==ATinyState::SearchParty&&State->Route==ATinyState::FloodRescue&&!State->Fitted)
        Waypoint(State->Survey,Tr(TEXT("Последний сигнал"),TEXT("Last signal")),true,true);
    if(State->KitchenSurvey())
        Waypoint(State->Survey,Tr(TEXT("Замер"),TEXT("Reading")),true,true);
    if(Guide&&State->Route>=ATinyState::KitchenChip&&P.X>-34200&&!Deliver&&State->Mission!=ATinyState::Extraction&&!Hero->Casualty)
        Waypoint(FVector(-34200,-5508,150),Tr(TEXT("Кухня"),TEXT("Kitchen")),true,false);
    if(State->Mission==11)Waypoint(State->Crate(),Tr(TEXT("Возвращение"),TEXT("Extraction")),true,true);
    if(Guide&&State->Route>=11&&!State->BonusDone)Waypoint(State->BonusSpot+FVector(0,0,84),Tr(TEXT("Доп. цель"),TEXT("Optional")),true,true);
    if(State->Mission==2)Waypoint(State->Survey,Tr(TEXT("Вершина"),TEXT("Summit")),true,true);
    if(State->Mission==9)Waypoint(State->Survey+FVector(0,0,105),Tr(TEXT("Осмотр"),TEXT("Survey")),true,true);
    if(Home&&Home->Alert.Kind==EHouseEvent::Falling&&FVector::Dist2D(P,Home->Alert.Focus)<3300.)
        Waypoint(Home->Alert.Focus+FVector(0,0,110),Tr(TEXT("Опасно"),TEXT("Danger")),true,false);
    if(Nuts||Guide||!Hero->Carry)
    {
        const AFieldDrop* Closest=nullptr;
        double BestDistance=DBL_MAX;
        for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
        {
            const double Range=FVector::Dist(P,It->GetActorLocation());
            if(It->Kind==7&&Range<BestDistance){BestDistance=Range;Closest=*It;}
            if(It->Kind==7||Range<460.)
            {
                const auto& Tool=UFieldPack::Spec(It->Kind);
                Waypoint(It->GetActorLocation()+FVector(0,0,47),Tr(Tool.Ru,Tool.En),Guide||Range<470.,false);
            }
        }
        if(Closest&&Guide&&!Deliver)
            Waypoint(Closest->GetActorLocation()+FVector(0,0,47),Tr(TEXT("Гайка"),TEXT("Hex nut")),true,true);
    }
    if(Guide||!Deliver)
    {
        FString Hint[3];
        const TCHAR* Parts[3]={Tr(TEXT("Батарейка"),TEXT("Battery")),Tr(TEXT("Микрочип"),TEXT("Microchip")),Tr(TEXT("Шестерня"),TEXT("Gear"))};
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            const int I=int(It->MissionPart)-1;
            if(I<0||I>2||(Mask&(1<<I)))continue;
            FVector To=It->GetActorLocation()-P;
            const auto Local=FRotator(0,C->GetControlRotation().Yaw,0).UnrotateVector(To);
            const TCHAR* Dir=FMath::Abs(Local.Y)>FMath::Abs(Local.X)?(Local.Y>0?Tr(TEXT("справа"),TEXT("right")):Tr(TEXT("слева"),TEXT("left"))):(Local.X>0?Tr(TEXT("впереди"),TEXT("ahead")):Tr(TEXT("позади"),TEXT("behind")));
            if(Guide)Hint[I]=It->Holder?Tr(TEXT("в пути"),TEXT("in transit")):(C->bEnglish?FString::Printf(TEXT("%s   %.1f m"),Dir,To.Size()/3600.):FString::Printf(TEXT("%s   %.1f м"),Dir,To.Size()/3600.));
            if(!It->Holder && (Guide||To.SizeSquared()<FMath::Square(2450.)))
                Waypoint(It->GetActorLocation()+FVector(0,0,91),
                    State->Route>=ATinyState::KitchenChip?State->CargoName(I,C->bEnglish):Parts[(State->Mission==5||State->Mission==8)?1:I],
                    Guide||To.SizeSquared()<FMath::Square(930.),Guide&&(State->Required()==1||State->Mission==ATinyState::EnergyModule));
        }
        if(Guide&&State->Mission&&State->Mission!=10)
        {
            const TCHAR* TipsRu[]={TEXT(""),TEXT("Помогите второму игроку клавишей {E}."),TEXT("У края мебели примените крюк-кошку."),TEXT("Соберите три гайки. Сдавайте по одной."),TEXT("Сдайте груз, пока робот пылесосит."),TEXT("Крадитесь или бросьте вещь на {G}."),TEXT("Успейте сдать груз до ухода хозяина."),TEXT("Сдайте две гайки, пока робот работает."),TEXT("Присядьте у потока. Несите чип на базу."),TEXT("Найдите метку. В темноте нажмите {E}.")};
            const TCHAR* TipsEn[]={TEXT(""),TEXT("Press {E} to help a teammate carry."),TEXT("Use your hook at the edge of furniture."),TEXT("Find three nuts. Deliver one at a time."),TEXT("Deliver while the vacuum is running."),TEXT("Sneak or hold {G} to throw a decoy."),TEXT("Deliver before the owner leaves."),TEXT("Bring two nuts while the robot cleans."),TEXT("Crouch in gusts. Bring the chip home."),TEXT("Reach the marker. Press {E} in the dark.")};
            DrawRect(Ink,24*S,118*S,530*S,194*S);
            DrawRect(Amber,24*S,118*S,4*S,194*S);
            Label(MissionTitle,48*S,139*S,1.71f,White);
            if(State->Mission==ATinyState::EnergyModule||State->Mission==ATinyState::MaterialRun)
                Label(FString::Printf(TEXT("%d / %d"),Count,Required),465*S,143*S,1.19f,Sky);
            Label(FString(State->Mission>=10?State->Hint(C->bEnglish):Tr(TipsRu[State->Mission],TipsEn[State->Mission])).Replace(TEXT("{E}"),*C->KeyText(EKeys::E)).Replace(TEXT("{G}"),*C->KeyText(EKeys::G)),48*S,187*S,1.13f,White);
            if(State->Route>=11)Label(State->BonusText(C->bEnglish),48*S,224*S,1.1f,Sky);
            if(State->RunPlan.Card)
            {
                auto Info=FString::Format(Tr(TEXT("{0}   ·   Этап {1} / {2}"),TEXT("{0}   ·   Stage {1} / {2}")),{FString(State->RunPlan.Name()),State->Leg+1,int(State->LegCount)});
                if(State->RunPlan.Limit)
                {
                    const double Elapsed=State->RunPlan.Departed>=0.?State->GetServerWorldTimeSeconds()-State->RunPlan.Departed:0.;
                    Info+=Tr(TEXT("   ·   Осталось "),TEXT("   ·   Left "))+Clock(FMath::Max(0,State->RunPlan.Limit-FMath::FloorToInt(Elapsed)));
                }
                Label(Info,48*S,264*S,1.08f,Amber);
            }
            else Label(Hideout::Story(State->StoryStep,C->bEnglish),48*S,264*S,1.08f,Amber);
        }
        if(Guide&&(!State->Mission||State->Mission==10))
        {
            const float X=48*S;
            DrawRect(Ink,25*S,32*S,469*S,395*S);
            Label(Hideout::Story(State->StoryStep,C->bEnglish),X,387*S,1.08f,Amber);
            DrawRect(Amber,25*S,32*S,6*S,350*S);
            DrawRect(FLinearColor(.12f,.12f,.30f,.5f),31*S,32*S,463*S,91*S);
            Label(Clock(Home?Home->MinutesOfDay():0),406*S,57*S,1.21f,Sky);
            Label(FString::Format(Tr(TEXT("ЗАДАНИЯ     /     {0}"),TEXT("TASKS     /     {0}")),{C->KeyText(EKeys::CapsLock)}),X,56*S,1.05f,Amber);
            Label(MissionTitle,X,85*S,1.91f,White);
            Label(Console?Tr(TEXT("1   Ток         2   Чип         3   Оптика"),TEXT("1   Power         2   Chip         3   Lens")):FString::Format(Tr(TEXT("Бросьте детали в приёмник или сдайте на {0}"),TEXT("Throw parts into the tray or use {0}")),{C->KeyText(EKeys::E)}),X,132*S,1.22f,White);
            for(int I=0;I<3;++I)
            {
                const bool Done=(Mask&(1<<I))!=0;
                const float Y=(180+42*I)*S;
                DrawRect(FLinearColor(1,1,1,.13f),X,Y-10*S,416*S,S);
                DrawRect(Done?Amber:Sky,X,Y+2*S,3*S,16*S);
                Label(FString::Printf(TEXT("0%d    %s"),I+1,Parts[I]),X+12*S,Y,1.19f,Done?Sky:White);
                Label(Done?Tr(TEXT("готово"),TEXT("ready")):Hint[I],313*S,Y,1.12f,Done?Sky:Amber);
            }
            if(Console)
            {
                Label(State->Armed()?FString(Tr(TEXT("Настройка завершена"),TEXT("Calibration complete"))):Code,X,311*S,1.12f,Sky);
                Label(State->Armed()?FString::Format(Tr(TEXT("У ящика нажмите {0}. В группе нужен напарник."),TEXT("Press {0} at the bin. Teams need two operators.")),{C->KeyText(EKeys::E)}):Tr(TEXT("Пульт у ящика или клавиатура на столе"),TEXT("Use the bin controls or the desk keyboard")),X,342*S,1.04f,White);
            }
            else if(C->Profile)
            {
                const auto* Player=C->Profile.Get();
                Label(FString::Printf(TEXT("%d CRUMBS      %d SCRAP      %d XP"),Player->Crumbs,Player->Scrap,Player->Experience),X,314*S,1.1f,Sky);
                Label(FString::Format(Tr(TEXT("{0}    Рюкзак         {1}    Фонарик"),TEXT("{0}    Backpack         {1}    Flashlight")),{C->KeyText(EKeys::Tab),C->KeyText(EKeys::F)}),X,343*S,1.09f,White);
            }
        }
    }
    if(Guide&&State->LegCount>1)Label(FString::Printf(TEXT("%d  /  %d"),State->Leg+1,State->LegCount),W-145*S,50*S,1.32f,Amber);
    if(Cinematic)return;
    if(!Trapped&&!Hero->IsDown()&&!Hero->bGliding&&!Hero->Climb->IsClimbing())
    {
        const float X=W*.5f,Y=H*.5f;
        if(C->DotSize)
        {
            const FLinearColor Colour=C->DotColor==2?Sky:C->DotColor==1?Amber:White;
            const float R=C->DotSize*S;
            Canvas->K2_DrawPolygon(nullptr,FVector2D(X,Y),FVector2D(R+S),32,Ink);
            Canvas->K2_DrawPolygon(nullptr,FVector2D(X,Y),FVector2D(R),32,Colour);
        }
    }
    FString Prompt;
    const auto* Patient=Hero->Carry?nullptr:Hero->RescueTarget();
    const auto* Nearby=Hero->Carry?nullptr:Pack->Nearest();
    auto Slot=[&](uint8 Id){return FString::FromInt(1+(Id==3&&Hero->bGliding?Pack->Cells.Find(3):Pack->WorkingSlot(Id)))+TEXT("    ");};
    const auto* Move=Hero->GetCharacterMovement();
    if(HeldByResident)
    {
        const int Key=Danger->EscapeKey(Hero);
        const bool Free=Home->Escapes>=4;
        const FString Action=Free?FString(Tr(TEXT("Свободны"),TEXT("You're free"))):
            C->KeyText(Key<0?EKeys::A:Key>0?EKeys::D:EKeys::E)+
            (Key<0?Tr(TEXT("    Рывок влево"),TEXT("    Twist left")):Key>0?
            Tr(TEXT("    Рывок вправо"),TEXT("    Twist right")):Tr(TEXT("    Освободиться"),TEXT("    Break free")));
        const float X=W*.5f,Y=.79f*H;
        DrawRect(Ink,X-158*S,Y,316*S,93*S);
        Label(Tr(TEXT("В РУКЕ ЖИЛЬЦА"),TEXT("IN THE OWNER'S HAND")),X,Y+13*S,1.13f,Amber,true);
        Label(Action,X,Y+42*S,1.55f,White,true);
        for(int I=0;I<4;++I)DrawRect(I<Home->Escapes?Amber:Sky.CopyWithNewOpacity(.27f),X+(-158+80*I)*S,Y+89*S,76*S,4*S);
        return;
    }
    if(Hero->IsDown())
    {
        const bool Lost=Hero->IsDead();
        DrawRect(FLinearColor(.025f,.003f,.002f,Lost?.73f:.32f),0,0,W,H);
        Label(Lost?Tr(TEXT("Экспедиция прервана"),TEXT("Expedition interrupted")):Tr(TEXT("Без сознания"),TEXT("Unconscious")),W*.5f,H*.68f,2.f,White,true);
        const double Left=Hero->WakeAt-State->GetServerWorldTimeSeconds();
        Label(Lost?Tr(TEXT("Возвращение в убежище"),TEXT("Returning to shelter")):Hero->Carrier?
            Tr(TEXT("Вас несут на базу"),TEXT("Being carried to safety")):Left<=15?
            FString::Format(Tr(TEXT("Дождитесь помощи     /     {0}    Сдаться"),TEXT("Wait for help     /     {0}    Give up")),{C->KeyText(EKeys::R)}):
            Tr(TEXT("Позовите на помощь"),TEXT("Call for help")),W*.5f,H*.74f,1.23f,White,true);
        if(!Lost)DrawRect(Red,W*.5f-142*S,H*.80f,284*S*FMath::Clamp(float(Left/18.),0.f,1.f),4*S);
        return;
    }
    const float V=H-77*S;
    const auto Vital=[&](bool Health,float Y,float Level,FLinearColor Color)
    {
        const float Value=FMath::Clamp(Level/100.f,0.f,1.f);
        const float Ax=46*S;
        DrawRect(Dark,Ax,Y-14*S,207*S,28*S);
        Instinct::FPen Pen{*this,Canvas,Ax,Y,S};
        Pen.Dot(0,0,16,16,Ink);
        if(Health)Pen.Heart(Color);else Pen.Bolt(Color);
        const float Width=137*S;
        DrawRect(FLinearColor(.18f,.175f,.235f,1.f),Ax+23*S,Y-3*S,Width,6*S);
        if(Value>0)
        {
            DrawRect(Color,Ax+23*S,Y-3*S,Width*Value,6*S);
            DrawRect(White,Ax+22*S+Width*Value,Y-4*S,1.5f*S,8*S);
        }
        for(int I=1;I<4;++I)DrawRect(Ink,Ax+23*S+.25f*I*Width,Y-3*S,1.35f*S,6*S);
        Label(FString::FromInt(FMath::CeilToInt(Level)),Ax+182*S,Y-10*S,1.21f,White,true);
    };
    Vital(true,V-3*S,Hero->Health,Hero->Health<32?Red:FLinearColor(1.f,.25f,.15f));
    Vital(false,V+30*S,Hero->Stamina,Sky);
    if(Hero->Health<32)
    {
        const float Pulse=.12f+.07f*FMath::Sin(9.f*GetWorld()->GetTimeSeconds());
        for(int I=0;I<16;++I)
        {
            const FLinearColor Edge(.46f,.008f,.001f,Pulse*(1-I/16.f));
            for(float X:{5.f*I*S,W-5.f*(I+1)*S})DrawRect(Edge,X,0,5.f*S,H);
        }
    }
    if(Hero->bBalancing)Label(Tr(TEXT("Держите равновесие"),TEXT("Keep your balance")),32*S,H-123*S,1.21f,Amber);
    if(Hero->Climb->IsHanging())Prompt=C->KeyText(EKeys::SpaceBar)+Tr(TEXT("  Подтянуться     "),TEXT("  Pull up     "))+C->KeyText(EKeys::LeftControl)+Tr(TEXT("  Отпустить"),TEXT("  Drop"));
    else if(Hero->IsStunned())Prompt=Tr(TEXT("Потеря равновесия"),TEXT("Off balance"));
    else if(Hero->Casualty)Prompt=FString::Format(Tr(TEXT("{0}    Опустить товарища"),TEXT("{0}    Put teammate down")),{C->KeyText(EKeys::H)});
    else if(Hero->Climb->IsClimbing())return;
    else if(Console&&Here&&!Hero->Carry)
    {
        if(!State->Armed())
        {
            Banner(Code,W*.5f,H*.76f,1.56f,Amber,Ink);
            Prompt=Tr(TEXT("1   Ток        2   Чип        3   Оптика"),TEXT("1   Power        2   Chip        3   Lens"));
        }
        else if((State->ReadyBits&(1<<Hero->Seat))!=0)Prompt=Tr(TEXT("Нужен второй оператор у ящика"),TEXT("Waiting for a second operator at the bin"));
        else Prompt=FString::Format(Tr(TEXT("{0}    Запустить импульс"),TEXT("{0}    Fire the pulse")),{C->KeyText(EKeys::E)});
    }
    else if(Hero->bGliding)
    {
        Label(Slot(3)+Tr(TEXT("Сложить парашют"),TEXT("Fold parachute")),28*S,V-56*S,1.2f,White);
        return;
    }
    else if(Home&&Home->Help(Hero))Prompt=FString::Format(Tr(TEXT("{0}    Освободить друга"),TEXT("{0}    Pull teammate free")),{C->KeyText(EKeys::E)});
    else if(Danger && Danger->CanRescue(Hero))Prompt=FString::Format(Tr(TEXT("{0}    Освободить товарища"),TEXT("{0}    Rescue teammate")),{C->KeyText(EKeys::E)});
    else if(Locked&&(State->NearSurvey(P)||(Deliver&&State->AtCrate(P))))
    {
        if(State->Mission==6)Prompt=Tr(TEXT("Дождитесь хозяина"),TEXT("Wait for the owner"));
        if(State->Mission==7)Prompt=Tr(TEXT("Дождитесь уборки"),TEXT("Wait for cleaning"));
        if(State->Mission==8)Prompt=Tr(TEXT("Дождитесь включения вентилятора"),TEXT("Wait for the fan"));
        if(State->Mission==9)Prompt=Tr(TEXT("Дождитесь темноты"),TEXT("Wait for blackout"));
    }
    else if(State->NearBonus(P))
    {
        if(State->RunPlan.Optional==1)Prompt=Pack->bLight?C->KeyText(EKeys::E)+Tr(TEXT("    Калибровать маяк"),TEXT("    Calibrate beacon")):
            C->KeyText(EKeys::F)+Tr(TEXT("    Включить фонарь"),TEXT("    Turn on flashlight"));
        else if(State->RunPlan.Optional==2)Prompt=Hero->bIsCrouched?C->KeyText(EKeys::E)+Tr(TEXT("    Снять показания"),TEXT("    Read sensor")):
            C->KeyText(EKeys::LeftControl)+Tr(TEXT("    Присядьте у датчика"),TEXT("    Crouch by the sensor"));
        else Prompt=C->KeyText(EKeys::E)+Tr(TEXT("    Проверить связь"),TEXT("    Test radio"));
    }
    else if(State->Mission==11&&State->AtCrate(P))Prompt=State->CanFile()?C->KeyText(EKeys::E)+Tr(TEXT("    Сдать отчёт"),TEXT("    Check in")):Tr(TEXT("Соберите команду на базе"),TEXT("Regroup at the hideout"));
    else if(State->RescueCargo&&Patient==State->RescueCargo)Prompt=C->KeyText(EKeys::E)+Tr(TEXT("    Эвакуировать"),TEXT("    Evacuate"));
    else if(State->RunPlan.Card&&State->RunPlan.Main==ATinyState::KitchenChip&&State->KitchenSurvey()&&State->NearSurvey(P))
        Prompt=C->KeyText(EKeys::E)+TEXT("    ")+State->Task(C->bEnglish);
    else if(State->Mission==ATinyState::ReadMeter&&State->NearSurvey(P))
        Prompt=C->KeyText(EKeys::E)+Tr(TEXT("    Сверить маркировку   /   1,2 В"),TEXT("    Verify cell rating   /   1.2 V"));
    else if(State->KitchenSurvey()&&State->NearSurvey(P))
        Prompt=State->SurveyOpen()?C->KeyText(EKeys::E)+Tr(TEXT("    Снять показания"),TEXT("    Take reading")):
            Tr(TEXT("Снимите показания во время готовки"),TEXT("Take the reading while the resident cooks"));
    else if(State->Mission==9&&State->NearSurvey(P))Prompt=FString::Format(Tr(TEXT("{0}    Осмотреть место"),TEXT("{0}    Survey area")),{C->KeyText(EKeys::E)});
    else if(State->NearSurvey(P))Prompt=FString::Format(Tr(TEXT("{0}    Исследовать высоту"),TEXT("{0}    Survey high ground")),{C->KeyText(EKeys::E)});
    else if(Nuts&&Deliver&&State->AtCrate(P))Prompt=FString::Format(Tr(TEXT("{0}    Сдать гайку"),TEXT("{0}    Deliver nut")),{C->KeyText(EKeys::E)});
    else if(State->Mission==4&&Deliver&&State->AtCrate(P)&&Danger&&Danger->Phase!=EDisasterPhase::Cleaning)
        Prompt=Tr(TEXT("Дождитесь начала уборки"),TEXT("Wait for cleaning to start"));
    else if(Hero->Carry&&Hero->Carry->Assistant==Hero)Prompt=FString::Format(Tr(TEXT("{0}    Отпустить груз"),TEXT("{0}    Release load")),{C->KeyText(EKeys::G)});
    else if(Deliver&&State->AtCrate(P))Prompt=FString(FString::Format(Tr(TEXT("{0}    Сдать компонент    ·    "),TEXT("{0}    Deliver    ·    ")),{C->KeyText(EKeys::E)}))+Prop(Hero->Carry);
    else if(Patient)Prompt=Patient->IsDown()?FString::Format(Tr(TEXT("{0}    Реанимировать      {1}    Нести"),TEXT("{0}    Revive      {1}    Carry")),{C->KeyText(EKeys::E),C->KeyText(EKeys::H)}):FString::Format(Tr(TEXT("{0}    Помочь товарищу"),TEXT("{0}    Help teammate")),{C->KeyText(EKeys::E)});
    else if(!Hero->Carry&&Pack->Freight())Prompt=FString::Format(Tr(TEXT("{0}    Помочь нести"),TEXT("{0}    Share load")),{C->KeyText(EKeys::E)});
    else if(Nearby)
    {
        const auto& Spec=Pack->Spec(Nearby->Kind);
        Prompt=FString(Pack->Fits(Nearby->Kind)?FString::Format(Tr(TEXT("{0}    В рюкзак    ·    "),TEXT("{0}    Pack    ·    ")),{C->KeyText(EKeys::E)}):Tr(TEXT("Нет места    ·    "),TEXT("Pack full    ·    ")))+Tr(Spec.Ru,Spec.En);
    }
    else if(Hero->Carry&&Hero->Carry->IsHeavy())
        Prompt=Hero->Carry->Assistant?FString::Format(Tr(TEXT("Несите вместе    ·    {0}    Отпустить"),TEXT("Shared load    ·    {0}    Release")),{C->KeyText(EKeys::G)}):FString::Format(Tr(TEXT("Тяжёлый груз    ·    {0}    Положить"),TEXT("Heavy load    ·    {0}    Drop")),{C->KeyText(EKeys::G)});
    else if(Move->IsFalling()&&Hero->CanDeployGlider())Prompt=Slot(3)+(Hero->bGliding?Tr(TEXT("Сложить купол"),TEXT("Fold canopy")):Tr(TEXT("Раскрыть парашют"),TEXT("Deploy parachute")));
    else if(Hero->Climb->CanClimb())Prompt=C->KeyText(EKeys::W)+TEXT(" / ")+C->KeyText(EKeys::V)+Tr(TEXT("  Вверх     "),TEXT("  Up     "))+C->KeyText(EKeys::S)+Tr(TEXT("  Вниз"),TEXT("  Down"));
    else if(Hero->Carry)Prompt=FString::Format(Tr(TEXT("{0}  Положить    ·    Зажать {1}  Бросить"),TEXT("{0}  Place    ·    Hold {1}  Throw")),{C->KeyText(EKeys::E),C->KeyText(EKeys::G)});
    else if(const FString Action=Danger&&Danger->Kitchen?Danger->Kitchen->Prompt(Hero,C->bEnglish):FString();!Action.IsEmpty())
        Prompt=C->KeyText(EKeys::E)+TEXT("    ")+Action;
    else if(const auto* Item=Hero->Target())
        Prompt=FString(FString::Format(Tr(TEXT("{0}    Подобрать    ·    "),TEXT("{0}    Pick up    ·    ")),{C->KeyText(EKeys::E)}))+Prop(Item)+(Item->MissionPart?Tr(TEXT("   /   Компонент"),TEXT("   /   Mission part")):TEXT(""));
    if(AtBase&&Prompt.IsEmpty())Prompt=C->KeyText(EKeys::Q)+TEXT("    ")+Hideout::StationName(C->ClosestStation(),C->bEnglish);
    if(Prompt.IsEmpty()&&Pack->Has(5)&&Hero->Climb->CanUseLine(true))
        Prompt=Slot(5)+Tr(TEXT("Спуститься"),TEXT("Rappel"));
    if(!Prompt.IsEmpty()&&(!Guide||Console))Banner(Prompt,W*.5f,H*.5f+38*S,1.19f,White,Dark);
    if(Hero->bIsCrouched)Label(Tr(TEXT("Вприсядку"),TEXT("Crouched")),26*S,H-128*S,1.08f,White);
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(*It==Hero||!It->GetPlayerState()||!C->LineOfSightTo(*It))continue;
        FVector2D ScreenPt;
        if(C->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,134),ScreenPt,true))
        {
            static const TCHAR* Names[]={TEXT("Mark"),TEXT("Lena"),TEXT("Ilya"),TEXT("Asya")};
            Label(C->bEnglish&&It->Seat<4?FString(Names[It->Seat]):It->GetPlayerState()->GetPlayerName(),ScreenPt.X,ScreenPt.Y-24*S,1.42f,White,true);
            DrawLine(ScreenPt.X-4*S,ScreenPt.Y+4*S,ScreenPt.X,ScreenPt.Y+8*S,White,S*2);
            DrawLine(ScreenPt.X+4*S,ScreenPt.Y+4*S,ScreenPt.X,ScreenPt.Y+8*S,White,S*2);
        }
    }
}
