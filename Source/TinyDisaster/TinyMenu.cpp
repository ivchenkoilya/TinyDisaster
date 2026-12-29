#include "TinyMenu.h"
#include "HAL/PlatformApplicationMisc.h"
#include "TinyController.h"
#include "TinyMode.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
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
    const FLinearColor Paper(1.f,.938f,.83f);
    const FLinearColor Muted(.60f,.63f,.78f);
    const FLinearColor Iris(.46f,.61f,1.f);
    const FLinearColor Ember(1.f,.332f,.135f);
    const FLinearColor Ink(.009f,.007f,.025f);
    constexpr float PanelWidth = 470.f;

    static FSlateFontInfo Font(float Size,const TCHAR* Face=TEXT("Regular"),int32 Tracking=0)
    {
        FSlateFontInfo Info=FCoreStyle::GetDefaultFontStyle(Face,Size);
        Info.LetterSpacing=Tracking;
        return Info;
    }

    static TSharedRef<STextBlock> Label(const FString& Text,float Size,FLinearColor Color=Paper,
        const TCHAR* Face=TEXT("Regular"),int32 Tracking=0)
    {
        return SNew(STextBlock).Font(Font(Size,Face,Tracking)).ColorAndOpacity(Color).Text(FText::FromString(Text));
    }

    static const FButtonStyle* ButtonStyle(bool Primary)
    {
        static const FButtonStyle Solid = FButtonStyle()
            .SetNormal(FSlateColorBrush(Ember))
            .SetHovered(FSlateColorBrush(FLinearColor(1.f,.707f,.23f)))
            .SetPressed(FSlateColorBrush(FLinearColor(.85f,.40f,.04f)))
            .SetPressedPadding(FMargin(0,2,0,0));
        static const FButtonStyle Quiet = FButtonStyle()
            .SetNormal(FSlateColorBrush(FLinearColor(.21f,.23f,.46f,.23f)))
            .SetHovered(FSlateColorBrush(FLinearColor(.42f,.43f,.84f,.38f)))
            .SetPressed(FSlateColorBrush(FLinearColor(.28f,.24f,.55f,.51f)))
            .SetPressedPadding(FMargin(0,2,0,0));
        return Primary ? &Solid : &Quiet;
    }

    // Preserve the perspective and light on the live room. Match the fade to the scaled journal.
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
            const float Width=Geo.GetLocalSize().X, Height=Geo.GetLocalSize().Y;
            const float Edge=FMath::Min(Width*.88f,558.f*FMath::Min(1.f,Height/840.f));
            TArray<FSlateGradientStop> Stops;
            Stops.Emplace(FVector2f(0,0),FLinearColor(.008f,.006f,.019f,.98f));
            Stops.Emplace(FVector2f(Edge*.64f,0),FLinearColor(.008f,.006f,.019f,.93f));
            Stops.Emplace(FVector2f(Edge,0),FLinearColor(.013f,.012f,.042f,.82f));
            Stops.Emplace(FVector2f(FMath::Min(Width,Edge*1.58f),0),FLinearColor(.013f,.012f,.042f,.20f));
            Stops.Emplace(FVector2f(Width,0),FLinearColor(.013f,.012f,.042f,.0f));
            FSlateDrawElement::MakeGradient(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Stops),Orient_Vertical);
            return Layer;
        }
    };

    // All marks are native Slate strokes, drawn at display resolution.
    enum class EMark : uint8 { Compass, Route, Scale, Start, Team, Enter, Sliders, Keys, Exit, Back, Check, Next };

    class SSketch final : public SLeafWidget
    {
        EMark Mark=EMark::Compass;
        FLinearColor Tint=Ember;
    public:
        SLATE_BEGIN_ARGS(SSketch) : _Symbol(EMark::Compass), _Color(Ember) {}
            SLATE_ARGUMENT(EMark, Symbol)
            SLATE_ARGUMENT(FLinearColor, Color)
        SLATE_END_ARGS()
        void Construct(const FArguments& A)
        {
            Mark=A._Symbol;
            Tint=A._Color;
            SetVisibility(EVisibility::HitTestInvisible);
        }
        virtual FVector2D ComputeDesiredSize(float) const override
        {
            if(Mark==EMark::Scale)return FVector2D(120,16);
            if(Mark==EMark::Route)return FVector2D(224,70);
            if(Mark==EMark::Compass)return FVector2D(34,34);
            return FVector2D(24,24);
        }
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry& Geo,const FSlateRect&,
            FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool) const override
        {
            using P=FVector2f;
            const FLinearColor Color=Tint*Style.GetColorAndOpacityTint();
            auto Stroke=[&](TArray<P> Points,float Weight=1.8f,float Opacity=1.f)
            {
                FLinearColor C=Color;
                C.A*=Opacity;
                FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Points),ESlateDrawEffect::None,C,true,Weight);
            };
            auto Ring=[&](float X,float Y,float Radius)
            {
                TArray<P> Loop;
                for(int32 I=0;I<=28;++I)
                {
                    float T=I*2.f*PI/28.f;
                    Loop.Emplace(X+Radius*FMath::Cos(T),Y+Radius*FMath::Sin(T));
                }
                Stroke(MoveTemp(Loop),1.6f);
            };
            switch(Mark)
            {
            case EMark::Scale:
                for(int32 I=0;I<=50;++I)
                {
                    const float X=I*Geo.GetLocalSize().X/50.f;
                    const bool Major=I%10==0;
                    Stroke({P(X,15),P(X,Major?0.f:(I%5==0?5.f:10.f))},Major?2.f:1.f,Major?1.f:.56f);
                }
                break;
            case EMark::Compass:
                Ring(17,17,13);
                Stroke({P(17,0),P(17,7)}); Stroke({P(17,27),P(17,34)});
                Stroke({P(0,17),P(7,17)}); Stroke({P(27,17),P(34,17)});
                Stroke({P(11,24),P(14,14),P(23,10),P(20,20),P(11,24),P(23,10)},1.6f);
                break;
            case EMark::Route:
            {
                // A loop of dotted trail ending at a folded paper plane.
                Stroke({P(3,48),P(12,59)},2.4f); Stroke({P(2,58),P(13,49)},2.4f);
                const P Path[]={P(21,50),P(47,8),P(119,18),P(95,47),
                    P(70,76),P(54,22),P(98,38),P(125,48),P(132,63),P(164,38)};
                for(int32 I=0;I<9;I+=3)
                {
                    auto At=[&](float T)
                    {
                        const float U=1-T;
                        return Path[I]*(U*U*U)+Path[I+1]*(3*U*U*T)+Path[I+2]*(3*U*T*T)+Path[I+3]*(T*T*T);
                    };
                    for(int32 K=0;K<10;++K)Stroke({At(K*.1f),At(K*.1f+.052f)},1.8f,.78f);
                }
                Stroke({P(153,26),P(216,6),P(192,54),P(181,37),P(169,45),P(171,30),P(153,26)},2.2f);
                Stroke({P(171,30),P(216,6),P(181,37)},1.7f);
                break;
            }
            case EMark::Start:
                Stroke({P(5,22),P(5,2),P(20,2),P(16,7),P(20,12),P(5,12)});break;
            case EMark::Team:
                Ring(9,7,4);Stroke({P(2,21),P(2,18),P(4,15),P(7,14),P(12,14),P(15,16),P(16,21),P(2,21)});
                Stroke({P(16,4),P(19,5),P(20,8),P(19,10),P(16,11)});
                Stroke({P(18,14),P(21,16),P(22,20),P(19,20)});break;
            case EMark::Enter:
                Stroke({P(13,3),P(21,3),P(21,21),P(13,21)});
                Stroke({P(2,12),P(15,12)});Stroke({P(9,6),P(15,12),P(9,18)});break;
            case EMark::Exit:
                Stroke({P(11,3),P(3,3),P(3,21),P(11,21)});
                Stroke({P(9,12),P(22,12)});Stroke({P(16,6),P(22,12),P(16,18)});break;
            case EMark::Sliders:
                for(int32 I=0;I<3;++I)
                {
                    const float Y=5.f+I*7.f,X=I==1?16.f:8.f;
                    Stroke({P(2,Y),P(X-2,Y)}); Ring(X,Y,2.3f); Stroke({P(X+2,Y),P(22,Y)});
                }
                break;
            case EMark::Keys:
                Stroke({P(1,5),P(23,5),P(23,19),P(1,19),P(1,5)});
                for(int32 I=5;I<=20;I+=5)Stroke({P(I,9),P(I,11)},2.1f);
                Stroke({P(6,15),P(18,15)});break;
            case EMark::Back:
                Stroke({P(10,5),P(3,12),P(10,19)});Stroke({P(3,12),P(21,12)});break;
            case EMark::Check: Stroke({P(2,12),P(9,19),P(22,5)},2.5f);break;
            case EMark::Next: Stroke({P(9,6),P(15,12),P(9,18)},2.f);break;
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
            PC=Args._Controller;
            ChildSlot
            [
                SNew(SOverlay)
                + SOverlay::Slot()[ SNew(SShade) ]
                + SOverlay::Slot().Padding(0,14)
                [
                    SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                    .HAlign(HAlign_Left).VAlign(VAlign_Center)
                    [
                        SNew(SBox).WidthOverride(PanelWidth+100).HeightOverride(812).Padding(FMargin(84,0,16,0))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()[ SAssignNew(Header,SHorizontalBox) ]
                            + SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)[ SAssignNew(List,SVerticalBox) ]
                            + SVerticalBox::Slot().AutoHeight()[ SAssignNew(Footer,SVerticalBox) ]
                        ]
                    ]
                ]
            ];
            Show(EPage::Main);
        }

#if !UE_BUILD_SHIPPING
        void CheckPage(int32 Page){Show(static_cast<EPage>(FMath::Clamp(Page,0,3)));}
#endif
        bool BackToMain()
        {
            if(Current==EPage::Main || !PC.IsValid())return false;
            PC->Notice.Reset();
            Show(EPage::Main);
            return true;
        }

        virtual bool SupportsKeyboardFocus() const override { return true; }

        virtual FReply OnPreviewKeyDown(const FGeometry& Geo,const FKeyEvent& Event) override
        {
            if(!Waiting.IsValid())return SCompoundWidget::OnPreviewKeyDown(Geo,Event);
            if(!Event.IsRepeat())Capture(Event.GetKey());
            return FReply::Handled();
        }
        virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geo,const FPointerEvent& Event) override
        {
            if(!Waiting.IsValid())return SCompoundWidget::OnPreviewMouseButtonDown(Geo,Event);
            const FKey K=Event.GetEffectingButton();
            Capture(K==EKeys::LeftMouseButton?EKeys::Escape:K);
            return FReply::Handled();
        }

        // The preview sits directly over the live background in the same scale as the HUD.
        virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& Geo,const FSlateRect& Clip,
            FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const override
        {
            const int32 Top=SCompoundWidget::OnPaint(Args,Geo,Clip,Out,Layer,Style,Enabled);
            if(Current!=EPage::Options)return Top;
            const FVector2f Size=Geo.GetLocalSize();
            const FVector2f At(Size.X*.711f,Size.Y*.5f);
            const float Unit=FMath::Min(Size.X/1080.f,Size.Y/1000.f);
            const auto Rectangle=[&](int Delta,FVector2f P,FVector2f D,const FSlateBrush* Brush,FLinearColor Color)
            {
                FSlateDrawElement::MakeBox(Out,Top+Delta,Geo.ToPaintGeometry(D,FSlateLayoutTransform(P)),Brush,ESlateDrawEffect::None,Color);
            };
            static const FSlateRoundedBoxBrush Round(FLinearColor::White,90.f);
            static const FSlateColorBrush Bar(FLinearColor::White);
            for(int X:{-1,1})for(int Y:{-1,1})
            {
                const auto Corner=At+FVector2f(X*58.f,Y*40.f)*Unit;
                Rectangle(1,Corner+FVector2f(X>0?-12.f:0.f,0)*Unit,FVector2f(13.f,1.5f)*Unit,&Bar,Paper);
                Rectangle(1,Corner+FVector2f(0,Y>0?-12.f:0.f)*Unit,FVector2f(1.5f,13.f)*Unit,&Bar,Paper);
            }
            if(Dot>0)
            {
                const FVector2f R(Dot*Unit,Dot*Unit);
                const auto Outer=R+FVector2f(Unit,Unit);
                Rectangle(2,At-Outer,Outer*2.f,&Round,Ink);
                Rectangle(3,At-R,R*2.f,&Round,Tint==2?FLinearColor(.4f,.63f,1.f):Tint==1?FLinearColor(1.f,.365f,.136f):FLinearColor(1.f,.95f,.85f));
            }
            return Top+3;
        }

        virtual void Tick(const FGeometry& Geo,double Now,float Dt) override
        {
            SCompoundWidget::Tick(Geo,Now,Dt);
            if(Progress>=1.f)return;
            Progress=FMath::Min(1.f,Progress+FMath::Min(Dt,.05f)*4.2f);
            const float Fade=1.f-FMath::Square(1.f-Progress);
            List->SetRenderOpacity(Fade);
            List->SetRenderTransform(TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(-18.f*(1.f-Fade),0))));
        }

    private:
        TWeakObjectPtr<ATinyController> PC;
        TSharedPtr<SVerticalBox> List,Footer;
        TSharedPtr<SHorizontalBox> Header;
        EPage Current=EPage::Main;
        float Progress=0.f;
        int32 FrameLimit=1;
        float Fov=90.f,Volume=.8f,MousePercent=100.f;
        int32 Level=2;
        bool SimpleSpider=false;
        int Dot=3, Tint=0;
        FString Address;

        FString L(const TCHAR* Ru,const TCHAR* En) const
        {
            return PC.IsValid()?PC->L(Ru,En):FString();
        }

        void Row(TSharedRef<SWidget> Widget,float Gap=0.f)
        {
            List->AddSlot().AutoHeight().Padding(0,Gap,0,0)[ Widget ];
        }

        void Button(EMark Symbol,const FString& Text,TFunction<void(ATinyController&)> Action,bool Primary=false,float Gap=6.f)
        {
            Row(SNew(SBox).HeightOverride(Primary?64:52)
                [
                    SNew(SButton).ButtonStyle(ButtonStyle(Primary))
                    .ContentPadding(FMargin(19,0)).HAlign(HAlign_Fill).VAlign(VAlign_Center)
                    .OnClicked_Lambda([this,Action]()
                    {
                        if(ATinyController* C=PC.Get())
                        {
                            C->Click();
                            Action(*C);
                        }
                        return FReply::Handled();
                    })
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,18,0)
                        [ SNew(SSketch).Symbol(Symbol).Color(Primary?Ink:Iris) ]
                        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                        [ Label(Text,Primary?18:16,Primary?Ink:Paper,Primary?TEXT("Bold"):TEXT("Medium")) ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [ SNew(SSketch).Symbol(EMark::Next).Color(Primary?Ink:Muted) ]
                    ]
                ],Gap);
        }

        void Frame(ATinyController& C)
        {
            Header->ClearChildren();
            Header->AddSlot().AutoWidth().VAlign(VAlign_Center)[ SNew(SSketch).Symbol(EMark::Compass) ];
            Header->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(13,0)
                [ Label(L(TEXT("ЭКСПЕДИЦИЯ"),TEXT("EXPEDITION")),11,Iris,TEXT("Bold"),145) ];
            for(bool English : {false,true})
            {
                const bool Active=C.bEnglish==English;
                Header->AddSlot().AutoWidth().Padding(3,0,0,0)
                [
                    SNew(SBox).WidthOverride(53).HeightOverride(36)
                    [
                        SNew(SButton).ButtonStyle(ButtonStyle(Active))
                        .HAlign(HAlign_Center).VAlign(VAlign_Center)
                        .OnClicked_Lambda([this,English]()
                        {
                            if(PC.IsValid() && PC->bEnglish!=English)
                            {
                                PC->Click();
                                PC->SetEnglish(English);
                                Show(Current);
                            }
                            return FReply::Handled();
                        })
                        [ Label(English?TEXT("EN"):TEXT("RU"),12,Active?Ink:Paper,TEXT("Bold")) ]
                    ]
                ];
            }
            Footer->ClearChildren();
            Footer->AddSlot().AutoHeight()
            [
                SNew(SBox).HeightOverride(54).VAlign(VAlign_Center)
                [
                    SNew(STextBlock).Font(Font(13,TEXT("Medium"))).ColorAndOpacity(Ember).WrapTextAt(PanelWidth)
                    .Text_Lambda([this](){ return PC.IsValid()?FText::FromString(PC->Notice):FText::GetEmpty(); })
                ]
            ];
            const int32 Count=C.Profile?C.Profile->Completed:0;
            Footer->AddSlot().AutoHeight()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1)
                [ Label(L(TEXT("ЗАВЕРШЕНО ЭКСПЕДИЦИЙ  "),TEXT("EXPEDITIONS COMPLETED  "))+FString::Printf(TEXT("%02d"),Count),
                        10,Muted,TEXT("Bold"),80) ]
                + SHorizontalBox::Slot().AutoWidth()[ Label(TEXT("V0.9.1"),10,Muted,TEXT("Bold"),90) ]
            ];
        }

        void Ruler(bool Full)
        {
            Row(SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,18,0)
                [ Label(Full?TEXT("AFTER DARK"):TEXT("TINY DISASTER"),Full?14:12,Paper,TEXT("Bold"),200) ]
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[ SNew(SSketch).Symbol(EMark::Scale) ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0,0,0)
                [ Label(L(TEXT("5 СМ"),TEXT("5 CM")),11,Ember,TEXT("Bold"),60) ],Full?9:0);
        }

        void Heading(const FString& Title)
        {
            Ruler(false);
            Row(Label(Title,36,Paper,TEXT("Black"),-15),14);
        }

        void Back()
        {
            Button(EMark::Back,L(TEXT("Назад"),TEXT("Back")),[this](ATinyController&){ BackToMain(); });
        }

        void Option(const FString& Title,TFunction<FString()> Read,float Value,float Min,float Max,float Step,TFunction<void(float)> Write)
        {
            Row(SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1)[ Label(Title,14) ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(STextBlock).Font(Font(15,TEXT("Bold"))).ColorAndOpacity(Ember)
                    .Text_Lambda([Read](){ return FText::FromString(Read()); })
                ],12);
            Row(SNew(SBox).HeightOverride(24)
                [
                    SNew(SSlider).MinValue(Min).MaxValue(Max).StepSize(Step).MouseUsesStep(true).Value(Value)
                    .SliderHandleColor(Ember).SliderBarColor(Muted)
                    .OnValueChanged_Lambda([Write](float V){ Write(V); })
                ],4);
        }

        void Options()
        {
            Heading(L(TEXT("Настройки"),TEXT("Settings")));
            Row(Label(L(TEXT("Качество графики"),TEXT("Graphics quality")),15),23);
            const FString Names[]={L(TEXT("Низкое"),TEXT("Low")),L(TEXT("Среднее"),TEXT("Medium")),
                L(TEXT("Высокое"),TEXT("High")),L(TEXT("Эпическое"),TEXT("Epic"))};
            auto Presets=SNew(SHorizontalBox);
            for(int32 I=0;I<4;++I)
            {
                Presets->AddSlot().FillWidth(1).Padding(I?4:0,0,0,0)
                [
                    SNew(SBox).HeightOverride(43)
                    [
                        SNew(SButton).ButtonStyle(ButtonStyle(Level==I))
                        .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(0))
                        .OnClicked_Lambda([this,I]()
                        {
                            if(PC.IsValid() && Level!=I)
                            {
                                PC->Click();
                                Level=I;
                                Show(Current,false);
                            }
                            return FReply::Handled();
                        })
                        [ Label(Names[I],13,Level==I?Ink:Paper,TEXT("Bold")) ]
                    ]
                ];
            }
            Row(Presets,10);
            Option(L(TEXT("Лимит кадров"),TEXT("Frame limit")),[this]()
                {
                    const int32 Rate=ATinyController::FrameRateFor(FrameLimit);
                    return Rate?FString::Printf(TEXT("%d FPS"),Rate):L(TEXT("Без лимита"),TEXT("Unlimited"));
                },float(FrameLimit),0,4,1,[this](float V){ FrameLimit=FMath::RoundToInt(V); });
            Option(L(TEXT("Угол обзора"),TEXT("Field of view")),[this](){ return FString::Printf(TEXT("%.0f°"),Fov); },
                Fov,70,110,1,[this](float V){ Fov=FMath::RoundToFloat(V); });
            Option(L(TEXT("Чувствительность мыши"),TEXT("Mouse sensitivity")),
                [this](){ return FString::Printf(TEXT("%.0f %%"),MousePercent); },
                MousePercent,25.f,250.f,5.f,[this](float V){ MousePercent=V; });
            Option(L(TEXT("Общая громкость"),TEXT("Master volume")),[this](){ return FString::Printf(TEXT("%.0f %%"),Volume*100.f); },
                Volume,0,1,.01f,[this](float V){ Volume=V; });
            Option(L(TEXT("Размер точки"),TEXT("Dot radius")),[this](){return Dot?FString::FromInt(Dot):L(TEXT("Выкл"),TEXT("Off"));},
                Dot,0,7,1,[this](float V){Dot=FMath::RoundToInt(V);});
            Option(L(TEXT("Цвет прицела"),TEXT("Reticle colour")),[this]()
                {return Tint==1?L(TEXT("Коралл"),TEXT("Coral")):Tint==2?L(TEXT("Голубой"),TEXT("Sky blue")):L(TEXT("Белый"),TEXT("White"));},
                Tint,0,2,1,[this](float V){Tint=FMath::RoundToInt(V);});
            Option(L(TEXT("Упростить вид пауков"),TEXT("Simplify spiders")),[this]()
                {return SimpleSpider?L(TEXT("Да"),TEXT("On")):L(TEXT("Нет"),TEXT("Off"));},
                SimpleSpider?1.f:0.f,0,1,1,[this](float V){SimpleSpider=V>.5f;});
            Button(EMark::Check,L(TEXT("Применить"),TEXT("Apply")),[this](ATinyController& Owner)
                {
                    Owner.bSimpleSpider=SimpleSpider;Owner.DotSize=Dot;Owner.DotColor=Tint;
                    Owner.ApplyPreferences(Fov,Level,Volume,MousePercent*.00052f,FrameLimit);
                    Show(EPage::Main);
                },true,32);
            Back();
        }

        void Join()
        {
            Heading(L(TEXT("Присоединиться"),TEXT("Join an expedition")));
            Row(Label(L(TEXT("Вставьте код ведущего из вашей сети."),TEXT("Paste the host’s code from your network.")),14,Muted),14);
            Row(SNew(SBox).HeightOverride(56)
                [
                    SNew(SEditableTextBox).Text(FText::FromString(Address))
                    .HintText(FText::FromString(TEXT("TD-…"))).MaximumLength(48)
                    .Font(Font(17)).Padding(FMargin(14,8)).SelectAllTextWhenFocused(true)
                    .OnTextChanged_Lambda([this](const FText& Text){ Address=Text.ToString(); })
                    .OnTextCommitted_Lambda([this](const FText& Text,ETextCommit::Type Why)
                    {
                        if(Why==ETextCommit::OnEnter && PC.IsValid())PC->Join(Text.ToString().TrimStartAndEnd());
                    })
                ],18);
            Button(EMark::Enter,L(TEXT("Подключиться"),TEXT("Connect")),
                [this](ATinyController& C){ C.Join(Address.TrimStartAndEnd()); },true,28);
            Back();
        }

        FKey Waiting;
        FString BindNote;
        void Capture(FKey K)
        {
            if(!PC.IsValid())return;
            if(K!=EKeys::Escape && !PC->Reassign(Waiting,K))
            {
                BindNote=L(TEXT("Клавиша занята системой. Выберите другую."),TEXT("Reserved key. Try another."));
                return;
            }
            BindNote=K==EKeys::Escape?FString():L(TEXT("Назначение сохранено"),TEXT("Binding saved"));
            Waiting=FKey();
            FSlateApplication::Get().SetUserFocusToGameViewport(0);
        }
        void Keys()
        {
            Heading(L(TEXT("Управление"),TEXT("Controls")));
            struct FAction{FKey Key;const TCHAR* Ru;const TCHAR* En;};
            const FAction Rows[]={
                {EKeys::W,TEXT("Вперёд / вверх"),TEXT("Forward / up")},
                {EKeys::S,TEXT("Назад / вниз"),TEXT("Back / down")},
                {EKeys::A,TEXT("Влево"),TEXT("Left")},
                {EKeys::D,TEXT("Вправо"),TEXT("Right")},
                {EKeys::LeftShift,TEXT("Бег"),TEXT("Sprint")},
                {EKeys::LeftControl,TEXT("Присесть"),TEXT("Crouch")},
                {EKeys::SpaceBar,TEXT("Прыжок / хват"),TEXT("Jump / grip")},
                {EKeys::LeftAlt,TEXT("Осмотр"),TEXT("Look around")},
                {EKeys::V,TEXT("Вид / лестница"),TEXT("View / climb")},
                {EKeys::E,TEXT("Действие"),TEXT("Interact")},
                {EKeys::G,TEXT("Бросок"),TEXT("Throw")},
                {EKeys::F,TEXT("Фонарик"),TEXT("Flashlight")},
                {EKeys::H,TEXT("Нести друга"),TEXT("Carry ally")},
                {EKeys::R,TEXT("Повтор / сдаться"),TEXT("Retry / give up")},
                {EKeys::CapsLock,TEXT("Задание"),TEXT("Objective")},
                {EKeys::Tab,TEXT("Рюкзак"),TEXT("Backpack")},
                {EKeys::Q,TEXT("Убежище / передать"),TEXT("Hideout / give")},
                {EKeys::X,TEXT("Выбросить"),TEXT("Discard")}
            };
            Row(Label(L(TEXT("Нажмите действие, затем клавишу. Занятые поменяются местами."),TEXT("Select an action, then a key. Assigned keys swap places.")),11,Muted),12);
            for(int32 I=0;I<9;++I)
            {
                auto Line=SNew(SHorizontalBox);
                for(int32 J=0;J<2;++J)
                {
                    const auto Action=Rows[I+J*9];
                    const FKey K=Action.Key;
                    Line->AddSlot().FillWidth(1.f).Padding(J?5:0,0,J?0:5,0)
                    [
                        SNew(SButton).ButtonStyle(ButtonStyle(false)).ContentPadding(FMargin(9,0)).HAlign(HAlign_Fill)
                        .OnClicked_Lambda([this,K](){
                            Waiting=K;
                            BindNote=L(TEXT("Нажмите клавишу. Esc отменяет выбор."),TEXT("Press a key. Esc cancels."));
                            return FReply::Handled().SetUserFocus(SharedThis(this),EFocusCause::SetDirectly);
                        })
                        [
                            SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                            [Label(L(Action.Ru,Action.En),12,Paper)]
                            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                            [SNew(STextBlock).Font(Font(12,TEXT("Bold"))).ColorAndOpacity(Ember)
                                .Text_Lambda([this,K](){return FText::FromString(Waiting==K?TEXT("…"):PC.IsValid()?PC->KeyText(K):FString());})]
                        ]
                    ];
                }
                Row(SNew(SBox).HeightOverride(37)[Line],I?4:12);
            }
            Row(SNew(STextBlock).Font(Font(12)).ColorAndOpacity(Iris).Text_Lambda([this](){
                return FText::FromString(BindNote.IsEmpty()?L(TEXT("1–8   Снаряжение      T   Голос      F6   Звук      Esc   Меню"),TEXT("1–8   Gear       T   Talk       F6   Voice settings       Esc   Menu")):BindNote);
            }),13);
            Button(EMark::Keys,L(TEXT("Сбросить клавиши"),TEXT("Reset bindings")),[this](ATinyController& C){
                C.ResetControls();BindNote=L(TEXT("Клавиши восстановлены"),TEXT("Default bindings restored"));
            },false,14);
            Back();
        }

        const APlayerState* Member(int32 Index) const
        {
            const UWorld* World=PC.IsValid()?PC->GetWorld():nullptr;
            const AGameStateBase* Game=World?World->GetGameState():nullptr;
            return Game && Game->PlayerArray.IsValidIndex(Index)?Game->PlayerArray[Index].Get():nullptr;
        }

        void Lobby(ATinyController& C)
        {
            Heading(L(TEXT("Комната LAN"),TEXT("LAN lobby")));
            Row(Label(C.IsRoomHost()?L(TEXT("Вы ведущий. Пригласите до трёх друзей."),TEXT("You’re the host. Invite up to three friends.")):
                L(TEXT("Ждём начала экспедиции."),TEXT("Waiting for the host to start.")),14,Muted),12);
            for(int32 I=0;I<4;++I)
            {
                Row(SNew(SBox).HeightOverride(45).VAlign(VAlign_Center)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0,0,21,0)
                        [ Label(FString::Printf(TEXT("0%d"),I+1),16,Ember,TEXT("Bold")) ]
                        + SHorizontalBox::Slot().FillWidth(1)
                        [
                            SNew(STextBlock).Font(Font(16,TEXT("Medium")))
                            .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                            .ColorAndOpacity_Lambda([this,I](){ return FSlateColor(Member(I)?Paper:Muted); })
                            .Text_Lambda([this,I]()
                            {
                                if(const APlayerState* Player=Member(I))
                                {
                                    const FString Name=Player->GetPlayerName();
                                    if(PC.IsValid() && PC->bEnglish)
                                    {
                                        static const TMap<FString,FString> Names={{TEXT("Марк"),TEXT("Mark")},{TEXT("Лена"),TEXT("Lena")},{TEXT("Илья"),TEXT("Ilya")},{TEXT("Ася"),TEXT("Asya")}};
                                        if(const FString* En=Names.Find(Name))return FText::FromString(*En);
                                    }
                                    return FText::FromString(Name);
                                }
                                return FText::FromString(L(TEXT("Свободно"),TEXT("Open slot")));
                            })
                        ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,0,0)
                        [
                            SNew(STextBlock).Font(Font(11,TEXT("Bold"),90)).ColorAndOpacity(Ember)
                            .Text_Lambda([this,I]()
                            {
                                const APlayerState* Player=Member(I);
                                if(Player&&Player->IsABot())return FText::FromString(L(TEXT("БОТ"),TEXT("BOT")));
                                if(Player && PC.IsValid() && Player==PC->GetPlayerState<APlayerState>())
                                    return FText::FromString(L(TEXT("ВЫ"),TEXT("YOU")));
                                return FText::GetEmpty();
                            })
                        ]
                    ],9);
            }
            if(C.IsRoomHost())
            {
                Button(EMark::Enter,L(TEXT("Скопировать код"),TEXT("Copy room code")),[](ATinyController& Owner)
                {
                    if(auto* Mode=Owner.GetWorld()->GetAuthGameMode<ATinyMode>())
                    {
                        FString Code=Mode->Invitation();
                        if(!Code.IsEmpty())
                        {
                            FPlatformApplicationMisc::ClipboardCopy(*Code);
                            Owner.Notice=Owner.L(TEXT("Код скопирован. Передайте его друзьям в сети."),TEXT("Copied. Share with friends on your network."));
                        }
                    }
                });
                Button(EMark::Team,L(TEXT("+   Добавить бота"),TEXT("+   Add bot")),[](ATinyController& Owner)
                {if(auto* M=Owner.GetWorld()->GetAuthGameMode<ATinyMode>())M->AdjustBots(true);});
                Button(EMark::Team,L(TEXT("−   Убрать бота"),TEXT("−   Remove bot")),[](ATinyController& Owner)
                {if(auto* M=Owner.GetWorld()->GetAuthGameMode<ATinyMode>())M->AdjustBots(false);});
            }
            if(C.IsRoomHost())
                Button(EMark::Start,L(TEXT("Начать экспедицию"),TEXT("Start expedition")),[](ATinyController& Owner){ Owner.LaunchRoom(); },true);
            Button(EMark::Exit,L(TEXT("Покинуть комнату"),TEXT("Leave lobby")),[](ATinyController& Owner){ Owner.ReturnToMenu(); });
        }

        void Home(ATinyController& C)
        {
            if(C.Screen==3){ Lobby(C);return; }
            if(C.Screen==2)
            {
                const bool Online=C.GetNetMode()!=NM_Standalone;
                Heading(Online?L(TEXT("Меню игры"),TEXT("Game menu")):L(TEXT("Пауза"),TEXT("Paused")));
                if(Online)Row(Label(L(TEXT("Сетевая игра продолжается."),TEXT("The online game is still running.")),14,Muted),8);
                Button(EMark::Start,L(TEXT("Продолжить"),TEXT("Resume")),[](ATinyController& Owner){ Owner.ResumePlay(); },true,32);
            }
            else
            {
                Row(SNew(SBox).HeightOverride(78).VAlign(VAlign_Center)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                        [ Label(TEXT("TINY"),62,Paper,TEXT("Black"),226) ]
                        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [ SNew(SSketch).Symbol(EMark::Route) ]
                    ]);
                Row(SNew(SBox).HeightOverride(89).VAlign(VAlign_Center)
                    [ Label(TEXT("DISASTER"),68,Ember,TEXT("Black"),-22) ]);
                Ruler(true);
                Button(EMark::Compass,L(TEXT("Маршрут   ·   "),TEXT("Route   ·   "))+ATinyState::Title(C.SelectedMission,C.bEnglish),
                    [this](ATinyController& Owner)
                    {
                        do {Owner.SelectedMission=(Owner.SelectedMission+1)%ATinyState::MissionCount;}
                        while(!ATinyState::RouteUnlocked(Owner.SelectedMission,Owner.Profile?Owner.Profile->Chapter:0));
                        Show(EPage::Main,false);
                    },false,17);
                Button(EMark::Start,L(TEXT("Одиночная игра"),TEXT("Play solo")),[](ATinyController& Owner){ Owner.StartSolo(); },true,8);
                Button(EMark::Team,L(TEXT("Создать комнату"),TEXT("Host a LAN game")),[](ATinyController& Owner){ Owner.Host(); });
                Button(EMark::Enter,L(TEXT("Присоединиться"),TEXT("Join a LAN game")),[this](ATinyController&){ Show(EPage::Join); });
            }
            Button(EMark::Sliders,L(TEXT("Настройки"),TEXT("Settings")),[this](ATinyController&){ Show(EPage::Options); },false,21);
            Button(EMark::Keys,L(TEXT("Управление"),TEXT("Controls")),[this](ATinyController&){ Show(EPage::Controls); });
            if(C.Screen==2)
                Button(EMark::Exit,L(TEXT("В главное меню"),TEXT("Return to title")),[](ATinyController& Owner){ Owner.ReturnToMenu(); });
            else
                Button(EMark::Exit,L(TEXT("Выйти из игры"),TEXT("Quit game")),[](ATinyController& Owner){ Owner.Quit(); });
        }

        void Show(EPage Page,bool Animate=true)
        {
            ATinyController* C=PC.Get();
            if(!C)return;
            if(Page!=Current && Page!=EPage::Main)C->Notice.Reset();
            // Stage edits once, preserving uncommitted slider values across language and preset changes.
            if(Page==EPage::Options && Current!=Page)
            {
                Dot=C->DotSize;Tint=C->DotColor;
                Fov=C->FOV;
                FrameLimit=C->FrameLimitIndex;
                SimpleSpider=C->bSimpleSpider;
                Volume=C->MasterVolume;
                MousePercent=FMath::RoundToFloat(C->Sensitivity*100.f/.052f);
                Level=FMath::Clamp(C->QualityLevel,0,3);
            }
            Waiting=FKey();
            BindNote.Reset();
            Current=Page;
            Frame(*C);
            List->ClearChildren();
            switch(Page)
            {
            case EPage::Join: Join();break;
            case EPage::Options: Options();break;
            case EPage::Controls: Keys();break;
            default: Home(*C);break;
            }
            if(Animate)
            {
                Progress=0.f;
                List->SetRenderOpacity(.01f);
            }
        }
    };
}

#if !UE_BUILD_SHIPPING
void UTinyMenu::CheckPage(int32 Page)
{
    if(auto Menu=FieldMenu.Pin())Menu->CheckPage(Page);
}
#endif
bool UTinyMenu::BackToMain()
{
    const auto Menu=FieldMenu.Pin();
    return Menu.IsValid() && Menu->BackToMain();
}

TSharedRef<SWidget> UTinyMenu::RebuildWidget()
{
    auto Menu=SNew(TDMenu::SFieldMenu).Controller(Cast<ATinyController>(GetOwningPlayer()));
    FieldMenu=Menu;
    return Menu;
}
