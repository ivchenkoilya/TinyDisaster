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
    FString ProfileSlot()
    {
#if !UE_BUILD_SHIPPING
        const TCHAR* Cmd=FCommandLine::Get();
        if(FParse::Param(Cmd,TEXT("TDBotCheck"))||FParse::Param(Cmd,TEXT("TDWorkshop"))||FParse::Param(Cmd,TEXT("TDAfterglow"))||FParse::Param(Cmd,TEXT("TDPop"))||FParse::Param(Cmd,TEXT("TDRoutine"))||FParse::Param(Cmd,TEXT("TDHouse"))||FParse::Param(Cmd,TEXT("TDSurvivorCheck"))||FParse::Param(Cmd,TEXT("TDTeamGear"))||FParse::Param(Cmd,TEXT("TDGear"))||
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
    Bind(EKeys::LeftMouseButton,&ATinyController::CursorDown);
    Bind(EKeys::LeftMouseButton,&ATinyController::CursorUp,IE_Released);
    Bind(EKeys::Left,&ATinyController::Left);
    Bind(EKeys::Right,&ATinyController::Right);
    Bind(EKeys::Up,&ATinyController::Vertical);
    Bind(EKeys::Down,&ATinyController::Vertical);
    Bind(EKeys::Enter,&ATinyController::UseSelection);
    Bind(EKeys::X,&ATinyController::DropSelection);
    Bind(EKeys::F,&ATinyController::Torch);
    Bind(EKeys::Q,&ATinyController::PassSelection);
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
void ATinyController::ClientStore_Implementation(const TArray<uint8>& Items,const TArray<uint8>& Condition)
{
    if(!Profile||Items.Num()!=UFieldPack::Slots)return;
    auto& Stored=GetNetMode()==NM_Standalone?Profile->Loadout:Profile->NetworkOrder;
    if(Stored==Items&&(GetNetMode()!=NM_Standalone||Condition==Profile->Condition))return;
    if(GetNetMode()==NM_Standalone)Profile->Condition=Condition;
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
    if(!IsLocalController())return;
    UpdatePresentation(Dt);
    if(auto* State=GetWorld()->GetGameState<ATinyState>())
    {
        if(auto* Hero=Cast<ATinyCharacter>(GetPawn()); Hero&&Profile&&Screen!=1)
        {
            if(Initialized.Get()!=Hero)
            {
                Initialized=Hero;
                if(GetNetMode()==NM_Standalone)
                {
                    Hero->Pack->Restore(Profile->Loadout,Profile->Condition);
                    // Reissue lost traversal tools at the workbench on a new solo session.
                    for(uint8 Id:{1,2,3,5})if(!Hero->Pack->Cells.Contains(Id))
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
    const bool Paw=Home&&Home->Pinned==Hero;
    const bool Trapped=Paw||(Danger&&Danger->IsTrapped(Hero));
    const bool Nuts=State->Mission==3||State->Mission==7;
    const bool Locked=Home&&!Home->Window(State->Mission);
    const bool Complete=State->DeliveredMask==7;
    const bool AtBase=State->AtBase(P);
    const bool Deliver=(Hero->Carry&&Hero->Carry->MissionPart)||(Nuts&&Hero->Pack->Has(7));
    const auto* Pack=Hero->Pack.Get();
    const FString MissionTitle=State->Title(State->Mission,C->bEnglish);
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
            Tr(TEXT("Лаборатория 04. Мы научились переносить вещи на расстояние."),TEXT("Lab 04. We learned how to send objects across space.")),
            Tr(TEXT("Сегодня я впервые запускаю перенос на себе."),TEXT("Today I’m sending myself through.")),
            Tr(TEXT("Перегрузка! Вместо координат меняется масштаб."),TEXT("Overload! The scale is changing instead of the coordinates.")),
            Tr(TEXT("Рост падает. Сто восемьдесят сантиметров… пять."),TEXT("I’m shrinking. One hundred and eighty centimetres… five.")),
            Tr(TEXT("Это чья-то гостиная. Где я приземлился?"),TEXT("Somebody’s living room. Where did I land?")),
            Tr(TEXT("Под диваном уцелела только часть установки."),TEXT("Only part of the machine survived under the sofa.")),
            Tr(TEXT("Батарейка, микрочип и шестерня. Соберу их и верну свой рост."),TEXT("A battery, a microchip and a gear. I can reverse the pulse."))};
        const float Flash=FMath::Clamp(1.f-FMath::Abs(T-19.f)*1.65f,0.f,1.f);
        if(Flash>0)DrawRect(FLinearColor(1,.85f,.64f,Flash),0,0,W,H);
        DrawRect(FLinearColor(0,0,0,.87f),0,0,W,.074f*H);
        DrawRect(FLinearColor(0,0,0,.87f),0,H*.926f,W,.074f*H);
        Banner(Story[Cut],W*.5f,H*.845f,1.52f,FLinearColor(1,.97f,.88f,A),FLinearColor(0,.009f,.009f,.71f*A));
        Label(Tr(TEXT("E     Пропустить"),TEXT("E     Skip")),W-167*S,H-51*S,1.19f,White);
        return;
    }
    UTinyVoice::DrawPreview(this,C,Hero,W,H,S);
    if(Complete&&!Trapped)
    {
        const float Mid=W*.5f,Top=H*.5f-182*S;
        DrawRect(Ink,Mid-312*S,Top,624*S,364*S);
        DrawRect(Amber,Mid-312*S,Top,624*S,3*S);
        Label(State->Mission==10?Tr(TEXT("РОСТ ВОССТАНОВЛЕН"),TEXT("SIZE RESTORED")):Tr(TEXT("ЭКСПЕДИЦИЯ ЗАВЕРШЕНА"),TEXT("EXPEDITION COMPLETE")),Mid,Top+31*S,1.25f,Amber,true);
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
        else if(C->Profile)Label((C->bEnglish?FString::Printf(TEXT("Expeditions    %d      •      Best time    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds)):FString::Printf(TEXT("Пройдено экспедиций    %d      •      Рекорд    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds))),Mid,Top+257*S,1.16f,Sky,true);
        Label(C->IsRoomHost()?Tr(TEXT("R    Новая экспедиция         Esc    Меню"),TEXT("R    New expedition         Esc    Menu")):Tr(TEXT("Ждём решения ведущего"),TEXT("Waiting for the host")),Mid,Top+307*S,1.38f,White,true);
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
        DrawRect(Ink,X,Y,82*S,50*S);
        DrawRect(Amber,X,Y,3*S,50*S);
        Label(Clock(Minutes),X+43*S,Y+13*S,1.51f,White,true);
        FMeasuredText Line(FVector2D::ZeroVector,FText::FromString(Title),Font(1.27f),White);
        const float Length=Line.GetTextSize(1.f).X+32*S;
        DrawRect(Dark,X+86*S,Y,Length,50*S);
        Label(Title,X+101*S,Y+8*S,1.27f,White);
        for(int I=0;I<Need;++I)
        {
            const float Gap=(Length-29*S)/Need;
            DrawRect(I<Reached?Amber:FLinearColor(.32f,.32f,.45f,.7f),X+101*S+I*Gap,Y+37*S,Gap-4*S,3*S);
        }
        if(AtBase)Label(Tr(TEXT("CAPS   Задания      TAB   Рюкзак"),TEXT("CAPS   Tasks      TAB   Pack")),X,Y+59*S,1.04f,White);
    }
    if(Home&&!Trapped&&!Hero->IsDown())
    {
        for(int I=0;I<2;++I)
        {
            float Seen=Home->Awareness(Hero,I==1);
            if(Seen<.025f)continue;
            const float X=W-203*S,Y=(51+I*38)*S;
            DrawRect(Dark,X-12*S,Y-7*S,178*S,32*S);
            Label(I?Tr(TEXT("Кот"),TEXT("Cat")):Tr(TEXT("Жилец"),TEXT("Resident")),X,Y,1.07f,White);
            for(int J=0;J<10;++J)
                DrawLine(X+(71+9*J)*S,Y+14*S,X+(76+9*J)*S,Y+2*S,
                    J<10*Seen?(Seen>.78f?Red:Amber):FLinearColor(1,1,1,.22f),4*S);
        }
        bool Urgent=false;
        FString Hint=Home->Warning(P,C->bEnglish,Urgent);
        if(Danger->DrawingIn(Hero))Hint=Tr(TEXT("Тяга пылесоса"),TEXT("Vacuum suction"));
        if(!Hint.IsEmpty())Banner(Hint,W*.5f,42*S,1.14f,Urgent?Red:Amber,Dark);
    }
    if(Trapped&&!Paw)
    {
        Banner(Tr(TEXT("Пылесборник    /    Доберитесь до светлого люка"),TEXT("Dust bin    /    Reach the lit hatch")),W*.5f,48*S,1.27f,White,Ink);
        return;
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
    if((Deliver||Console)&&!Here)Waypoint(State->Crate()+FVector(0,0,85),Tr(TEXT("Контейнер"),TEXT("Parts bin")),true,true);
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
                Waypoint(It->GetActorLocation()+FVector(0,0,91),Parts[(State->Mission==5||State->Mission==8)?1:I],Guide||To.SizeSquared()<FMath::Square(930.),Guide&&State->Required()==1);
        }
        if(Guide&&State->Mission&&State->Mission!=10)
        {
            const TCHAR* TipsRu[]={TEXT(""),TEXT("Помогите второму игроку клавишей E."),TEXT("У края мебели примените крюк-кошку."),TEXT("Соберите три гайки. Сдавайте по одной."),TEXT("Сдайте груз, пока робот пылесосит."),TEXT("Крадитесь или бросьте вещь на G."),TEXT("Успейте сдать груз до ухода хозяина."),TEXT("Сдайте две гайки, пока робот работает."),TEXT("Присядьте у потока. Несите чип на базу."),TEXT("Найдите метку. В темноте нажмите E.")};
            const TCHAR* TipsEn[]={TEXT(""),TEXT("Press E to help a teammate carry."),TEXT("Use your hook at the edge of furniture."),TEXT("Find three nuts. Deliver one at a time."),TEXT("Deliver while the vacuum is running."),TEXT("Sneak or hold G to throw a decoy."),TEXT("Deliver before the owner leaves."),TEXT("Bring two nuts while the robot cleans."),TEXT("Crouch in gusts. Bring the chip home."),TEXT("Reach the marker. Press E in the dark.")};
            DrawRect(Ink,24*S,118*S,434*S,150*S);
            DrawRect(Amber,24*S,118*S,4*S,150*S);
            Label(MissionTitle,48*S,139*S,1.71f,White);
            Label(Tr(TipsRu[State->Mission],TipsEn[State->Mission]),48*S,187*S,1.13f,White);
            Label(Tr(TEXT("Tab    Рюкзак      1–6    Снаряжение"),TEXT("Tab    Pack      1–6    Gear")),48*S,222*S,1.1f,Amber);
        }
        if(Guide&&(!State->Mission||State->Mission==10))
        {
            const float X=48*S;
            DrawRect(Ink,25*S,32*S,469*S,350*S);
            DrawRect(Amber,25*S,32*S,6*S,350*S);
            DrawRect(FLinearColor(.12f,.12f,.30f,.5f),31*S,32*S,463*S,91*S);
            Label(Clock(Home?Home->MinutesOfDay():0),406*S,57*S,1.21f,Sky);
            Label(Tr(TEXT("ЗАДАНИЯ     /     CAPS LOCK"),TEXT("TASKS     /     CAPS LOCK")),X,56*S,1.05f,Amber);
            Label(MissionTitle,X,85*S,1.91f,White);
            Label(Console?Tr(TEXT("1   Ток         2   Чип         3   Оптика"),TEXT("1   Power         2   Chip         3   Lens")):Tr(TEXT("Бросьте детали в приёмник или сдайте на E"),TEXT("Throw parts into the tray or use E")),X,132*S,1.22f,White);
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
                Label(State->Armed()?Tr(TEXT("У ящика нажмите E. В группе нужен напарник."),TEXT("Press E at the bin. Teams need two operators.")):Tr(TEXT("Пульт у ящика или клавиатура на столе"),TEXT("Use the bin controls or the desk keyboard")),X,342*S,1.04f,White);
            }
            else if(C->Profile)
            {
                const auto* Player=C->Profile.Get();
                Label(FString::Printf(TEXT("%d CRUMBS      %d SCRAP      %d XP"),Player->Crumbs,Player->Scrap,Player->Experience),X,314*S,1.1f,Sky);
                Label(Tr(TEXT("Tab    Рюкзак         F    Фонарик"),TEXT("Tab    Backpack         F    Flashlight")),X,343*S,1.09f,White);
            }
        }
    }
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
    auto Slot=[&](uint8 Id){return FString::FromInt(1+Pack->Cells.Find(Id))+TEXT("    ");};
    const auto* Move=Hero->GetCharacterMovement();
    if(Trapped)
    {
        const int Key=Danger->EscapeKey(Hero);
        const bool Left=Key<0;
        const auto Action=Key==0?Tr(TEXT("E    Освободиться"),TEXT("E    Break free")):
            (Left?Tr(TEXT("A    Рывок влево"),TEXT("A    Twist left")):Tr(TEXT("D    Рывок вправо"),TEXT("D    Twist right")));
        const float X=W*.5f,Y=.79f*H;
        DrawRect(Ink,X-158*S,Y,316*S,93*S);
        Label(Paw?Tr(TEXT("ПОД ЛАПОЙ"),TEXT("PINNED")):Tr(TEXT("В ПЫЛЕСБОРНИКЕ"),TEXT("DUST BIN")),X,Y+14*S,1.13f,Amber,true);
        Label(Action,X,Y+44*S,1.6f,White,true);
        DrawRect(Amber,X-158*S,Y+89*S,316*S*(Paw?Home->Escapes/4.f:Danger->EscapeProgress(Hero)),4*S);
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
            Tr(TEXT("Дождитесь помощи     /     R    Сдаться"),TEXT("Wait for help     /     R    Give up")):
            Tr(TEXT("Позовите на помощь"),TEXT("Call for help")),W*.5f,H*.74f,1.23f,White,true);
        if(!Lost)DrawRect(Red,W*.5f-142*S,H*.80f,284*S*FMath::Clamp(float(Left/18.),0.f,1.f),4*S);
        return;
    }
    const float V=H-77*S;
    const auto Meter=[&](float Y,float Value,FLinearColor Tint)
    {
        DrawRect(Dark,86*S,Y-2*S,145*S,11*S);
        for(int I=0;I<10;++I)
        {
            const float F=FMath::Clamp(Value/10.f-I,0.f,1.f);
            DrawRect(Tint,(88+14*I)*S,Y,F*12*S,7*S);
        }
    };
    DrawRect(Ink,30*S,V-13*S,52*S,52*S);
    Label(FString::FromInt(FMath::CeilToInt(Hero->Health)),56*S,V-5*S,1.78f,White,true);
    Meter(V,Hero->Health,Hero->Health<32?Red:Amber);
    Meter(V+19*S,Hero->Stamina,Sky);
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
    if(Hero->Climb->IsHanging())Prompt=Tr(TEXT("E    Подтянуться       Ctrl    Отпустить"),TEXT("E    Pull up       Ctrl    Let go"));
    else if(Hero->IsStunned())Prompt=Tr(TEXT("Потеря равновесия"),TEXT("Off balance"));
    else if(Hero->Casualty)Prompt=Tr(TEXT("H    Опустить товарища"),TEXT("H    Put teammate down"));
    else if(Hero->Climb->IsClimbing())
    {
        if(Hero->Climb->IsOnLine()||Hero->Climb->IsOnLadder())
        {
            Meter(V-23*S,Hero->Climb->Progress()*100,Amber);
            Label(Tr(TEXT("W ↑   S ↓    Пробел   Спрыгнуть"),TEXT("W ↑   S ↓    Space   Jump off")),28*S,V-60*S,1.2f,White);
        }
        return;
    }
    else if(Console&&Here&&!Hero->Carry)
    {
        if(!State->Armed())
        {
            Banner(Code,W*.5f,H*.76f,1.56f,Amber,Ink);
            Prompt=Tr(TEXT("1   Ток        2   Чип        3   Оптика"),TEXT("1   Power        2   Chip        3   Lens"));
        }
        else if((State->ReadyBits&(1<<Hero->Seat))!=0)Prompt=Tr(TEXT("Нужен второй оператор у ящика"),TEXT("Waiting for a second operator at the bin"));
        else Prompt=Tr(TEXT("E    Запустить импульс"),TEXT("E    Fire the pulse"));
    }
    else if(Hero->bGliding)
    {
        Label(Slot(3)+Tr(TEXT("Сложить парашют"),TEXT("Fold parachute")),28*S,V-56*S,1.2f,White);
        return;
    }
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
    else if(Move->IsFalling()&&Hero->CanDeployGlider())Prompt=Slot(3)+(Hero->bGliding?Tr(TEXT("Сложить купол"),TEXT("Fold canopy")):Tr(TEXT("Раскрыть парашют"),TEXT("Deploy parachute")));
    else if(Hero->Climb->CanClimb())Prompt=Tr(TEXT("W / V   Вверх     S   Вниз"),TEXT("W / V   Up     S   Down"));
    else if(Hero->Carry)Prompt=Tr(TEXT("E  Положить    ·    Зажать G  Бросить"),TEXT("E  Place    ·    Hold G  Throw"));
    else if(const auto* Item=Hero->Target())
        Prompt=FString(Tr(TEXT("E    Подобрать    ·    "),TEXT("E    Pick up    ·    ")))+Prop(Item)+(Item->MissionPart?Tr(TEXT("   /   Компонент"),TEXT("   /   Mission part")):TEXT(""));
    else if(Hero->Climb->CanMantle())Prompt=Tr(TEXT("E    Забраться"),TEXT("E    Climb up"));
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
