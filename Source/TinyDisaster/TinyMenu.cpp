#include "TinyMenu.h"
#include "TinyController.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Brushes/SlateColorBrush.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Text/STextBlock.h"

namespace TDMenu
{
    const FLinearColor Paper(.98f,.94f,.84f);
    const FLinearColor Muted(.66f,.65f,.60f);
    const FLinearColor Amber(1.f,.56f,.115f);
    const FLinearColor Ink(.014f,.013f,.012f);

    static FSlateFontInfo Font(float Size, bool Bold = false)
    {
        return FCoreStyle::GetDefaultFontStyle(Bold ? TEXT("Bold") : TEXT("Regular"),Size);
    }

    static TSharedRef<STextBlock> Label(const FString& Text,float Size,FLinearColor Color=Paper,bool Bold=false)
    {
        return SNew(STextBlock).Font(Font(Size,Bold)).ColorAndOpacity(Color).Text(FText::FromString(Text));
    }

    static const FButtonStyle* ButtonStyle(bool Primary)
    {
        static const FButtonStyle Solid = FButtonStyle()
            .SetNormal(FSlateColorBrush(Amber))
            .SetHovered(FSlateColorBrush(FLinearColor(1.f,.71f,.25f)))
            .SetPressed(FSlateColorBrush(FLinearColor(.82f,.35f,.03f)));
        static const FButtonStyle Quiet = FButtonStyle()
            .SetNormal(FSlateColorBrush(FLinearColor(.75f,.68f,.55f,.07f)))
            .SetHovered(FSlateColorBrush(FLinearColor(.92f,.78f,.57f,.22f)))
            .SetPressed(FSlateColorBrush(FLinearColor(.92f,.78f,.57f,.13f)));
        return Primary ? &Solid : &Quiet;
    }

    // Darken only the reading area, leaving the room and its natural lighting visible.
    class SShade final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SShade) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

        virtual int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,
            FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
        {
            const float Width = Geo.GetLocalSize().X;
            TArray<FSlateGradientStop> Stops;
            Stops.Emplace(FVector2f(0,0), FLinearColor(.009f,.011f,.014f,.96f));
            Stops.Emplace(FVector2f(FMath::Min(500.f,Width*.6f),0), FLinearColor(.011f,.013f,.016f,.83f));
            Stops.Emplace(FVector2f(FMath::Min(1050.f,Width),0), FLinearColor(.011f,.013f,.016f,.04f));
            FSlateDrawElement::MakeGradient(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Stops),Orient_Vertical);
            return Layer;
        }
    };

    class SRuler final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SRuler) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&) {}
        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(260,14); }
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,
            FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
        {
            const float Step = Geo.GetLocalSize().X / 50.f;
            for (int32 I=0; I<=50; ++I)
            {
                const bool Major = (I%10)==0;
                const float Height = Major ? 14.f : (I%5==0 ? 9.f : 5.f);
                TArray<FVector2f> Points{FVector2f(I*Step,14-Height),FVector2f(I*Step,14)};
                FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Points),
                    ESlateDrawEffect::None,Major ? Amber : FLinearColor(1.f,.78f,.42f,.52f),true,Major ? 2.f : 1.f);
            }
            return Layer;
        }
    };

    enum class EPage : uint8 { Main, Join, Options, Controls };

    class SFieldMenu final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFieldMenu) {}
            SLATE_ARGUMENT(ATinyController*, Controller)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            PC = Args._Controller;
            ChildSlot
            [
                SNew(SOverlay)
                + SOverlay::Slot()[ SNew(SShade) ]
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(70,30,20,30)
                [
                    SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                    .HAlign(HAlign_Left).VAlign(VAlign_Center)
                    [
                        SNew(SBox).WidthOverride(415)
                        [
                            SAssignNew(List,SVerticalBox)
                        ]
                    ]
                ]
            ];
            Show(EPage::Main);
        }

    private:
        TWeakObjectPtr<ATinyController> PC;
        TSharedPtr<SVerticalBox> List;
        float Fov=90.f, Volume=.8f, MousePercent=100.f;
        int32 Level=2;
        FString Address;

        void Row(TSharedRef<SWidget> Widget,float Gap=0.f)
        {
            List->AddSlot().AutoHeight().Padding(0,Gap,0,0)[ Widget ];
        }

        void Button(const FString& Text,TFunction<void(ATinyController&)> Action,bool Primary=false)
        {
            Row(SNew(SBox).HeightOverride(50)
                [
                    SNew(SButton).ButtonStyle(ButtonStyle(Primary))
                    .ContentPadding(FMargin(19,0)).HAlign(HAlign_Fill).VAlign(VAlign_Center)
                    .OnClicked_Lambda([this,Action]()
                    {
                        if (ATinyController* C = PC.Get())
                        {
                            C->Click();
                            Action(*C);
                        }
                        return FReply::Handled();
                    })
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                        [ Label(Text,16,Primary ? Ink : Paper,true) ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [ Label(Primary ? TEXT("›") : TEXT(""),21,Ink,true) ]
                    ]
                ],6);
        }

        void Heading(const FString& Title)
        {
            Row(Label(Title,30,Paper,true),9);
        }

        void Back()
        {
            Button(TEXT("Назад"),[this](ATinyController&){ Show(EPage::Main); });
        }

        void Option(const FString& Title,TFunction<FString()> Read,float Value,float Min,float Max,float Step,TFunction<void(float)> Write)
        {
            Row(SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1)[ Label(Title,15) ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(STextBlock).Font(Font(15,true)).ColorAndOpacity(Amber)
                    .Text_Lambda([Read](){ return FText::FromString(Read()); })
                ],20);
            Row(SNew(SBox).HeightOverride(31)
                [
                    SNew(SSlider).MinValue(Min).MaxValue(Max).StepSize(Step).MouseUsesStep(true).Value(Value)
                    .SliderHandleColor(Amber).SliderBarColor(Muted)
                    .OnValueChanged_Lambda([Write](float V){ Write(V); })
                ],4);
        }

        void Options(ATinyController& C)
        {
            Heading(TEXT("Настройки"));
            Fov=C.FOV;
            Volume=C.MasterVolume;
            MousePercent=FMath::RoundToFloat(C.Sensitivity*100.f/.052f);
            Level=FMath::Clamp(C.QualityLevel,0,3);
            Option(TEXT("Угол обзора"),[this](){ return FString::Printf(TEXT("%.0f°"),Fov); },
                Fov,70,110,1,[this](float V){ Fov=FMath::RoundToFloat(V); });
            Option(TEXT("Чувствительность мыши"),[this](){ return FString::Printf(TEXT("%.0f %%"),MousePercent); },
                MousePercent,25.f,250.f,5.f,[this](float V){ MousePercent=V; });
            Option(TEXT("Качество графики"),[this]()
                {
                    const TCHAR* Names[] = {TEXT("Низкое"),TEXT("Среднее"),TEXT("Высокое"),TEXT("Эпическое")};
                    return FString(Names[Level]);
                },Level,0,3,1,[this](float V){ Level=FMath::Clamp(FMath::RoundToInt(V),0,3); });
            Option(TEXT("Громкость"),[this](){ return FString::Printf(TEXT("%.0f %%"),Volume*100.f); },
                Volume,0,1,.01f,[this](float V){ Volume=V; });
            Row(SNew(SBox).HeightOverride(15));
            Button(TEXT("Применить"),[this](ATinyController& Owner)
                {
                    Owner.ApplyPreferences(Fov,Level,Volume,MousePercent*.00052f);
                    Show(EPage::Main);
                },true);
            Back();
        }

        void Join()
        {
            Heading(TEXT("Присоединиться"));
            Row(Label(TEXT("Введите IP-адрес ведущего в вашей\nлокальной сети."),15,Muted),16);
            Row(SNew(SBox).HeightOverride(54)
                [
                    SNew(SEditableTextBox).Text(FText::FromString(Address))
                    .HintText(FText::FromString(TEXT("192.168.1.10"))).MaximumLength(48)
                    .Font(Font(17)).Padding(FMargin(14,8)).SelectAllTextWhenFocused(true)
                    .OnTextChanged_Lambda([this](const FText& Text){ Address=Text.ToString(); })
                    .OnTextCommitted_Lambda([this](const FText& Text,ETextCommit::Type Why)
                    {
                        if (Why==ETextCommit::OnEnter && PC.IsValid()) PC->Join(Text.ToString().TrimStartAndEnd());
                    })
                ],17);
            Button(TEXT("Подключиться"),[this](ATinyController& C){ C.Join(Address.TrimStartAndEnd()); },true);
            Back();
        }

        void Keys()
        {
            Heading(TEXT("Управление"));
            const TCHAR* Rows[][2] = {
                {TEXT("W A S D"),TEXT("Движение")}, {TEXT("Мышь"),TEXT("Обзор")},
                {TEXT("Shift"),TEXT("Бег")}, {TEXT("Пробел"),TEXT("Прыжок / залезть")},
                {TEXT("Ctrl"),TEXT("Присесть")}, {TEXT("V"),TEXT("Сменить камеру")},
                {TEXT("E"),TEXT("Взять / лестница / спасти")}, {TEXT("G"),TEXT("Положить предмет")},
                {TEXT("Tab"),TEXT("Задачи и ориентиры")}, {TEXT("R"),TEXT("Повторить после победы")},
                {TEXT("Удерживать G"),TEXT("Бросить предмет")}, {TEXT("Esc"),TEXT("Меню")}
            };
            for (const auto& Entry : Rows)
            {
                Row(SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().FillWidth(.43f)[ Label(Entry[0],14,Amber,true) ]
                    + SHorizontalBox::Slot().FillWidth(.57f)[ Label(Entry[1],14) ],12);
            }
            Row(SNew(SBox).HeightOverride(18));
            Back();
        }

        void Lobby(ATinyController& C)
        {
            Heading(TEXT("Комната LAN"));
            Row(Label(C.IsRoomHost() ? TEXT("Вы ведущий. Пригласите до трёх друзей.") :
                TEXT("Ведущий скоро начнёт игру."),14,Muted),12);
            for (int32 Slot=0;Slot<4;++Slot)
            {
                Row(SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0,0,24,0)
                    [ Label(FString::Printf(TEXT("0%d"),Slot+1),16,Amber,true) ]
                    + SHorizontalBox::Slot().FillWidth(1)
                    [
                        SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Paper)
                        .Text_Lambda([this,Slot]()
                        {
                            const UWorld* World = PC.IsValid() ? PC->GetWorld() : nullptr;
                            const AGameStateBase* Game = World ? World->GetGameState() : nullptr;
                            if (Game && Game->PlayerArray.IsValidIndex(Slot) && Game->PlayerArray[Slot])
                                return FText::FromString(Game->PlayerArray[Slot]->GetPlayerName().Left(22));
                            return FText::FromString(TEXT("Свободно"));
                        })
                    ],19);
            }
            Row(SNew(SBox).HeightOverride(25));
            if (C.IsRoomHost())
                Button(TEXT("Начать игру"),[](ATinyController& Owner){ Owner.LaunchRoom(); },true);
            Button(TEXT("Покинуть комнату"),[](ATinyController& Owner){ Owner.ReturnToMenu(); });
        }

        void Home(ATinyController& C)
        {
            if (C.Screen==3) { Lobby(C); return; }
            if (C.Screen==2)
            {
                Heading(TEXT("Меню игры"));
                if (C.GetNetMode()!=NM_Standalone)
                    Row(Label(TEXT("Сетевая игра продолжается."),14,Muted),8);
                Button(TEXT("Продолжить"),[](ATinyController& Owner){ Owner.ResumePlay(); },true);
            }
            else
            {
                Row(Label(TEXT("TINY"),60,Paper,true));
                Row(Label(TEXT("DISASTER"),60,Amber,true),-19);
                Row(Label(TEXT("D O M E S T I C    C H A O S"),13,Paper,true));
                Row(SNew(SBox).HeightOverride(26));
                Button(TEXT("Одиночная игра"),[](ATinyController& Owner){ Owner.StartSolo(); },true);
                Button(TEXT("Создать комнату"),[](ATinyController& Owner){ Owner.Host(); });
                Button(TEXT("Присоединиться"),[this](ATinyController&){ Show(EPage::Join); });
            }
            Button(TEXT("Настройки"),[this](ATinyController&){ Show(EPage::Options); });
            Button(TEXT("Управление"),[this](ATinyController&){ Show(EPage::Controls); });
            if (C.Screen==2)
                Button(TEXT("В главное меню"),[](ATinyController& Owner){ Owner.ReturnToMenu(); });
            else
                Button(TEXT("Выйти из игры"),[](ATinyController& Owner){ Owner.Quit(); });
        }

        void Show(EPage Page)
        {
            List->ClearChildren();
            ATinyController* C = PC.Get();
            if (!C) return;
            Row(SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[ SNew(SRuler) ]
                + SHorizontalBox::Slot().AutoWidth().Padding(17,0,0,0)[ Label(TEXT("5 СМ"),12,Amber,true) ]);
            switch (Page)
            {
            case EPage::Join: Join(); break;
            case EPage::Options: Options(*C); break;
            case EPage::Controls: Keys(); break;
            default: Home(*C); break;
            }
            Row(SNew(STextBlock).Font(Font(13)).ColorAndOpacity(Amber).WrapTextAt(410)
                .Text_Lambda([this](){ return PC.IsValid() ? FText::FromString(PC->Notice) : FText::GetEmpty(); }),10);
            Row(Label(TEXT("TINY DISASTER     /     V0.1.0     ALPHA 2"),11,Muted,true),17);
        }
    };
}

TSharedRef<SWidget> UTinyMenu::RebuildWidget()
{
    return SNew(TDMenu::SFieldMenu).Controller(Cast<ATinyController>(GetOwningPlayer()));
}
