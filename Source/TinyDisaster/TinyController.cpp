#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMenu.h"
#include "TinyMode.h"
#include "TinyItem.h"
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
    }
#if !UE_BUILD_SHIPPING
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
    Label(TEXT("TINY DISASTER    /    v0.1.0   ALPHA 1"),22*S,19*S,1.02f,White);
    const auto P=Hero->GetActorLocation();
    if(P.Y < -4710 && P.Y > -6000 && P.X > -3540 && P.X < -1800)
        Label(TEXT("МАСТЕРСКАЯ    /    Безопасная зона"),W-440*S,20*S,1.26f,Amber);
    const auto* Item=Hero->Carry?Hero->Carry.Get():Hero->Target();
    Canvas->K2_DrawPolygon(nullptr,FVector2D(W*.5,H*.5),FVector2D(4.1*S),28,FLinearColor(0,0,0,.36f));
    Canvas->K2_DrawPolygon(nullptr,FVector2D(W*.5,H*.5),FVector2D(3.1*S),28,FLinearColor::White);
    if(Item)
    {
        const FString Prompt=Hero->Carry?TEXT("E    Положить       G    Отпустить   /   Удерживать для броска"):
            FString(TEXT("E    Подобрать    ·    "))+Item->Label;
        float TW,TH;
        GetTextSize(Prompt,TW,TH,GEngine->GetMediumFont(),1.42f*S);
        const float L=Hero->Carry ? W*.5f : FMath::Max(TW*.5f+25*S,W*.225f);
        DrawRect(Dark,L-TW*.5f-20*S,H*.82f-12*S,TW+40*S,TH+24*S);
        Label(Prompt,L,H*.82f,1.42f,White,true);
    }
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
