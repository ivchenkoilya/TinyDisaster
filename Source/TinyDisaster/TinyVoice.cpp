#include "TinyVoice.h"
#include "TinyCharacter.h"
#include "TinyController.h"
#include "TinyMode.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Slate/SceneViewport.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "VoiceModule.h"

namespace TinySpeech
{
    constexpr int Rate=16000;
    constexpr int Frames=3; // Unreal's Opus wrapper emits 20 ms frames.
    constexpr int Count=Rate/50*Frames;
    constexpr int MaxPacket=320;
    constexpr double Radius=4000.;
    constexpr const TCHAR* Settings=TEXT("Tiny.Speech");

    bool Running(UWorld* W)
    {
        const auto* State=W->GetGameState<ATinyState>();
        return W->GetNetMode()!=NM_Standalone && State && !State->bLobby
            && State->DeliveredMask!=7 && State->PlayerArray.Num()>1;
    }
    bool Valid(const TArray<uint8>& Bytes)
    {
        // UE 5.9 Opus format: count, generation, little-endian end offsets and payload.
        constexpr int Header=2+2*Frames;
        if(Bytes.Num()<=Header||Bytes.Num()>MaxPacket||Bytes[0]!=Frames)return false;
        int End=0;
        for(int I=0; I<Frames; ++I)
        {
            const int Offset=int(Bytes[2+I*2])+(int(Bytes[3+I*2])<<8);
            if(Offset<=End || Offset>Bytes.Num()-Header)return false;
            End=Offset;
        }
        return End==Bytes.Num()-Header;
    }
    bool Newer(uint16 Current,uint16 Previous)
    {
        return Current!=Previous && uint16(Current-Previous)<32768;
    }
    bool Focused(UWorld* W)
    {
        auto* Viewport=W->GetGameViewport();
        auto* Scene=Viewport?Viewport->GetGameViewport():nullptr;
        return !FApp::IsUnattended() && Scene && Scene->HasFocus() &&
            FSlateApplication::IsInitialized() && FSlateApplication::Get().IsActive();
    }
#if !UE_BUILD_SHIPPING
    bool TestMode()
    {
        static const bool bAuto=FParse::Param(FCommandLine::Get(),TEXT("TDAcousticsAuto"));
        return bAuto;
    }
    // A single-frequency burst, verified after transmission and Opus decoding.
    constexpr double Omega=2.*UE_DOUBLE_PI*550./Rate;
    bool HasTone(const int16* Data)
    {
        double X=0.,Y=0.,Energy=0.;
        for(int I=0; I<Count; ++I)
        {
            X+=Data[I]*FMath::Cos(I*Omega);
            Y+=Data[I]*FMath::Sin(I*Omega);
            Energy+=double(Data[I])*Data[I];
        }
        return Energy>Count*200.*200. && (X*X+Y*Y)>.20*Count*Energy;
    }
#endif
}

UTinyVoice::UTinyVoice()
{
    PrimaryComponentTick.bCanEverTick=true;
    SetIsReplicatedByDefault(true);
}

void UTinyVoice::EndPlay(const EEndPlayReason::Type Reason)
{
    FCoreDelegates::ApplicationWillDeactivateDelegate.RemoveAll(this);
    StopInput();
    Silence();
    Super::EndPlay(Reason);
}

void UTinyVoice::StopInput()
{
    bRequested=false;
    if(Input)
    {
        Input->Stop();
        Input.Reset();
    }
    Encoder.Reset();
    Samples.Empty();
}

void UTinyVoice::Silence()
{
    if(Output)
    {
        Output->Stop();
        Output->DestroyComponent();
        Output=nullptr;
    }
    Stream=nullptr;
    Decoder.Reset();
    Peak=0.f;
    LastSignal=-10.;
    NextTrace=0.;
#if !UE_BUILD_SHIPPING
    Queued=0;
#endif
}

void UTinyVoice::TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,TickType,Tick);
    auto* Hero=Cast<ATinyCharacter>(GetOwner());
    auto* W=GetWorld();
    if(!Hero||!W||W->GetNetMode()==NM_DedicatedServer)return;
    const bool bActive=TinySpeech::Running(W);
    if(!bActive)
    {
        if(Input||bRequested||Encoder)StopInput();
        if(Stream||Decoder)Silence();
        bPanel=false;
        return;
    }
    if(Hero->IsLocallyControlled())
    {
        auto* PC=Cast<ATinyController>(Hero->GetController());
        if(!PC||PC->Screen!=0)
        {
            bPanel=false;
            StopInput();
            return;
        }
#if !UE_BUILD_SHIPPING
        if(TinySpeech::TestMode())
        {
            // Automated fixtures never enter the microphone path.
            TestAge+=Dt;
            if(Hero->Seat==1 && TestAge>.65f+.06f*Sent && Sent<20)
            {
                Samples.SetNumUninitialized(TinySpeech::Count);
                for(int I=0; I<Samples.Num(); ++I)
                    Samples[I]=int16(4000.*FMath::Sin(I*TinySpeech::Omega));
                Transmit();
            }
            return;
        }
#endif
        if(!bLoaded)
        {
            bLoaded=true;
            FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this,&UTinyVoice::StopInput);
            GConfig->GetInt(TinySpeech::Settings,TEXT("Gain"),Gain,GGameUserSettingsIni);
            GConfig->GetInt(TinySpeech::Settings,TEXT("Volume"),Volume,GGameUserSettingsIni);
            Gain=FMath::Clamp(Gain,0,200);
            Volume=FMath::Clamp(Volume,0,100);
        }
        if(!TinySpeech::Focused(W)){if(Input||bRequested)StopInput();return;}
        Controls(PC,Hero);
        Capture(PC,Hero);
    }
    else
    {
        if(Input||bRequested)StopInput();
        if(!Decoder && !Stream)return;
        const double Now=W->GetTimeSeconds();
        auto* Ctrl=W->GetFirstPlayerController();
        auto* Local=Ctrl?Cast<ATinyCharacter>(Ctrl->GetPawn()):nullptr;
        auto* Listener=Local?Local->FindComponentByClass<UTinyVoice>():nullptr;
        if(!Listener||bMuted||!Listener->Volume||Now-LastPacket>.45||
           FVector::DistSquared(Hero->GetActorLocation(),Local->GetActorLocation())>=FMath::Square(TinySpeech::Radius))
        {
            Silence();
            return;
        }
        Mix(Hero,Local,Listener->Volume,Now);
    }
}

void UTinyVoice::Controls(ATinyController* PC,ATinyCharacter* Hero)
{
    auto Press=[PC](const FKey& Key){return PC->WasInputKeyJustPressed(Key);};
    if(Press(EKeys::F6))bPanel=!bPanel;
    if(!bPanel)return;
    const int G=int(Press(EKeys::RightBracket))-int(Press(EKeys::LeftBracket));
    const int V=int(Press(EKeys::Equals)||Press(EKeys::Add))-int(Press(EKeys::Hyphen)||Press(EKeys::Subtract));
    if(G||V)
    {
        Gain=FMath::Clamp(Gain+G*10,0,200);
        Volume=FMath::Clamp(Volume+V*10,0,100);
        GConfig->SetInt(TinySpeech::Settings,TEXT("Gain"),Gain,GGameUserSettingsIni);
        GConfig->SetInt(TinySpeech::Settings,TEXT("Volume"),Volume,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
    static const FKey Keys[]={EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(*It==Hero||It->Seat>=4||!Press(Keys[It->Seat]))continue;
        if(auto* Voice=It->FindComponentByClass<UTinyVoice>())
        {
            Voice->bMuted=!Voice->bMuted;
            if(Voice->bMuted)Voice->Silence();
            ServerMute(*It,Voice->bMuted);
        }
    }
}

void UTinyVoice::Capture(ATinyController* PC,ATinyCharacter* Hero)
{
    if(!PC->IsInputKeyDown(EKeys::T)||!Gain)
    {
        bUnavailable=false;
        if(Input||bRequested)StopInput();
        return;
    }
    // A new key press is required after focus, menu or possession changes.
    if(!bRequested && PC->WasInputKeyJustPressed(EKeys::T))
    {
        bRequested=true;
        Input=FVoiceModule::Get().CreateVoiceCapture(FString(),TinySpeech::Rate,1);
        if(!Input || !Input->Start()){StopInput();bUnavailable=true;return;}
    }
    if(!Input)return;
    uint32 Available=0;
    const auto Status=Input->GetCaptureState(Available);
    if(Status==EVoiceCaptureState::Error||Status==EVoiceCaptureState::UnInitialized||
        Status==EVoiceCaptureState::NotCapturing||Available>2*TinySpeech::Rate||(Available&1))
    {
        StopInput();
        bUnavailable=true;
        return;
    }
    if(Status!=EVoiceCaptureState::Ok||!Available)return;
    const int Start=Samples.Num();
    Samples.AddUninitialized(Available/2);
    uint32 Written=0;
    const auto Read=Input->GetVoiceData(reinterpret_cast<uint8*>(Samples.GetData()+Start),Available,Written);
    if(Read!=EVoiceCaptureState::Ok||Written>Available||(Written&1))
    {
        StopInput();
        bUnavailable=true;
        return;
    }
    Samples.SetNum(Start+Written/2,EAllowShrinking::No);
    for(int I=Start;I<Samples.Num();++I)
        Samples[I]=int16(FMath::Clamp(int(Samples[I])*Gain/100,-32768,32767));
    // Drop stale audio after a hitch instead of flooding the network.
    if(Samples.Num()>2*TinySpeech::Count)
        Samples.RemoveAt(0,Samples.Num()-2*TinySpeech::Count,EAllowShrinking::No);
    while(Samples.Num()>=TinySpeech::Count)
    {
        if(!Hero->IsLocallyControlled()||!TinySpeech::Focused(GetWorld())||!PC->IsInputKeyDown(EKeys::T))
        {StopInput();return;}
        Transmit();
    }
}

void UTinyVoice::Transmit()
{
    if(!Encoder)
    {
        Encoder=FVoiceModule::Get().CreateVoiceEncoder(TinySpeech::Rate,1,EAudioEncodeHint::VoiceEncode_Voice);
        if(!Encoder){StopInput();bUnavailable=true;return;}
        Encoder->SetBitrate(18000);
        Encoder->SetComplexity(5);
    }
    TArray<uint8> Packet;
    Packet.SetNumUninitialized(TinySpeech::MaxPacket);
    uint32 Size=Packet.Num();
    const int Leftover=Encoder->Encode(reinterpret_cast<const uint8*>(Samples.GetData()),TinySpeech::Count*2,Packet.GetData(),Size);
    Samples.RemoveAt(0,TinySpeech::Count,EAllowShrinking::No);
    if(Leftover||Size>TinySpeech::MaxPacket)return;
    Packet.SetNum(Size,EAllowShrinking::No);
    if(!TinySpeech::Valid(Packet))return;
    ServerSpeech(++OutSequence,Packet);
#if !UE_BUILD_SHIPPING
    if(TinySpeech::TestMode() && ++Sent==20)
        UE_LOG(LogTemp,Display,TEXT("TD voice test sent source=1 frames=%d input=synthetic"),Sent*TinySpeech::Frames);
#endif
}

void UTinyVoice::ServerMute_Implementation(ATinyCharacter* Source,bool bOff)
{
    if(!IsValid(Source)||Source==GetOwner()||Source->GetWorld()!=GetWorld()||!Source->GetPlayerState())return;
    Excluded.RemoveAll([](const TWeakObjectPtr<ATinyCharacter>& P){return !P.IsValid();});
    if(bOff)Excluded.AddUnique(Source);
    else Excluded.Remove(Source);
}

void UTinyVoice::ServerSpeech_Implementation(uint16 Sequence,const TArray<uint8>& Packet)
{
    auto* Source=Cast<ATinyCharacter>(GetOwner());
    auto* W=GetWorld();
    if(!Source||!Source->GetController()||!Source->GetPlayerState()||!TinySpeech::Running(W)||
        !TinySpeech::Valid(Packet))return;
    const double Now=W->GetTimeSeconds();
    const double Elapsed=Now-LastForward;
    if(Elapsed<1. && !TinySpeech::Newer(Sequence,ServerSequence))return;
    // Bounded bursts and roughly one datagram per 60 ms of audio.
    const double Tokens=FMath::Min(4.,Budget+Elapsed*18.);
    if(Tokens<1.)return;
    Budget=Tokens-1.;
    LastForward=Now;
    ServerSequence=Sequence;
    for(TActorIterator<ATinyCharacter> It(W);It;++It)
    {
        if(*It==Source||!It->IsPlayerControlled()||!It->GetController()||!It->GetPlayerState()||
            FVector::DistSquared(Source->GetActorLocation(),It->GetActorLocation())>=FMath::Square(TinySpeech::Radius))continue;
        auto* Recipient=It->FindComponentByClass<UTinyVoice>();
        if(!Recipient||Recipient->Excluded.Contains(Source))continue;
        if(It->IsLocallyControlled())Recipient->ClientSpeech_Implementation(Source,Sequence,Packet);
        else Recipient->ClientSpeech(Source,Sequence,Packet);
    }
}

void UTinyVoice::ClientSpeech_Implementation(ATinyCharacter* Source,uint16 Sequence,const TArray<uint8>& Packet)
{
    auto* Local=Cast<ATinyCharacter>(GetOwner());
    if(!Local||!Local->IsLocallyControlled()||!Volume||!IsValid(Source)||Local==Source||
        !TinySpeech::Running(GetWorld())||!TinySpeech::Valid(Packet))return;
    auto* Voice=Source->FindComponentByClass<UTinyVoice>();
    if(!Voice||Voice->bMuted||FVector::DistSquared(Source->GetActorLocation(),Local->GetActorLocation())>=FMath::Square(TinySpeech::Radius))return;
    Voice->Receive(Source,Local,Sequence,Packet,Volume);
}

void UTinyVoice::Receive(ATinyCharacter* Source,ATinyCharacter* Listener,uint16 Sequence,const TArray<uint8>& Packet,int32 Loudness)
{
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now-LastPacket<1. && !TinySpeech::Newer(Sequence,LastSequence))return;
    if(!Decoder)Decoder=FVoiceModule::Get().CreateVoiceDecoder(TinySpeech::Rate,1);
    if(!Decoder)return;
    // Reserve for the maximum duration per frame accepted by Unreal's decoder.
    int16 PCM[TinySpeech::Frames*1920];
    uint32 Size=sizeof(PCM);
    Decoder->Decode(Packet.GetData(),Packet.Num(),reinterpret_cast<uint8*>(PCM),Size);
    if(Size!=TinySpeech::Count*2)return;
    LastSequence=Sequence;
    LastPacket=Now;
    int Max=0;
    for(int I=0; I<TinySpeech::Count; ++I)Max=FMath::Max(Max,FMath::Abs(int(PCM[I])));
    Peak=FMath::Clamp(Max/7000.f,0.f,1.f);
    if(Max>150)LastSignal=Now;
#if !UE_BUILD_SHIPPING
    if(TinySpeech::TestMode() && Source->Seat==1 && TinySpeech::HasTone(PCM) && ++Verified==10)
        UE_LOG(LogTemp,Display,TEXT("TD voice test decoded source=1 listener=%d verified=%d rate=%d frequency=550"),
            int(Listener->Seat),Verified,TinySpeech::Rate);
#endif
    if(!GetWorld()->AllowAudioPlayback())return;
    if(!Output)
    {
        Stream=NewObject<USoundWaveProcedural>(this);
        Stream->SetSampleRate(TinySpeech::Rate);
        Stream->NumChannels=1;
        Stream->Duration=INDEFINITELY_LOOPING_DURATION;
        Stream->bLooping=false;
        Stream->SoundGroup=SOUNDGROUP_Voice;
        Output=NewObject<UAudioComponent>(Source);
        Output->SetAutoActivate(false);
        Output->bAutoDestroy=false;
        Output->bStopWhenOwnerDestroyed=true;
        Output->bOverrideAttenuation=true;
        FSoundAttenuationSettings Spatial;
        Spatial.bSpatialize=true;
        Spatial.bAttenuate=false; // Character-to-character level is independent of camera boom length.
        Spatial.bEnableOcclusion=false;
        Output->SetAttenuationOverrides(Spatial);
        Output->SetupAttachment(Source->GetRootComponent());
        Output->SetSound(Stream);
        Output->RegisterComponent();
    }
    Mix(Source,Listener,Loudness,Now);
    if(Stream->GetAvailableAudioByteCount()>TinySpeech::Count*2*4)
    {
        // Do not replay a backlog after a device stall.
        Silence();
        return;
    }
    Stream->QueueAudio(reinterpret_cast<const uint8*>(PCM),Size);
#if !UE_BUILD_SHIPPING
    if(TinySpeech::TestMode())Queued+=Size;
#endif
    if(!Output->IsPlaying() && Stream->GetAvailableAudioByteCount()>=TinySpeech::Count*2)
        Output->Play();
}

void UTinyVoice::Mix(ATinyCharacter* Source,ATinyCharacter* Listener,int32 Loudness,double Now)
{
    if(!Output||!Stream)return;
    const FVector From=Source->GetPawnViewLocation();
    const FVector To=Listener->GetPawnViewLocation();
    if(Now>=NextTrace)
    {
        NextTrace=Now+.1;
        FCollisionQueryParams Filter(SCENE_QUERY_STAT(TinySpeechScreen),false,Source);
        Filter.AddIgnoredActor(Listener);
        bBlocked=GetWorld()->LineTraceTestByChannel(From,To,ECC_Visibility,Filter);
        Output->SetLowPassFilterEnabled(bBlocked);
        Output->SetLowPassFilterFrequency(bBlocked?1250.f:20000.f);
        const float Falloff=1.f-FMath::SmoothStep(250.f,float(TinySpeech::Radius),float(FVector::Distance(From,To)));
        Output->SetVolumeMultiplier((Loudness*.01f)*Falloff*(bBlocked?.28f:1.f));
        Output->SetRelativeLocation(FVector(0,0,Source->bIsCrouched?38.:66.));
    }
#if !UE_BUILD_SHIPPING
    if(TinySpeech::TestMode()&&!bConsumed&&Verified>=10 && Output->IsPlaying()&&
        Queued-Stream->GetAvailableAudioByteCount()>=TinySpeech::Count*2*5)
    {
        bConsumed=true;
        UE_LOG(LogTemp,Display,TEXT("TD voice test mixer source=%d listener=%d queued=%d remaining=%d"),
            int(Source->Seat),int(Listener->Seat),Queued,Stream->GetAvailableAudioByteCount());
    }
#endif
}
void UTinyVoice::DrawPreview(AHUD* HUD,ATinyController* PC,ATinyCharacter* Local,float W,float H,float S)
{
    auto* World=PC->GetWorld();
    if(!TinySpeech::Running(World))return;
    auto* Self=Local->FindComponentByClass<UTinyVoice>();
    if(!Self)return;
    const double Now=World->GetTimeSeconds();
    const FLinearColor Ink(.013f,.012f,.011f,.9f),Light(.97f,.92f,.82f),Amber(1.f,.63f,.18f),Green(.5f,.96f,.67f);
    auto Label=[&](const FString& Text,float X,float Y,float Scale,FLinearColor Tint)
    {
        HUD->DrawText(Text,Tint,X,Y,GEngine->GetMediumFont(),Scale*S);
    };
    auto Meter=[&](float X,float Y,float Peak)
    {
        HUD->DrawRect(Ink,X-21*S,Y-13*S,42*S,26*S);
        for(int I=-2; I<=2; ++I)
        {
            const float Height=(3.f+Peak*(9.f-2.f*FMath::Abs(I)))*S;
            HUD->DrawRect(Green,X+(6*I-1.5f)*S,Y-Height,3*S,Height*2.f);
        }
    };
    const bool bPanelOpen=Self->bPanel;
    const float X=24*S,Y=H*.25f;
    if(bPanelOpen)
    {
        HUD->DrawRect(Ink,X,Y,375*S,288*S);
        HUD->DrawRect(Amber,X,Y,375*S,2*S);
        Label(PC->L(TEXT("Голос рядом"),TEXT("Proximity voice")),X+16*S,Y+14*S,1.64f,Light);
        Label(PC->L(TEXT("F6   Закрыть"),TEXT("F6   Close")),X+243*S,Y+19*S,1.07f,Amber);
        Label(PC->L(TEXT("Удерживайте T, чтобы говорить"),TEXT("Hold T to talk")),X+16*S,Y+50*S,1.1f,Light);
        Label(PC->L(TEXT("[  ]    Микрофон"),TEXT("[  ]    Microphone")),X+16*S,Y+86*S,1.11f,Light);
        Label(PC->L(TEXT("−  +    Громкость голоса"),TEXT("−  +    Voice volume")),X+16*S,Y+111*S,1.11f,Light);
        Label(FString::Printf(TEXT("%d%%"),Self->Gain),X+293*S,Y+86*S,1.11f,Amber);
        Label(FString::Printf(TEXT("%d%%"),Self->Volume),X+293*S,Y+111*S,1.11f,Amber);
        HUD->DrawRect(FLinearColor(1.f,1.f,1.f,.16f),X+16*S,Y+143*S,343*S,S);
    }
    else if(Self->bUnavailable||Self->bRequested||
        World->GetGameState<ATinyState>()->GetServerWorldTimeSeconds()-World->GetGameState<ATinyState>()->StartedAt<8.)
    {
        HUD->DrawRect(Ink,24*S,86*S,355*S,40*S);
        const FString Text=Self->bUnavailable?PC->L(TEXT("Микрофон недоступен"),TEXT("Microphone unavailable")):
            Self->bRequested?PC->L(TEXT("Микрофон включён    ·    T"),TEXT("Microphone on    ·    T")):
            PC->L(TEXT("T   Говорить     F6   Голосовой чат"),TEXT("T   Talk     F6   Voice options"));
        Label(Text,38*S,95*S,1.15f,Self->bRequested?Green:Amber);
    }
    for(TActorIterator<ATinyCharacter> It(World);It;++It)
    {
        const int Seat=It->Seat;
        if(Seat>=4||!It->GetPlayerState())continue;
        auto* Voice=It->FindComponentByClass<UTinyVoice>();
        if(!Voice)continue;
        const bool bTalking=!Voice->bMuted && Now-Voice->LastSignal<.27;
        if(bPanelOpen)
        {
            static const TCHAR* Ru[]={TEXT("Марк"),TEXT("Лена"),TEXT("Илья"),TEXT("Ася")};
            static const TCHAR* En[]={TEXT("Mark"),TEXT("Lena"),TEXT("Ilya"),TEXT("Asya")};
            const float Row=Y+(157+30*Seat)*S;
            const bool bMine=*It==Local;
            Label(bMine?FString(TEXT("•")):FString::FromInt((Seat+7)%10),X+17*S,Row,1.12f,Amber);
            Label(PC->L(Ru[Seat],En[Seat]),X+47*S,Row,1.12f,Light);
            const FString Action=bMine?(Self->bRequested?PC->L(TEXT("Говорю"),TEXT("Talking")):PC->L(TEXT("Вы"),TEXT("You"))):
                Voice->bMuted?PC->L(TEXT("Включить звук"),TEXT("Unmute")):PC->L(TEXT("Отключить звук"),TEXT("Mute"));
            Label(Action,X+205*S,Row,1.05f,Voice->bMuted?Amber:Light);
            if(bTalking)Meter(X+158*S,Row+9*S,Voice->Peak);
        }
        if(!bTalking||*It==Local)continue;
        FVector2D Pos;
        if(PC->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,134),Pos,true)
            && Pos.X>22*S&&Pos.X<W-22*S&&Pos.Y>68*S&&Pos.Y<H&&PC->LineOfSightTo(*It))
            Meter(Pos.X,Pos.Y-46*S,Voice->Peak);
    }
}
