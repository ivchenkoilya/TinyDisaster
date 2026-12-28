#include "TinyController.h"
#include "HouseLife.h"
#include "FieldPack.h"
#include "TinyVoice.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TinyCharacter.h"
#include "TinyMenu.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "TinyClimb.h"
#include "DisasterManager.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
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
    FString ProfileSlot()
    {
#if !UE_BUILD_SHIPPING
        const TCHAR* Cmd=FCommandLine::Get();
        if(FParse::Param(Cmd,TEXT("TDRoutine"))||FParse::Param(Cmd,TEXT("TDHouse"))||FParse::Param(Cmd,TEXT("TDSurvivorCheck"))||FParse::Param(Cmd,TEXT("TDTeamGear"))||FParse::Param(Cmd,TEXT("TDGear"))||
           FParse::Param(Cmd,TEXT("TDChaos"))||FParse::Param(Cmd,TEXT("TDLan"))||
           FParse::Param(Cmd,TEXT("TDNetTest"))||FParse::Param(Cmd,TEXT("TDShowcase"))||
           FParse::Param(Cmd,TEXT("TDShots"))||FParse::Param(Cmd,TEXT("TDPerf"))||
           FParse::Param(Cmd,TEXT("TDVacuum"))||FParse::Param(Cmd,TEXT("TDFooting"))||FParse::Param(Cmd,TEXT("TDSmoke")))
            return FString::Printf(TEXT("TD_Test_%u"),FPlatformProcess::GetCurrentProcessId());
#endif
        return TEXT("TinyExplorer_01");
    }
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
    Bind(EKeys::I,&ATinyController::Inventory);
    Bind(EKeys::B,&ATinyController::Inventory);
    Bind(EKeys::One,&ATinyController::Slot1);
    Bind(EKeys::Two,&ATinyController::Slot2);
    Bind(EKeys::Three,&ATinyController::Slot3);
    Bind(EKeys::Four,&ATinyController::Slot4);
    Bind(EKeys::Five,&ATinyController::Slot5);
    Bind(EKeys::Six,&ATinyController::Slot6);
    Bind(EKeys::LeftMouseButton,&ATinyController::CursorDown);
    Bind(EKeys::LeftMouseButton,&ATinyController::CursorUp,IE_Released);
    Bind(EKeys::Left,&ATinyController::Left);
    Bind(EKeys::Right,&ATinyController::Right);
    Bind(EKeys::Up,&ATinyController::Vertical);
    Bind(EKeys::Down,&ATinyController::Vertical);
    Bind(EKeys::Enter,&ATinyController::UseSelection);
    Bind(EKeys::X,&ATinyController::DropSelection);
    Bind(EKeys::F,&ATinyController::PassSelection);
    InputComponent->BindAction(TEXT("Menu"),IE_Pressed,this,&ATinyController::Escape).bExecuteWhenPaused=true;
}
void ATinyController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    GEngine->OnNetworkFailure().AddUObject(this,&ATinyController::NetworkFailure);
    // Warm short cues while the loading screen is still up. Ownership is
    // scoped to the local session so map changes and GC remain safe.
    for(const TCHAR* Clip:{TEXT("Click"),TEXT("Climb"),TEXT("Confirm"),TEXT("Impact"),TEXT("Jump"),TEXT("Land"),
        TEXT("Pickup"),TEXT("Room"),TEXT("StepRug1"),TEXT("StepRug2"),TEXT("StepWood1"),TEXT("StepWood2"),
        TEXT("Vacuum"),TEXT("VacuumAlert"),TEXT("VacuumCatch"),TEXT("Grapnel"),TEXT("Tension"),TEXT("Canopy"),
        TEXT("SwitchOn"),TEXT("Bandage"),TEXT("Satchel"),TEXT("Coil"),TEXT("Tumble"),TEXT("HouseStep1"),TEXT("HouseStep2"),TEXT("DoorOpen"),
        TEXT("HouseCloth"),TEXT("SeatCreak"),TEXT("CatCall"),TEXT("HouseFall"),TEXT("HouseRumble"),
        TEXT("FanLoop"),TEXT("CatPurr")})
        if(auto* S=TinyAudio::Find(Clip))SoundBank.Add(S);
    UE_LOG(LogTemp,Display,TEXT("TD sound bank %d/33"),SoundBank.Num());
    if(UGameplayStatics::DoesSaveGameExist(ProfileSlot(),0))
    {
        Profile=Cast<UExpeditionProfile>(UGameplayStatics::LoadGameFromSlot(ProfileSlot(),0));
        bSaveError=!Profile;
    }
    if(!Profile)Profile=NewObject<UExpeditionProfile>(this);
    GConfig->GetFloat(Prefs,TEXT("ViewAngle"),FOV,GGameUserSettingsIni);
    GConfig->GetFloat(Prefs,TEXT("MouseSensitivity"),Sensitivity,GGameUserSettingsIni);
    Sensitivity=FMath::Clamp(Sensitivity,.013f,.13f);
    GConfig->GetFloat(Prefs,TEXT("Volume"),MasterVolume,GGameUserSettingsIni);
    MasterVolume=FMath::Clamp(MasterVolume,0.f,1.f);
    FOV=FMath::Clamp(FOV,70.f,110.f);
    GConfig->GetInt(Prefs,TEXT("Quality"),QualityLevel,GGameUserSettingsIni);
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
void ATinyController::ClientStore_Implementation(const TArray<uint8>& Items)
{
    if(!Profile||Items.Num()!=UFieldPack::Slots)return;
    auto& Stored=GetNetMode()==NM_Standalone?Profile->Loadout:Profile->NetworkOrder;
    if(Stored==Items)return;
    Stored=Items;
    // Mission cargo belongs only to this expedition.
    for(auto& Id:Stored)if(Id==7)Id=0;
    if(!bSaveError)bSaveError=!UGameplayStatics::SaveGameToSlot(Profile,ProfileSlot(),0);
}
void ATinyController::ClientReward_Implementation(int32 Seconds)
{
    if(!Profile)return;
    Profile->Crumbs+=ATinyState::CrumbReward;
    Profile->Scrap+=ATinyState::ScrapReward;
    Profile->Experience+=ATinyState::XPReward;
    ++Profile->Completed;
    if(!Profile->BestSeconds||Seconds<Profile->BestSeconds)Profile->BestSeconds=Seconds;
    if(!bSaveError)bSaveError=!UGameplayStatics::SaveGameToSlot(Profile,ProfileSlot(),0);
    UE_LOG(LogTemp,Display,TEXT("TD reward completions=%d saved=%d"),Profile->Completed,int(!bSaveError));
#if !UE_BUILD_SHIPPING
    if(ProfileSlot().StartsWith(TEXT("TD_Test_")))
    {
        const auto* Stored=Cast<UExpeditionProfile>(UGameplayStatics::LoadGameFromSlot(ProfileSlot(),0));
        const bool Match=Stored&&Stored->Completed==Profile->Completed&&Stored->Crumbs==Profile->Crumbs
            &&Stored->Experience==Profile->Experience&&Stored->Scrap==Profile->Scrap&&Stored->BestSeconds==Profile->BestSeconds;
        UE_LOG(LogTemp,Display,TEXT("TD isolated profile reload=%d"),int(Match));
        if(Match)UGameplayStatics::DeleteGameInSlot(ProfileSlot(),0);
    }
#endif
}
void ATinyController::NetworkFailure(UWorld* World,UNetDriver*,ENetworkFailure::Type,const FString& Error)
{
    if(World && World!=GetWorld())return;
    Notice=Error.Contains(TEXT("Room full")) ? L(TEXT("В комнате уже четыре игрока"),TEXT("Room full. All four places are taken.")) : L(TEXT("Связь потеряна. Проверьте адрес и доступность комнаты."),TEXT("Connection lost. Check the address and try again."));
    if(Error.Contains(TEXT("Expedition finished")))
        Notice=L(TEXT("Экспедиция завершена. Дождитесь нового раунда."),TEXT("Expedition finished. Join when the next round starts."));
    LastError=Notice;
}
void ATinyController::ShowScreen(int32 Index)
{
    if(Index!=0)
    {
        if(auto* Hero=Cast<ATinyCharacter>(GetPawn())){Hero->Sprint(false); Hero->StopJumping();Hero->UnCrouch();}
    }
    if(Menu){Menu->RemoveFromParent();Menu=nullptr;}
    Screen=Index;
    if(GetNetMode()==NM_Standalone)SetPause(Index==2||Index==4);
    bShowMouseCursor=Index!=0;
    if(Index==4)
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
void ATinyController::Host(){UGameplayStatics::OpenLevel(this,RoomPackage,true,FString::Printf(TEXT("listen?Room?Mission=%d"),SelectedMission));}
void ATinyController::ReturnToMenu()
{
    if(GetNetMode()==NM_Standalone)SetPause(false);
    UGameplayStatics::OpenLevel(this,RoomPackage,true);
}
void ATinyController::Join(const FString& Address)
{
    FString Ip=Address;
    if(Ip.Equals(TEXT("localhost"),ESearchCase::IgnoreCase))Ip=TEXT("127.0.0.1");
    if(Ip.EndsWith(TEXT(":7777")))Ip.LeftChopInline(5);
    TArray<FString> Digits;
    Ip.ParseIntoArray(Digits,TEXT("."),false);
    bool Valid=Digits.Num()==4;
    for(const auto& D:Digits)
        Valid &= D.Len()>0 && D.Len()<=3 && D.IsNumeric() && FCString::Atoi(*D)>=0 && FCString::Atoi(*D)<=255 &&
            !D.Contains(TEXT("-")) && !D.Contains(TEXT("+"));
    if(!Valid){Notice=L(TEXT("Введите IPv4, например 192.168.1.15"),TEXT("Enter an IPv4 address, e.g. 192.168.1.15"));return;}
    Notice=L(TEXT("Подключение…"),TEXT("Connecting…"));
    ClientTravel(Ip+TEXT(":7777"),TRAVEL_Absolute);
}
void ATinyController::Escape()
{
    if(Menu&&Menu->BackToMain())return;
    if(Screen==2||Screen==4)ResumePlay();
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
    if(!IsLocalController())return;
    if(auto* State=GetWorld()->GetGameState<ATinyState>())
    {
        if(auto* Hero=Cast<ATinyCharacter>(GetPawn()); Hero&&Profile&&Screen!=1)
        {
            if(Initialized.Get()!=Hero)
            {
                Initialized=Hero;
                if(GetNetMode()==NM_Standalone)
                {
                    Hero->Pack->Restore(Profile->Loadout);
                    // Reissue lost traversal tools at the workbench on a new solo session.
                    for(uint8 Id:{1,2,3,5})if(!Hero->Pack->Has(Id))
                        AFieldDrop::Place(GetWorld(),Id,FVector(-3160+Id*130,-5350,160));
                }
                else if(Profile->NetworkOrder.Num()==6)Hero->Pack->ServerOrder(Profile->NetworkOrder);
            }
            if(Screen==4&&(Hero->IsDown()||State->DeliveredMask==7))ResumePlay();
        }
        if(State->bLobby && Screen!=3)ShowScreen(3);
        if(!State->bLobby && Screen==3)ShowScreen(0);
        if(PreviousMask>=0 && State->DeliveredMask>PreviousMask)
            UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Confirm")),.7f);
        PreviousMask=State->DeliveredMask;
    }
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDHouse"))||FParse::Param(FCommandLine::Get(),TEXT("TDRoutine"))){CheckHouse(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDSurvivorCheck"))){CheckSurvival(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDTeamGear"))){CheckTeamGear(Dt);return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("TDGear"))){CheckGear(Dt);return;}
    static const bool bChaosTest=FParse::Param(FCommandLine::Get(),TEXT("TDChaos"));
    static const bool bVacTest=FParse::Param(FCommandLine::Get(),TEXT("TDVacuum"));
    static const bool bNetworkTest=FParse::Param(FCommandLine::Get(),TEXT("TDNetTest"));
    if(bNetworkTest){CheckNetwork(Dt);return;}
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
    if(C->Screen==4){DrawPack(C,Hero);return;}
    if(C->Screen!=0)return;
    auto Tr=[C](const TCHAR* Ru,const TCHAR* En){return C->bEnglish?En:Ru;};
    auto Prop=[C](const ATinyItem* Part)->FString
    {
        if(!C->bEnglish)return Part->Label;
        static const TMap<FString,FString> Names={
            {TEXT("Chip"),TEXT("Microchip")},{TEXT("Gear"),TEXT("Gear")},{TEXT("Battery"),TEXT("AA battery")},
            {TEXT("Clip"),TEXT("Paper clip")},{TEXT("Coin"),TEXT("Coin")},{TEXT("BottleCap"),TEXT("Bottle cap")},
            {TEXT("Button"),TEXT("Button")},{TEXT("Pencil"),TEXT("Pencil")},{TEXT("Dice"),TEXT("Die")},
            {TEXT("Eraser"),TEXT("Eraser")},{TEXT("Spool"),TEXT("Thread spool")},{TEXT("Nut"),TEXT("Hex nut")},
            {TEXT("Marble"),TEXT("Glass marble")},{TEXT("Cork"),TEXT("Cork")}
        };
        if(const FString* Name=Names.Find(Part->Model))return *Name;
        return Part->Model;
    };
    float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Clamp(H/1000.f,.65f,2.f);
    const FLinearColor White(.95f,.94f,.88f),Dark(.009f,.012f,.014f,.68f),Amber(1.f,.66f,.23f);
    auto Label=[&](const FString& Str,float X,float Y,float Size,FLinearColor Color,bool Center=false)
    {
        float TW,TH;
        UFont* Font=GEngine->GetMediumFont();
        GetTextSize(Str,TW,TH,Font,Size*S);
        float L=Center?X-TW*.5f:X;
        DrawText(Str,FLinearColor(0,0,0,.72f*Color.A),L+1,Y+2,Font,Size*S);
        DrawText(Str,Color,L,Y,Font,Size*S);
    };
    const auto P=Hero->GetActorLocation();
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State)return;
    const auto* Danger=ADisasterManager::Find(GetWorld());
    const auto* Home=Danger?Danger->Life.Get():nullptr;
    const bool Paw=Home&&Home->Pinned==Hero;
    const bool Trapped=Paw||(Danger&&Danger->IsTrapped(Hero));
    const bool Nuts=State->Mission==3||State->Mission==7;
    const bool Locked=Home&&!Home->Window(State->Mission);
    const bool Complete=State->DeliveredMask==7;
    const bool AtBase=State->AtBase(P);
    const bool Deliver=(Hero->Carry&&Hero->Carry->MissionPart)||(Nuts&&Hero->Pack->Has(7));
    const auto* Pack=Hero->Pack.Get();
    const FString MissionTitle=State->Title(State->Mission,C->bEnglish);
    const bool Guide=C->IsInputKeyDown(EKeys::Tab)||C->bPreviewGuide;
    const FLinearColor Red(1,.26f,.13f),Sage(.53f,.87f,.65f),Ink(.009f,.012f,.014f,.89f);
    S=FMath::Min(S,W/1080.f);
    auto Clock=[](int32 Seconds){return FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60);};
    auto Banner=[&](const FString& Caption,float X,float Y,float Size,FLinearColor Color,FLinearColor Fill)
    {
        float TW,TH;
        GetTextSize(Caption,TW,TH,GEngine->GetMediumFont(),Size*S);
        DrawRect(Fill,X-TW*.5f-18*S,Y-10*S,TW+36*S,TH+20*S);
        Label(Caption,X,Y,Size,Color,true);
    };
    UTinyVoice::DrawPreview(this,C,Hero,W,H,S);
    if(Complete&&!Trapped)
    {
        const float Mid=W*.5f,Top=H*.5f-182*S;
        DrawRect(Ink,Mid-312*S,Top,624*S,364*S);
        DrawRect(Amber,Mid-312*S,Top,624*S,3*S);
        Label(Tr(TEXT("ЭКСПЕДИЦИЯ ЗАВЕРШЕНА"),TEXT("EXPEDITION COMPLETE")),Mid,Top+31*S,1.25f,Amber,true);
        Label(MissionTitle,Mid,Top+65*S,2.55f,White,true);
        Label(FString(Tr(TEXT("Время экспедиции    "),TEXT("Expedition time    ")))+Clock(State->FinishSeconds),Mid,Top+121*S,1.23f,White,true);
        DrawLine(Mid-256*S,Top+166*S,Mid+256*S,Top+166*S,FLinearColor(1,1,1,.18f),S);
        const int32 Awards[3]={ATinyState::CrumbReward,ATinyState::ScrapReward,ATinyState::XPReward};
        const TCHAR* Currency[3]={TEXT("CRUMBS"),TEXT("SCRAP"),TEXT("XP")};
        for(int I=0;I<3;++I)
        {
            float X=Mid+168*S*(I-1);
            Label(FString::Printf(TEXT("+%d"),Awards[I]),X,Top+181*S,2.1f,Amber,true);
            Label(Currency[I],X,Top+221*S,1.09f,White,true);
        }
        if(C->bSaveError)Label(Tr(TEXT("Не удалось сохранить профиль"),TEXT("Could not save your profile")),Mid,Top+257*S,1.16f,Red,true);
        else if(C->Profile)Label((C->bEnglish?FString::Printf(TEXT("Expeditions    %d      •      Best time    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds)):FString::Printf(TEXT("Пройдено экспедиций    %d      •      Рекорд    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds))),Mid,Top+257*S,1.16f,Sage,true);
        Label(C->IsRoomHost()?Tr(TEXT("R    Новая экспедиция         Esc    Меню"),TEXT("R    New expedition         Esc    Menu")):Tr(TEXT("Ждём решения ведущего"),TEXT("Waiting for the host")),Mid,Top+307*S,1.38f,White,true);
        return;
    }
    const double Elapsed=State->GetServerWorldTimeSeconds()-State->StartedAt;
    if(AtBase&&!Guide&&Elapsed>=0.&&Elapsed<7.&&!Deliver)
    {
        const float Fade=FMath::Clamp(float(Elapsed*3),0.f,1.f)*FMath::Clamp(float(7.-Elapsed),0.f,1.f);
        const float X=(34.f-18.f*(1-Fade))*S,Y=H-245*S;
        DrawRect(FLinearColor(.008f,.012f,.014f,.76f*Fade),X,Y,413*S,106*S);
        DrawRect(FLinearColor(1,.58f,.12f,Fade),X,Y,3*S,106*S);
        Label(MissionTitle,X+21*S,Y+15*S,1.76f,FLinearColor(1,.72f,.34f,Fade));
        Label(State->Task(C->bEnglish),X+21*S,Y+59*S,1.12f,FLinearColor(1,1,1,Fade));
    }
    const uint8 Mask=State->DeliveredMask;
    const int Count=State->Progress(),Required=State->Required();
    float Right=W-24*S;
    FString Objective=State->Task(C->bEnglish);
    if(Required>1)Objective+=FString::Printf(TEXT("  %d/%d"),Count,Required);
    float Width,Height;
    GetTextSize(Objective,Width,Height,GEngine->GetMediumFont(),1.54f*S);
    Width+=38*S;
    DrawRect(Dark,Right-Width,22*S,Width,49*S);
    Label(Objective,Right-Width+19*S,32*S,1.54f,White);
    for(int I=0;I<Required;++I)DrawRect(I<Count?Amber:FLinearColor(1,1,1,.25f),Right-Width+Width*I/Required,70*S,Width/Required-2*S,3*S);
    Label(Tr(TEXT("TAB    Задание"),TEXT("TAB    Mission")),Right-119*S,85*S,1.12f,White);
    if(AtBase)
    {
        DrawRect(Dark,24*S,22*S,274*S,49*S);
        DrawLine(42*S,47*S,54*S,35*S,White,3*S);
        DrawLine(54*S,35*S,66*S,47*S,White,3*S);
        DrawRect(White,46*S,46*S,16*S,11*S);
        DrawRect(Ink,52*S,50*S,4*S,7*S);
        Label(Tr(TEXT("Безопасная зона"),TEXT("Safe zone")),80*S,32*S,1.36f,White);
    }
    else Label(TEXT("TINY DISASTER    /    0.3.0"),24*S,22*S,1.02f,White);
    if(Danger && Danger->Phase==EDisasterPhase::Warning)
    {
        const float X=W*.5f,Y=57*S;
        for(int I=-64;I<64;++I)
            DrawRect(FLinearColor(.71f,.018f,.012f,FMath::Min(1.f,(64-FMath::Abs(I))/29.f)*.84f),X+I*4.6f*S,Y,4.6f*S+.5f,56*S);
        const float T=X-190*S;
        DrawLine(T,Y+12*S,T-17*S,Y+42*S,White,2*S);
        DrawLine(T,Y+12*S,T+17*S,Y+42*S,White,2*S);
        DrawLine(T-17*S,Y+42*S,T+17*S,Y+42*S,White,2*S);
        Label(TEXT("!"),T,Y+19*S,1.13f,White,true);
        Label(Tr(TEXT("Робот-пылесос активирован"),TEXT("Robot vacuum activated")),X+22*S,Y+10*S,1.71f,White,true);
    }
    else if(Danger && Danger->Phase==EDisasterPhase::Cleaning)
    {
        const bool Near=FVector::DistSquared(Danger->GetActorLocation(),P)<FMath::Square(2800.);
        Banner(FString(Tr(TEXT("Идёт уборка    "),TEXT("Cleaning    ")))+Clock(FMath::CeilToInt(Danger->Remaining())),W*.5f,37*S,1.26f,Near?Red:Amber,Dark);
    }
    else if(Danger && Danger->Phase==EDisasterPhase::Returning)
        Banner(Tr(TEXT("Пылесос едет на зарядку"),TEXT("Vacuum returning to dock")),W*.5f,37*S,1.1f,White,Dark);

    if(Home)
    {
        bool Urgent=false;
        const FString Hint=Home->Warning(P,C->bEnglish,Urgent);
        const bool Vacuum=Danger->Phase!=EDisasterPhase::Docked;
        if(!Hint.IsEmpty()&&!Paw)
            Banner(Hint,W*.5f,Vacuum?117*S:35*S,1.19f,Urgent?Red:Amber,Dark);
    }

    auto Waypoint=[&](FVector Goal,const FString& Name,bool Caption,bool Track)
    {
        FVector2D XY;
        const bool Visible=C->ProjectWorldLocationToScreen(Goal,XY,true) && XY.X>92*S && XY.X<W-92*S && XY.Y>145*S && XY.Y<H-124*S;
        if(!Visible)
        {
            if(!Track)return;
            const auto Relative=C->GetControlRotation().UnrotateVector(Goal-P);
            const float Side=Relative.Y<0?-1.f:1.f;
            XY=FVector2D(W*.5f+(W*.5f-104*S)*Side,H*.46f);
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
    if(Deliver&&!State->AtCrate(P))Waypoint(State->Crate()+FVector(0,0,85),Tr(TEXT("Контейнер"),TEXT("Parts bin")),true,true);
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
            if(!It->Holder && (Guide||To.SizeSquared()<FMath::Square(6600.)))
                Waypoint(It->GetActorLocation()+FVector(0,0,91),Parts[(State->Mission==5||State->Mission==8)?1:I],Guide||To.SizeSquared()<FMath::Square(930.),Guide&&State->Required()==1);
        }
        if(Guide&&State->Mission)
        {
            const TCHAR* TipsRu[]={TEXT(""),TEXT("Помогите второму игроку клавишей E."),TEXT("У края мебели примените крюк-кошку."),TEXT("Соберите три гайки. Сдавайте по одной."),TEXT("Сдайте груз, пока робот пылесосит."),TEXT("Крадитесь или бросьте вещь на G."),TEXT("Успейте сдать груз до ухода хозяина."),TEXT("Сдайте две гайки, пока робот работает."),TEXT("Присядьте у потока. Несите чип на базу."),TEXT("Найдите метку. В темноте нажмите E.")};
            const TCHAR* TipsEn[]={TEXT(""),TEXT("Press E to help a teammate carry."),TEXT("Use your hook at the edge of furniture."),TEXT("Find three nuts. Deliver one at a time."),TEXT("Deliver while the vacuum is running."),TEXT("Sneak or hold G to throw a decoy."),TEXT("Deliver before the owner leaves."),TEXT("Bring two nuts while the robot cleans."),TEXT("Crouch in gusts. Bring the chip home."),TEXT("Reach the marker. Press E in the dark.")};
            DrawRect(Ink,24*S,118*S,434*S,150*S);
            DrawRect(Amber,24*S,118*S,4*S,150*S);
            Label(MissionTitle,48*S,139*S,1.71f,White);
            Label(Tr(TipsRu[State->Mission],TipsEn[State->Mission]),48*S,187*S,1.13f,White);
            Label(Tr(TEXT("I    Рюкзак      1–6    Снаряжение"),TEXT("I    Backpack      1–6    Equipment")),48*S,222*S,1.1f,Amber);
        }
        if(Guide&&!State->Mission)
        {
            DrawRect(Ink,24*S,118*S,395*S,319*S);
            DrawRect(Amber,24*S,118*S,4*S,319*S);
            Label(MissionTitle,48*S,139*S,1.81f,White);
            Label(Tr(TEXT("Отнесите детали в ящик под диваном"),TEXT("Bring the parts to the bin under the sofa")),48*S,183*S,1.06f,White);
            for(int I=0;I<3;++I)
            {
                bool Done=(Mask&(1<<I))!=0;
                Label(Parts[I],48*S,(228+35*I)*S,1.19f,Done?Sage:White);
                Label(Done?FString(Tr(TEXT("в ящике"),TEXT("delivered"))):Hint[I],223*S,(228+35*I)*S,1.13f,Done?Sage:Amber);
            }
            if(C->Profile)
            {
                const auto* Player=C->Profile.Get();
                Label(FString::Printf(TEXT("%d CRUMBS     %d SCRAP     %d XP"),Player->Crumbs,Player->Scrap,Player->Experience),48*S,349*S,1.09f,Amber);
                Label(C->bSaveError?FString(Tr(TEXT("Ошибка сохранения"),TEXT("Save failed"))):(C->bEnglish?FString::Printf(TEXT("Expeditions   %d      Best   %s"),Player->Completed,*Clock(Player->BestSeconds)):FString::Printf(TEXT("Экспедиции   %d      Рекорд   %s"),Player->Completed,*Clock(Player->BestSeconds))),48*S,389*S,1.07f,White);
            }
        }
    }
    Canvas->K2_DrawPolygon(nullptr,FVector2D(W*.5,H*.5),FVector2D(4.1*S),28,FLinearColor(0,0,0,.36f));
    Canvas->K2_DrawPolygon(nullptr,FVector2D(W*.5,H*.5),FVector2D(3.1*S),28,FLinearColor::White);
    FString Prompt;
    const auto* Patient=Hero->Carry?nullptr:Hero->RescueTarget();
    const auto* Nearby=Hero->Carry?nullptr:Pack->Nearest();
    auto Slot=[&](uint8 Id){return FString::FromInt(1+Pack->Cells.Find(Id))+TEXT("    ");};
    const auto* Move=Hero->GetCharacterMovement();
    auto Meter=[&](float Y,float Value,const TCHAR* Name,FLinearColor Fill)
    {
        DrawRect(Dark,26*S,H-Y*S,255*S,33*S);
        Label(Name,35*S,H-(Y-6)*S,1.01f,White);
        DrawRect(FLinearColor(1,1,1,.21f),154*S,H-(Y-12)*S,114*S,8*S);
        DrawRect(Fill,154*S,H-(Y-12)*S,1.14f*S*FMath::Clamp(Value,0.f,100.f),8*S);
    };
    Meter(97,Hero->Health,Tr(TEXT("Здоровье"),TEXT("Health")),Hero->Health<32?Red:Sage);
    Meter(61,Hero->Stamina,Tr(TEXT("Выносливость"),TEXT("Stamina")),White);
    Label(Tr(TEXT("I    Рюкзак"),TEXT("I    Backpack")),W-162*S,H-58*S,1.22f,White);
    if(Hero->bGliding)Label(Tr(TEXT("Парашют"),TEXT("Parachute")),32*S,142*S,1.33f,Amber);
    else if(Hero->bBalancing)Label(Tr(TEXT("Держите равновесие"),TEXT("Keep your balance")),32*S,142*S,1.33f,Amber);
    if(Trapped)
    {
        Banner(Paw?Tr(TEXT("Под лапой   ·   Нажимайте E"),TEXT("Pinned   ·   Tap E")):Tr(TEXT("Нажимайте   E   чтобы выбраться"),TEXT("Tap   E   repeatedly to escape")),W*.5f,H*.5f+43*S,1.42f,White,FLinearColor(.5f,.025f,.01f,.9f));
        DrawRect(Ink,W*.5f-200*S,H*.5f+83*S,400*S,8*S);
        DrawRect(Amber,W*.5f-200*S,H*.5f+83*S,400*S*(Paw?Home->Escapes/4.f:Danger->EscapeProgress(Hero)),8*S);
    }
    else if(Hero->IsDown())
    {
        const int32 Left=FMath::CeilToInt(Hero->WakeAt-State->GetServerWorldTimeSeconds());
        Prompt=Hero->Carrier?Tr(TEXT("Вас несут на базу"),TEXT("Being carried to safety")):Tr(TEXT("Без сознания"),TEXT("Unconscious"));
        Prompt+=FString::Printf(TEXT("   ·   %d"),FMath::Max(0,Left));
        if(Left<=15)Prompt+=Tr(TEXT("    R    Возродиться"),TEXT("    R    Respawn"));
    }
    else if(Hero->IsStunned())Prompt=Tr(TEXT("Потеря равновесия"),TEXT("Off balance"));
    else if(Hero->Casualty)Prompt=Tr(TEXT("H    Опустить товарища"),TEXT("H    Put teammate down"));
    else if(Hero->Climb->IsOnLine())Prompt=Tr(TEXT("На верёвке"),TEXT("On the rope"));
    else if(Hero->Climb->IsClimbing())Prompt=Hero->Climb->IsMantling()?TEXT(""):Tr(TEXT("На лестнице"),TEXT("Climbing"));
    else if(Home&&Home->Help(Hero))Prompt=Tr(TEXT("E    Вытащить из-под лапы"),TEXT("E    Pull teammate free"));
    else if(Danger && Danger->CanRescue(Hero))Prompt=Tr(TEXT("E    Освободить товарища"),TEXT("E    Rescue teammate"));
    else if(Locked&&(State->NearSurvey(P)||(Deliver&&State->AtCrate(P))))
    {
        if(State->Mission==6)Prompt=Tr(TEXT("Дождитесь хозяина"),TEXT("Wait for the owner"));
        if(State->Mission==7)Prompt=Tr(TEXT("Дождитесь уборки"),TEXT("Wait for cleaning"));
        if(State->Mission==8)Prompt=Tr(TEXT("Дождитесь включения вентилятора"),TEXT("Wait for the fan"));
        if(State->Mission==9)Prompt=Tr(TEXT("Дождитесь темноты"),TEXT("Wait for blackout"));
    }
    else if(State->Mission==9&&State->NearSurvey(P))Prompt=Tr(TEXT("E    Осмотреть место"),TEXT("E    Survey area"));
    else if(State->NearSurvey(P))Prompt=Tr(TEXT("E    Исследовать высоту"),TEXT("E    Survey high ground"));
    else if(Nuts&&Deliver&&State->AtCrate(P))Prompt=Tr(TEXT("E    Сдать гайку"),TEXT("E    Deliver nut"));
    else if(State->Mission==4&&Deliver&&State->AtCrate(P)&&Danger&&Danger->Phase!=EDisasterPhase::Cleaning)
        Prompt=Tr(TEXT("Дождитесь начала уборки"),TEXT("Wait for cleaning to start"));
    else if(Hero->Carry&&Hero->Carry->Assistant==Hero)Prompt=Tr(TEXT("G    Отпустить груз"),TEXT("G    Release load"));
    else if(Deliver&&State->AtCrate(P))Prompt=FString(Tr(TEXT("E    Сдать компонент    ·    "),TEXT("E    Deliver    ·    ")))+Prop(Hero->Carry);
    else if(Patient)Prompt=Patient->IsDown()?Tr(TEXT("E    Реанимировать      H    Нести"),TEXT("E    Revive      H    Carry")):Tr(TEXT("E    Помочь товарищу"),TEXT("E    Help teammate"));
    else if(!Hero->Carry&&Pack->Freight())Prompt=Tr(TEXT("E    Помочь нести"),TEXT("E    Share load"));
    else if(Nearby)
    {
        const auto& Spec=Pack->Spec(Nearby->Kind);
        Prompt=FString(Pack->Fits(Nearby->Kind)?Tr(TEXT("E    В рюкзак    ·    "),TEXT("E    Pack    ·    ")):Tr(TEXT("Нет места    ·    "),TEXT("Pack full    ·    ")))+Tr(Spec.Ru,Spec.En);
    }
    else if(Hero->Carry&&Hero->Carry->IsHeavy())
        Prompt=Hero->Carry->Assistant?Tr(TEXT("Несите вместе    ·    G    Отпустить"),TEXT("Shared load    ·    G    Release")):Tr(TEXT("Тяжёлый груз    ·    G    Положить"),TEXT("Heavy load    ·    G    Drop"));
    else if(Move->IsFalling()&&Pack->Has(3)&&Hero->GetVelocity().Z<-45.)Prompt=Slot(3)+(Hero->bGliding?Tr(TEXT("Сложить купол"),TEXT("Fold canopy")):Tr(TEXT("Раскрыть парашют"),TEXT("Deploy parachute")));
    else if(Hero->Climb->CanClimb())Prompt=Tr(TEXT("E    Воспользоваться лестницей"),TEXT("E    Use ladder"));
    else if(Hero->Carry)Prompt=Tr(TEXT("E  Положить    ·    Зажать G  Бросить"),TEXT("E  Place    ·    Hold G  Throw"));
    else if(const auto* Item=Hero->Target())
        Prompt=FString(Tr(TEXT("E    Подобрать    ·    "),TEXT("E    Pick up    ·    ")))+Prop(Item)+(Item->MissionPart?Tr(TEXT("   /   Компонент"),TEXT("   /   Mission part")):TEXT(""));
    else if(Hero->Climb->CanMantle())Prompt=Tr(TEXT("Пробел    Забраться"),TEXT("Space    Climb up"));
    if(!Trapped&&Prompt.IsEmpty())
    {
        if(Pack->Has(1)&&Hero->Climb->CanUseLine(false))Prompt=Slot(1)+Tr(TEXT("Крюк-кошка"),TEXT("Grappling hook"));
        else if(Pack->Has(5)&&Hero->Climb->CanUseLine(true))Prompt=Slot(5)+Tr(TEXT("Спуститься"),TEXT("Rappel"));
    }
    if(!Prompt.IsEmpty())Banner(Prompt,W*.5f,H*.5f+42*S,1.32f,White,Dark);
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
