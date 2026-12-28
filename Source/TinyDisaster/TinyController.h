#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "TinyController.generated.h"

class UTinyMenu;
class UExpeditionProfile;
class USoundBase;
UCLASS()
class TINYDISASTER_API ATinyController : public APlayerController
{
    GENERATED_BODY()
public:
    ATinyController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void SetupInputComponent() override;
    UPROPERTY() TObjectPtr<UTinyMenu> Menu;
    UPROPERTY() TObjectPtr<UExpeditionProfile> Profile;
    UFUNCTION(Client,Reliable) void ClientReward(int32 Seconds);
    bool bSaveError=false;
    bool bEnglish=false;
    void SetEnglish(bool Enabled);
    FString L(const TCHAR* Ru,const TCHAR* En) const {return FString(bEnglish?En:Ru);}
    bool bPreviewGuide=false;
    int32 Screen=0;
    float FOV=90,MasterVolume=.8f,Sensitivity=.052f;
    int32 QualityLevel=1;
    int32 FrameLimitIndex=1;
    static int32 FrameRateFor(int32 Index)
    {
        static constexpr int32 Rates[]={60,75,90,120,0};
        return Rates[FMath::Clamp(Index,0,4)];
    }
    FString Notice;
    void StartSolo();
    void Host();
    void Join(const FString& Address);
    void ReturnToMenu();
    void ResumePlay();
    void LaunchRoom();
    void ApplyPreferences(float NewFOV,int32 Quality,float Volume,float NewSensitivity,int32 NewFrameLimitIndex);
    bool IsRoomHost() const;
    void Quit();
    void Click();
    void ShowScreen(int32 Index);
    void Escape();
private:
    UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> SoundBank;
    void NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Error);
    void ApplySettings();
    float TimeInGame=0;
    int32 TestStep=0;
    int32 PreviousMask=-1;
    int32 Samples=0;
    float Duration=0;
    void CheckPlay(float Dt);
    void CheckChaos(float Dt);
    void CheckVacuum(float Dt);
    void CheckNetwork(float Dt);
    void CheckRelease(float Dt);
};

UCLASS()
class TINYDISASTER_API ATinyHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
