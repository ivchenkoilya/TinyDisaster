#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TinyVoice.generated.h"

class AHUD;
class ATinyCharacter;
class ATinyController;
class IVoiceCapture;
class IVoiceDecoder;
class IVoiceEncoder;
class UAudioComponent;
class USoundWaveProcedural;

// One endpoint per pawn. Control, device, decoder and mix state are local.
// Server-to-client traffic travels only through the listener's owned pawn.
UCLASS()
class TINYDISASTER_API UTinyVoice : public UActorComponent
{
    GENERATED_BODY()
public:
    UTinyVoice();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick) override;
    static void DrawPreview(AHUD* HUD,ATinyController* PC,ATinyCharacter* Local,float W,float H,float S);
private:
    UFUNCTION(Server,Unreliable) void ServerSpeech(uint16 Sequence,const TArray<uint8>& Packet);
    UFUNCTION(Client,Unreliable) void ClientSpeech(ATinyCharacter* Source,uint16 Sequence,const TArray<uint8>& Packet);
    UFUNCTION(Server,Reliable) void ServerMute(ATinyCharacter* Source,bool bOff);

    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Output;
    UPROPERTY(Transient) TObjectPtr<USoundWaveProcedural> Stream;
    TSharedPtr<IVoiceCapture> Input;
    TSharedPtr<IVoiceEncoder> Encoder;
    TSharedPtr<IVoiceDecoder> Decoder;
    TArray<int16> Samples;
    TArray<TWeakObjectPtr<ATinyCharacter>> Excluded;
    int32 Gain=100,Volume=80;
    bool bLoaded=false,bMuted=false,bPanel=false,bBlocked=false,bUnavailable=false;
    bool bRequested=false;
    uint16 OutSequence=0,LastSequence=0,ServerSequence=0;
    double LastSignal=-10.,LastPacket=-10.,NextTrace=0.,LastForward=-10.;
    double Budget=4.;
    float Peak=0.f;
#if !UE_BUILD_SHIPPING
    float TestAge=0.f;
    int32 Sent=0,Verified=0,Queued=0;
    bool bConsumed=false;
#endif

    void Controls(ATinyController* PC,ATinyCharacter* Hero);
    void Capture(ATinyController* PC,ATinyCharacter* Hero);
    void Transmit();
    void StopInput();
    void Silence();
    void Receive(ATinyCharacter* Source,ATinyCharacter* Listener,uint16 Sequence,const TArray<uint8>& Packet,int32 Loudness);
    void Mix(ATinyCharacter* Source,ATinyCharacter* Listener,int32 Loudness,double Now);
};
