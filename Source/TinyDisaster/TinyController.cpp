#include "TinyController.h"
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
        if(FParse::Param(FCommandLine::Get(),TEXT("TDChaos")) || FParse::Param(FCommandLine::Get(),TEXT("TDLan")) || FParse::Param(FCommandLine::Get(),TEXT("TDNetTest")))
            return FString::Printf(TEXT("TD_Test_%u"),FPlatformProcess::GetCurrentProcessId());
#endif
        return TEXT("TinyExplorer_01");
    }
}

ATinyController::ATinyController(){bAutoManageActiveCameraTarget=true;}
void ATinyController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("Menu"),IE_Pressed,this,&ATinyController::Escape).bExecuteWhenPaused=true;
}
void ATinyController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    GEngine->OnNetworkFailure().AddUObject(this,&ATinyController::NetworkFailure);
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
    GConfig->GetInt(Prefs,TEXT("Quality"),QualityLevel,GGameUserSettingsIni);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("TDMedium"))) QualityLevel=1;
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
    Notice=Error.Contains(TEXT("Room full")) ? TEXT("В комнате уже четыре игрока") : TEXT("Связь потеряна. Проверьте адрес и доступность комнаты.");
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
    if(GetNetMode()==NM_Standalone)SetPause(Index==2);
    bShowMouseCursor=Index!=0;
    if(Index)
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
void ATinyController::StartSolo(){UGameplayStatics::OpenLevel(this,RoomPackage,true,TEXT("Solo"));}
void ATinyController::Host(){UGameplayStatics::OpenLevel(this,RoomPackage,true,TEXT("listen?Room"));}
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
    if(!Valid){Notice=TEXT("Введите IPv4, например 192.168.1.15");return;}
    Notice=TEXT("Подключение…");
    ClientTravel(Ip+TEXT(":7777"),TRAVEL_Absolute);
}
void ATinyController::Escape()
{
    if(Screen==2)ResumePlay();
    else if(Screen==0)ShowScreen(2);
}
void ATinyController::ResumePlay(){ShowScreen(0);}
bool ATinyController::IsRoomHost() const{return HasAuthority()&&IsLocalController();}
void ATinyController::LaunchRoom()
{
    if(IsRoomHost())
        if(auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>()){Mode->Launch();ShowScreen(0);}
}
void ATinyController::ApplyPreferences(float NewFOV,int32 Quality,float Volume,float NewSensitivity)
{
    FOV=FMath::Clamp(NewFOV,70.f,110.f);
    Sensitivity=FMath::Clamp(NewSensitivity,.013f,.13f);
    MasterVolume=FMath::Clamp(Volume,0.f,1.f);
    QualityLevel=FMath::Clamp(Quality,0,3);
    ApplySettings();
    GConfig->SetFloat(Prefs,TEXT("ViewAngle"),FOV,GGameUserSettingsIni);
    GConfig->SetFloat(Prefs,TEXT("MouseSensitivity"),Sensitivity,GGameUserSettingsIni);
    GConfig->SetFloat(Prefs,TEXT("Volume"),MasterVolume,GGameUserSettingsIni);
    GConfig->SetInt(Prefs,TEXT("Quality"),QualityLevel,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
    Notice=TEXT("Настройки сохранены");
}
void ATinyController::ApplySettings()
{
    if(auto* Settings=GEngine->GetGameUserSettings())
    {
        Settings->SetOverallScalabilityLevel(QualityLevel);
        Settings->SetResolutionScaleValueEx(QualityLevel<2?67.f:(QualityLevel==2?85.f:100.f));
        Settings->ApplyNonResolutionSettings();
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
        if(State->bLobby && Screen!=3)ShowScreen(3);
        if(!State->bLobby && Screen==3)ShowScreen(0);
        if(PreviousMask>=0 && State->DeliveredMask>PreviousMask)
            UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Confirm")),.7f);
        PreviousMask=State->DeliveredMask;
    }
#if !UE_BUILD_SHIPPING
    static const bool bChaosTest=FParse::Param(FCommandLine::Get(),TEXT("TDChaos"));
    static const bool bVacTest=FParse::Param(FCommandLine::Get(),TEXT("TDVacuum"));
    static const bool bNetworkTest=FParse::Param(FCommandLine::Get(),TEXT("TDNetTest"));
    if(bNetworkTest){CheckNetwork(Dt);return;}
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
    if(!Canvas||!Hero||C->Screen!=0)return;
    float W=Canvas->SizeX,H=Canvas->SizeY,S=FMath::Clamp(H/1000.f,.65f,2.f);
    const FLinearColor White(.95f,.94f,.88f),Dark(.009f,.012f,.014f,.68f),Amber(1.f,.66f,.23f);
    auto Label=[&](const FString& Str,float X,float Y,float Size,FLinearColor Color,bool Center=false)
    {
        float TW,TH;
        UFont* Font=GEngine->GetMediumFont();
        GetTextSize(Str,TW,TH,Font,Size*S);
        float L=Center?X-TW*.5f:X;
        DrawText(Str,FLinearColor(0,0,0,.72f),L+1,Y+2,Font,Size*S);
        DrawText(Str,Color,L,Y,Font,Size*S);
    };
    const auto P=Hero->GetActorLocation();
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State)return;
    const auto* Danger=ADisasterManager::Find(GetWorld());
    const bool Trapped=Danger&&Danger->IsTrapped(Hero);
    const bool Complete=State->DeliveredMask==7;
    const bool AtBase=State->AtBase(P);
    const bool Deliver=Hero->Carry&&Hero->Carry->MissionPart;
    const bool Guide=C->IsInputKeyDown(EKeys::Tab);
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
    if(Complete&&!Trapped)
    {
        const float Mid=W*.5f,Top=H*.5f-182*S;
        DrawRect(Ink,Mid-312*S,Top,624*S,364*S);
        DrawRect(Amber,Mid-312*S,Top,624*S,3*S);
        Label(TEXT("ЭКСПЕДИЦИЯ ЗАВЕРШЕНА"),Mid,Top+31*S,1.25f,Amber,true);
        Label(TEXT("Первый контакт"),Mid,Top+65*S,2.55f,White,true);
        Label(FString(TEXT("Компоненты доставлены    3 / 3       •       "))+Clock(State->FinishSeconds),Mid,Top+121*S,1.23f,White,true);
        DrawLine(Mid-256*S,Top+166*S,Mid+256*S,Top+166*S,FLinearColor(1,1,1,.18f),S);
        const int32 Awards[3]={ATinyState::CrumbReward,ATinyState::ScrapReward,ATinyState::XPReward};
        const TCHAR* Currency[3]={TEXT("CRUMBS"),TEXT("SCRAP"),TEXT("XP")};
        for(int I=0;I<3;++I)
        {
            float X=Mid+168*S*(I-1);
            Label(FString::Printf(TEXT("+%d"),Awards[I]),X,Top+181*S,2.1f,Amber,true);
            Label(Currency[I],X,Top+221*S,1.09f,White,true);
        }
        if(C->bSaveError)Label(TEXT("Не удалось сохранить профиль"),Mid,Top+257*S,1.16f,Red,true);
        else if(C->Profile)Label(FString::Printf(TEXT("Пройдено экспедиций    %d      •      Рекорд    %s"),C->Profile->Completed,*Clock(C->Profile->BestSeconds)),Mid,Top+257*S,1.16f,Sage,true);
        Label(C->IsRoomHost()?TEXT("R    Новая экспедиция         Esc    Меню"):TEXT("Ждём решения ведущего"),Mid,Top+307*S,1.38f,White,true);
        return;
    }
    const uint8 Mask=State->DeliveredMask;
    const int Count=(Mask&1)+((Mask>>1)&1)+((Mask>>2)&1);
    float Right=W-24*S;
    FString Objective=FString::Printf(TEXT("Доставить компоненты  %d/3"),Count);
    float Width,Height;
    GetTextSize(Objective,Width,Height,GEngine->GetMediumFont(),1.54f*S);
    Width+=38*S;
    DrawRect(Dark,Right-Width,22*S,Width,49*S);
    Label(Objective,Right-Width+19*S,32*S,1.54f,White);
    for(int I=0;I<3;++I)DrawRect(I<Count?Amber:FLinearColor(1,1,1,.25f),Right-Width+Width*I/3,70*S,Width/3-2*S,3*S);
    Label(TEXT("TAB    Задание"),Right-119*S,85*S,1.12f,White);
    if(AtBase)
    {
        DrawRect(Dark,24*S,22*S,274*S,49*S);
        DrawLine(42*S,47*S,54*S,35*S,White,3*S);
        DrawLine(54*S,35*S,66*S,47*S,White,3*S);
        DrawRect(White,46*S,46*S,16*S,11*S);
        DrawRect(Ink,52*S,50*S,4*S,7*S);
        Label(TEXT("Безопасная зона"),80*S,32*S,1.36f,White);
    }
    else Label(TEXT("TINY DISASTER    /    v0.1.0   ALPHA 2"),24*S,22*S,1.02f,White);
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
        Label(TEXT("Робот-пылесос активирован"),X+22*S,Y+10*S,1.71f,White,true);
    }
    else if(Danger && Danger->Phase==EDisasterPhase::Cleaning)
    {
        const bool Near=FVector::DistSquared(Danger->GetActorLocation(),P)<FMath::Square(2800.);
        Banner(FString(TEXT("Идёт уборка    "))+Clock(FMath::CeilToInt(Danger->Remaining())),W*.5f,37*S,1.26f,Near?Red:Amber,Dark);
    }
    else if(Danger && Danger->Phase==EDisasterPhase::Returning)
        Banner(TEXT("Пылесос едет на зарядку"),W*.5f,37*S,1.1f,White,Dark);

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
    if(Deliver&&!State->AtCrate(P))Waypoint(State->Crate()+FVector(0,0,85),TEXT("Контейнер"),true,true);
    if(Guide||!Deliver)
    {
        FString Hint[3];
        const TCHAR* Parts[3]={TEXT("Батарейка"),TEXT("Микрочип"),TEXT("Шестерня")};
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            const int I=int(It->MissionPart)-1;
            if(I<0||I>2||(Mask&(1<<I)))continue;
            FVector To=It->GetActorLocation()-P;
            const auto Local=FRotator(0,C->GetControlRotation().Yaw,0).UnrotateVector(To);
            const TCHAR* Dir=FMath::Abs(Local.Y)>FMath::Abs(Local.X)?(Local.Y>0?TEXT("справа"):TEXT("слева")):(Local.X>0?TEXT("впереди"):TEXT("позади"));
            if(Guide)Hint[I]=It->Holder?TEXT("в пути"):FString::Printf(TEXT("%s   %.1f м"),Dir,To.Size()/3600.);
            if(!It->Holder && (Guide||To.SizeSquared()<FMath::Square(6600.)))
                Waypoint(It->GetActorLocation()+FVector(0,0,91),Parts[I],Guide||To.SizeSquared()<FMath::Square(930.),false);
        }
        if(Guide)
        {
            DrawRect(Ink,24*S,118*S,395*S,319*S);
            DrawRect(Amber,24*S,118*S,4*S,319*S);
            Label(TEXT("Первый контакт"),48*S,139*S,1.81f,White);
            Label(TEXT("Отнесите детали в ящик под диваном"),48*S,183*S,1.06f,White);
            for(int I=0;I<3;++I)
            {
                bool Done=(Mask&(1<<I))!=0;
                Label(Parts[I],48*S,(228+35*I)*S,1.19f,Done?Sage:White);
                Label(Done?FString(TEXT("в ящике")):Hint[I],223*S,(228+35*I)*S,1.13f,Done?Sage:Amber);
            }
            if(C->Profile)
            {
                const auto* Player=C->Profile.Get();
                Label(FString::Printf(TEXT("%d CRUMBS     %d SCRAP     %d XP"),Player->Crumbs,Player->Scrap,Player->Experience),48*S,349*S,1.09f,Amber);
                Label(C->bSaveError?FString(TEXT("Ошибка сохранения")):FString::Printf(TEXT("Экспедиции   %d      Рекорд   %s"),Player->Completed,*Clock(Player->BestSeconds)),48*S,389*S,1.07f,White);
            }
        }
    }
    Canvas->K2_DrawPolygon(nullptr,FVector2D(W*.5,H*.5),FVector2D(4.1*S),28,FLinearColor(0,0,0,.36f));
    Canvas->K2_DrawPolygon(nullptr,FVector2D(W*.5,H*.5),FVector2D(3.1*S),28,FLinearColor::White);
    FString Prompt;
    if(Trapped)
    {
        Banner(TEXT("Нажимайте   E   чтобы выбраться"),W*.5f,H*.78f,1.53f,White,FLinearColor(.5f,.025f,.01f,.9f));
        DrawRect(Ink,W*.5f-200*S,H*.84f,400*S,8*S);
        DrawRect(Amber,W*.5f-200*S,H*.84f,400*S*Danger->EscapeProgress(Hero),8*S);
    }
    else if(Hero->Climb->IsClimbing())Prompt=Hero->Climb->IsMantling()?TEXT(""):TEXT("На лестнице");
    else if(Danger && Danger->CanRescue(Hero))Prompt=TEXT("E    Освободить товарища");
    else if(Deliver&&State->AtCrate(P))Prompt=FString(TEXT("E    Сдать компонент    ·    "))+Hero->Carry->Label;
    else if(Hero->Climb->CanClimb())Prompt=TEXT("E    Воспользоваться лестницей");
    else if(Hero->Carry)Prompt=TEXT("E    Положить       G    Отпустить   /   Удерживать для броска");
    else if(const auto* Item=Hero->Target())
        Prompt=FString(TEXT("E    Подобрать    ·    "))+Item->Label+(Item->MissionPart?TEXT("   /   Компонент"):TEXT(""));
    else if(Hero->Climb->CanMantle())Prompt=TEXT("Пробел    Забраться");
    if(!Prompt.IsEmpty())Banner(Prompt,W*.5f,H*.83f,1.38f,White,Dark);
    if(Hero->bIsCrouched)Label(TEXT("Вприсядку"),26*S,H-62*S,1.08f,White);
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(*It==Hero||!It->GetPlayerState()||!C->LineOfSightTo(*It))continue;
        FVector2D ScreenPt;
        if(C->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,134),ScreenPt,true))
        {
            Label(It->GetPlayerState()->GetPlayerName(),ScreenPt.X,ScreenPt.Y-24*S,1.42f,White,true);
            DrawLine(ScreenPt.X-4*S,ScreenPt.Y+4*S,ScreenPt.X,ScreenPt.Y+8*S,White,S*2);
            DrawLine(ScreenPt.X+4*S,ScreenPt.Y+4*S,ScreenPt.X,ScreenPt.Y+8*S,White,S*2);
        }
    }
}
