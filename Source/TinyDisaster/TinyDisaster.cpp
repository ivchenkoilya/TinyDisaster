#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "MoviePlayer.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Layout/SBorder.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

class FTinyDisasterModule final : public FDefaultGameModuleImpl
{
    FDelegateHandle TravelHandle;
public:
    virtual void StartupModule() override
    {
        if(!IsRunningDedicatedServer()&&!IsRunningCommandlet())
            TravelHandle=FCoreUObjectDelegates::PreLoadMap.AddRaw(this,&FTinyDisasterModule::Prepare);
    }
    virtual void ShutdownModule() override
    {
        FCoreUObjectDelegates::PreLoadMap.Remove(TravelHandle);
    }
    void Prepare(const FString& Map)
    {
        if(!Map.Contains(TEXT("LivingRoom"))||!FSlateApplication::IsInitialized()||!IsMoviePlayerEnabled()||!GetMoviePlayer())return;
        bool En=false;
        GConfig->GetBool(TEXT("Tiny.Disaster"),TEXT("English"),En,GGameUserSettingsIni);
#if !UE_BUILD_SHIPPING
        if(FParse::Param(FCommandLine::Get(),TEXT("TDEnglish")))En=true;
#endif
        FLoadingScreenAttributes Attr;
        Attr.bAutoCompleteWhenLoadingCompletes=true;
        Attr.MinimumLoadingScreenDisplayTime=.75f;
        Attr.bMoviesAreSkippable=false;
        const FLinearColor Gold(1,.56f,.125f);
        Attr.WidgetLoadingScreen=SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(.009f,.012f,.013f,1))
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                [ SNew(STextBlock).Text(FText::FromString(TEXT("TINY DISASTER"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",31)).ColorAndOpacity(FLinearColor(.98f,.92f,.81f)) ]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,5,0,33)
                [ SNew(STextBlock).Text(FText::FromString(TEXT("T H E    B E G I N N I N G"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",11)).ColorAndOpacity(Gold) ]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                [ SNew(SThrobber).NumPieces(5) ]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,22,0,0)
                [ SNew(STextBlock).Text(FText::FromString(En?TEXT("Loading the living room…"):TEXT("Загружаем гостиную…"))).Font(FCoreStyle::GetDefaultFontStyle("Regular",14)).ColorAndOpacity(FLinearColor(.68f,.67f,.62f)) ]
            ];
        GetMoviePlayer()->SetupLoadingScreen(Attr);
        UE_LOG(LogTemp,Display,TEXT("TD loading screen prepared lang=%s"),En?TEXT("en"):TEXT("ru"));
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FTinyDisasterModule, TinyDisaster, "TinyDisaster");
