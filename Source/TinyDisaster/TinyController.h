#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "HideoutData.h"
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
    using APlayerController::InputKey;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    FKey Binding(FKey Logical) const;
    FString KeyText(FKey Logical) const;
    bool Reassign(FKey Logical,FKey Physical,bool Save=true);
    void ResetControls(bool Save=true);
    void LoadControls();
    UPROPERTY() TObjectPtr<UTinyMenu> Menu;
    UPROPERTY() TObjectPtr<UExpeditionProfile> Profile;
    UPROPERTY() TObjectPtr<UExpeditionProfile> LocalBook;
    UPROPERTY() TObjectPtr<class AHideoutScene> ShelterScene;
    UPROPERTY() TObjectPtr<class USceneCaptureComponent2D> Display;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Sample;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mannequin;
    UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> Preview;
    FGuid Visitor;
    int PinnedSite=INDEX_NONE;
    void ScanSites();
    int32 LastShelter=-1, LastSample=-1;
    int32 Page=5, Row=0, HoverAction=-1;
    bool bTransacting=false;
    double NextScan=0.,NextCapture=0.,ReceiptAt=0.;
    uint8 Receipt=0;
    UFUNCTION(Server,Reliable) void ServerIdentify(FGuid Key);
    UFUNCTION(Server,Reliable) void ServerTrade(int32 Station,int32 Entry,int32 Revision,int32 WorldStage);
    UFUNCTION(Client,Reliable) void ClientJournal(const FExplorerRecord& Record,FGuid WorldId,uint8 Feedback,bool Saved);
    void StorePack(const TArray<uint8>& Items,const TArray<uint8>& Health);
    void CommitRecord(uint8 Feedback);
    void RefreshGear(bool Restore=false);
    void Catalog(int32 Station,TArray<FBenchEntry>& List) const;
    void BaseMenu();
    void MouseDown();
    void Pick(int32 Code);
    void Approve();
    void Previous();
    void Next();
    int ClosestStation() const;
    void HideoutTick();
    void UpdatePreview(const FBenchEntry& Entry);
    void CheckHideout(float Dt);
    void CheckRuns(float Dt);
    int32 BlackoutRound=INDEX_NONE;
    double BlackoutEnd=-1.;
    void CheckGearLab(float Dt);
    void CheckKitchenLan(float Dt);
    void ContractCheck(float Dt);
    void CheckEnergy(float Dt);
    uint8 SelectedMission=10;
    int32 Selection=0;
    bool bSaveError=false;
    bool bSimpleSpider=false;
    void CheckNight(float Dt);
    void Inventory();
    bool InIntro() const {return IntroLeft>0.f;}
    bool SkipIntro();
    float IntroLeft=-1.f;
    bool bGuideOpen=false;
    void GuideToggle();
    void Torch();
    void StruggleLeft();
    void StruggleRight();
    UFUNCTION(Server,Reliable) void ServerStruggle(int32 Key);
    void UpdatePresentation(float Dt);
    UPROPERTY() TObjectPtr<class ACameraActor> FilmCamera;
    UPROPERTY() TObjectPtr<class UAudioComponent> Theme;
    UPROPERTY() TObjectPtr<class UAudioComponent> Pulse;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> TransferAudio;
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> ChamberAudio;
    bool bInChamber=false;
    float PreviousIntro=-1;
    int MusicState=-1;
    bool bFilm=false;
    double NextBeat=0,NextInput=0,MusicUntil=0;
    float Risk=0.f;
    bool bHasPlayedIntro=false;
    void CheckBot(float Dt);
    void CheckWorkshop(float Dt);
    void CheckAfterglow(float Dt);
    UPROPERTY(Transient) TObjectPtr<class AIntroStudio> Studio;
    int32 DotSize=3;
    int32 DotColor=0;
    void CheckPop(float Dt);
    void Slot1(){Quick(0);}
    void Slot2(){Quick(1);}
    void Slot3(){Quick(2);}
    void Slot4(){Quick(3);}
    void Slot5(){Quick(4);}
    void Slot6(){Quick(5);}
    void Slot7(){Quick(6);}
    void Slot8(){Quick(7);}
    void Quick(int Index);
    bool TryPulse(int Index);
    UFUNCTION(Server,Reliable) void ServerPulse(uint8 Key);
    void CursorDown();
    void CursorUp();
    void UseSelection();
    void DropSelection();
    void PassSelection();
    void Navigate(int Step);
    void Left(){Navigate(-1);}
    void Up(){Navigate(-3);}
    void Right(){Navigate(1);}
    void Vertical(){Navigate(3);}
    int32 Hover() const;
    double OpenedAt=0.;
    int32 Drag=-1;
    TWeakObjectPtr<APawn> Initialized;
    void CheckSurvival(float Dt);
    void CheckTeamGear(float Dt);
    void CheckGear(float Dt);
    bool bEnglish=false;
    void SetEnglish(bool Enabled);
    FString L(const TCHAR* Ru,const TCHAR* En) const {return FString(bEnglish?En:Ru);}
    bool bAdminPanel=false,bCleanView=false,bHostFlight=false;
    UPROPERTY(Transient) TObjectPtr<class ACameraActor> ScoutCamera;
    int32 AdminRound=-1;
    float SavedFlySpeed=0.f;
    bool AdminKey(FKey Key,EInputEvent Event);
    void AdminTick(float Dt);
    void EndFlight();
    void CheckAdmin(float Dt);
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
    TMap<FKey,FKey> Bindings;
    void SaveControls();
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
    void CheckKitchen(float Dt);
    void CheckRelease(float Dt);
    void CheckHouse(float Dt);
};

UCLASS()
class TINYDISASTER_API ATinyHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void DrawHideout(ATinyController* PC,class ATinyCharacter* Hero);
    void DrawPack(ATinyController* PC,class ATinyCharacter* Hero);
};
