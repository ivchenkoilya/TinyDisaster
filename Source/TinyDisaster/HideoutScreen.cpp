#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"

void ATinyHUD::DrawHideout(ATinyController* PC,ATinyCharacter* Hero)
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!PC->Profile||!State)return;
    const auto& R=PC->Profile->Personal;
    const int Station=PC->Page;
    TArray<FBenchEntry> Entries;
    PC->Catalog(Station,Entries);
    if(Entries.IsEmpty())return;
    PC->Row=FMath::Clamp(PC->Row,0,Entries.Num()-1);
    const int Selected=PC->Row;
    const auto& E=Entries[Selected];
    const auto Tr=[PC](const TCHAR* Ru,const TCHAR* En){return PC->L(Ru,En);};
    const double Now=FPlatformTime::Seconds();
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float S=FMath::Min(W/1430.f,H/876.f);
    const float L=(W-1272*S)*.5f,T=(H-764*S)*.5f+20*S*FMath::Square(FMath::Max(0.,1.-(Now-PC->OpenedAt)*6.));
    const FLinearColor Ink(.009f,.015f,.018f),Panel(.017f,.03f,.036f),Raised(.032f,.052f,.059f),Border(.075f,.11f,.119f);
    const FLinearColor Gold(1.f,.61f,.183f),Paper(.965f,.937f,.85f),Muted(.49f,.59f,.602f),Mint(.39f,.91f,.705f),Clay(.99f,.43f,.25f);
    float MX=0,MY=0;
    const bool Mouse=PC->GetMousePosition(MX,MY);
    MX=(MX-L)/S; MY=(MY-T)/S;
    PC->HoverAction=-1;
    auto Hit=[&](int Code,float X,float Y,float A,float B)
    {
        const bool Inside=Mouse&&MX>=X&&MX<X+A&&MY>=Y&&MY<Y+B;
        if(Inside)PC->HoverAction=Code;
        return Inside;
    };
    auto Box=[&](float X,float Y,float A,float B,FLinearColor Color){DrawRect(Color,L+X*S,T+Y*S,A*S,B*S);};
    auto Text=[&](const FString& Label,float X,float Y,float Size,FLinearColor Color,float Max=1000,bool Middle=false)
    {
        auto* Font=GEngine->GetMediumFont();
        float A,B; GetTextSize(Label,A,B,Font,Size*S);
        float Fit=A>Max*S?Max*S/A:1.f;
        const FSlateFontInfo Face(Font,FMath::Max(7,FMath::RoundToInt(9.55f*Size*S*Fit)),Size>=1.4f?TEXT("Bold"):TEXT("Regular"));
        FCanvasTextItem Line(FVector2D(FMath::RoundToInt(L+X*S),FMath::RoundToInt(T+Y*S)),FText::FromString(Label),Face,Color);
        Line.bCentreX=Middle;
        Canvas->DrawItem(Line);
    };
    auto Wrap=[&](const FString& Label,float X,float Y,float Width)
    {
        TArray<FString> Lines;
        Label.ParseIntoArrayLines(Lines);
        for(const auto& Line:Lines)
        {
            TArray<FString> Words;Line.ParseIntoArrayWS(Words);
            FString Run;
            for(const auto& Word:Words)
            {
                auto Combined=Run.IsEmpty()?Word:Run+TEXT(" ")+Word;
                float A,B;GetTextSize(Combined,A,B,GEngine->GetMediumFont(),1.14f*S);
                if(A>Width*S&&!Run.IsEmpty()){Text(Run,X,Y,1.14f,Paper,Width);Y+=23;Run=Word;}
                else Run=Combined;
            }
            Text(Run,X,Y,1.14f,Paper,Width);Y+=23;
        }
    };
    DrawRect(FLinearColor(.002f,.005f,.009f,.59f),0,0,W,H);
    Box(0,0,1272,764,Ink);Box(0,0,1272,4,Gold);
    Text(TEXT("THE HIDEOUT"),34,24,2.1f,Paper);
    Text(Tr(TEXT("БАЗА   0"),TEXT("BASE   0"))+FString::FromInt(State->BaseLevel),266,35,1.15f,Gold);
    const int Counts[]={R.Crumbs,R.Scrap,R.Core,R.XP};
    const TCHAR* Units[]={TEXT("CRUMBS"),TEXT("SCRAP"),TEXT("CORE"),TEXT("XP")};
    for(int I=0;I<4;++I)
    {
        const float X=576+I*154;
        Box(X-15,27,1,32,Border);
        Text(Units[I],X,20,.94f,I==2?Mint:Muted);
        Text(FString::FromInt(Counts[I]),X,38,1.52f,Paper,116);
    }
    Box(1194,19,54,47,Hit(101,1194,19,54,47)?Border:Raised);
    Text(TEXT("ESC"),1221,33,1.03f,Paper,50,true);
    for(int I=0;I<8;++I)
    {
        const float X=24+153*I;
        const bool Over=Hit(I,X,85,152,51);
        Box(X,85,152,51,I==Station?Gold:Over?Border:Raised);
        Text(Hideout::StationName(I,PC->bEnglish),X+76,101,1.16f,I==Station?Ink:Paper,140,true);
    }
    const int From=(Selected/6)*6;
    Text(Hideout::StationName(Station,PC->bEnglish).ToUpper(),32,156,1.02f,Muted);
    Text(FString::Printf(TEXT("%02d    /    %02d"),Selected+1,Entries.Num()),435,156,1.05f,Gold,100);
    for(int I=From;I<FMath::Min(Entries.Num(),From+6);++I)
    {
        const auto& Item=Entries[I];
        const float Top=188+(I-From)*78;
        const bool Over=Hit(10+I,24,Top,515,73);
        Box(24,Top,515,73,I==Selected?Border:Over?Raised:Panel);
        if(I==Selected)Box(24,Top,4,73,Gold);
        auto* Pack=Hero->Pack.Get();
        if(Item.Mesh>=1&&Item.Mesh<=6&&Pack->Icons.IsValidIndex(Item.Mesh)&&Pack->Icons[Item.Mesh])
            DrawTexture(Pack->Icons[Item.Mesh],L+39*S,T+(Top+10)*S,52*S,52*S,0,0,1,1);
        else
        {
            Box(40,Top+14,44,44,Raised);
            Text(FString::Printf(TEXT("%02d"),I+1),62,Top+26,1.22f,I==Selected?Gold:Muted,40,true);
        }
        Text(Item.Group,102,Top+10,1.f,I==Selected?Gold:Muted,391);
        Text(Item.Name,102,Top+32,1.43f,Paper,408);
        if(Item.Enabled())Box(520,Top+32,5,8,Mint);
    }
    if(Entries.Num()>6)
    {
        const bool Before=Selected>0,After=Selected<Entries.Num()-1;
        Box(24,665,254,53,Before&&Hit(102,24,665,254,53)?Border:Panel);
        Box(285,665,254,53,After&&Hit(103,285,665,254,53)?Border:Panel);
        Text(Tr(TEXT("Выше"),TEXT("Previous")),151,681,1.18f,Before?Paper:Border,225,true);
        Text(Tr(TEXT("Ниже"),TEXT("Next")),412,681,1.18f,After?Paper:Border,225,true);
    }
    Box(562,156,686,562,Panel);
    Box(583,174,644,269,Ink);
    for(int I=0;I<=40;++I)Box(597+15.4f*I,185,1,I%5?5:11,I%5?Raised:Border);
    const auto& Offers=State->RunPlan.Offers;
    const bool Card=E.Action==EBench::Card&&Offers.IsValidIndex(E.Value-1);
    if(Card)
    {
        const auto& Offer=Offers[E.Value-1];
        Text(Offer.Name(),604,209,1.2f,Gold);
        Text(Tr(TEXT("ПЛАН ВЫЛАЗКИ"),TEXT("ITINERARY")),856,209,1.09f,Muted,300);
        for(int I=0;I<Offer.Steps.Num();++I)
        {
            const uint8 Op=Offer.Steps[I];
            const float Y=246+30*I;
            Box(610,Y+4,10,10,I==0?Gold:I+1==Offer.Steps.Num()?Mint:Border);
            FString Stop=Op==ATinyState::Extraction?Tr(TEXT("Сдать отчёт в убежище"),TEXT("File report in shelter")):
                Op==ATinyState::ReadMeter?Tr(TEXT("Сверить показания на столе"),TEXT("Read the table label")):
                Op==ATinyState::AmbientProbe?(Offer.Main==ATinyState::KitchenChip?
                    Tr(TEXT("Заменить реле на столешнице"),TEXT("Replace the relay on the counter")):
                    Tr(TEXT("Замер на столешнице"),TEXT("Counter reading"))):FString(ATinyState::Title(Op,PC->bEnglish));
            Text(Stop,638,Y,1.16f,Paper,548);
        }
    }
    else if(PC->Preview&&PC->LastSample==E.Mesh)
        DrawTexture(PC->Preview,L+783*S,T+190*S,244*S,244*S,.037f,.037f,.926f,.926f,FLinearColor::White,BLEND_Additive);
    if(!Card)Text(FString::Printf(TEXT("H   /   %02d"),Station+1),604,211,1.03f,Muted);
    if(E.Mesh<10||E.Mesh>21)Text(TEXT("360°"),1160,397,1.04f,Gold);
    if(E.Action==EBench::Buy)
    {
        const int Rank=R.Tiers[E.Value];
        for(int I=0;I<3;++I)
        {
            const float Y=265+I*52;
            if(I<2)Box(645,Y+14,2,51,I<Rank?Mint:Border);
            Box(639,Y+6,14,14,I<=Rank?Mint:I==Rank+1?Gold:Border);
            Text(FString::Printf(TEXT("MK  %d"),I+1),667,Y+2,1.08f,I<=Rank?Mint:Muted,85);
        }
    }
    Text(E.Name,589,455,1.94f,Paper,632);
    Text(E.Stat,590,495,1.19f,Mint,628);
    Wrap(E.Description,590,532,621);
    Box(590,616,630,1,Border);
    const FString Price=E.Cost.Label();
    if(!Price.IsEmpty())Text(Price,590,628,1.17f,Gold,630);
    if(Card)
    {
        const auto& Offer=Offers[E.Value-1];
        const TCHAR* Bonuses[]={TEXT("Проверить связь"),TEXT("Калибровать маяк"),TEXT("Снять показания датчика")};
        const TCHAR* Extras[]={TEXT("Check the radio"),TEXT("Calibrate the beacon"),TEXT("Read a field sensor")};
        Text(Tr(TEXT("Бонус   /   "),TEXT("Optional   /   "))+Tr(Bonuses[Offer.Optional],Extras[Offer.Optional]),590,628,1.17f,Gold,630);
    }
    static const TCHAR* Ru[]={TEXT(""),TEXT("Улучшить"),TEXT("Изготовить"),TEXT("Починить"),TEXT("Лечиться"),TEXT("Надеть"),TEXT("Расширить убежище"),TEXT("Сменить маршрут"),TEXT("Выполнить этап"),TEXT("Подготовить комплект"),TEXT("Разобрать"),TEXT("Отметить на карте"),TEXT("Купить"),TEXT("Выбрать"),TEXT("Принять контракт"),TEXT("Забрать награду"),TEXT("Починить всё")};
    static const TCHAR* En[]={TEXT(""),TEXT("Upgrade"),TEXT("Craft"),TEXT("Repair"),TEXT("Treat"),TEXT("Equip"),TEXT("Expand shelter"),TEXT("Replace current route"),TEXT("Continue chapter"),TEXT("Prepare bundle"),TEXT("Recycle"),TEXT("Track landmark"),TEXT("Buy"),TEXT("Select"),TEXT("Accept contract"),TEXT("Claim reward"),TEXT("Repair all")};
    static_assert(UE_ARRAY_COUNT(Ru)==int(EBench::Service)+1&&UE_ARRAY_COUNT(En)==UE_ARRAY_COUNT(Ru));
    if(E.Enabled())
    {
        Box(589,658,631,47,Hit(100,589,658,631,47)?Paper:Gold);
        const int Index=int(E.Action);
        Text(Tr(Ru[Index],En[Index]).ToUpper()+TEXT("      /      ENTER"),905,671,1.22f,Ink,605,true);
    }
    else if(!E.Lock.IsEmpty())Text(E.Lock,590,668,1.27f,Clay,611);
    else Text(E.Group,590,668,1.21f,Muted,611);
    Text(Tr(TEXT("Исследователь   /   Ур. "),TEXT("Explorer   /   LV "))+FString::Printf(TEXT("%02d   ·   "),R.Level())+Hideout::Story(State->StoryStep,PC->bEnglish),28,733,1.05f,Muted,858);
    if(PC->bSaveError)Text(Tr(TEXT("Не удалось сохранить"),TEXT("Save failed")),974,732,1.05f,Clay,260);
    else if(PC->Receipt&&Now-PC->ReceiptAt<2.)Text(Tr(TEXT("Сохранено"),TEXT("Saved")),1106,732,1.09f,Mint,136);
}
