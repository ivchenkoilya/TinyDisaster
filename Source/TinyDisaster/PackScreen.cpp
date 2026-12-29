#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "TinyClimb.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "FieldPack.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    // Shared Canvas coordinates for rendering and mouse hit testing.
    struct FPackLayout
    {
        static constexpr float W=992.f,H=626.f;
        enum : int { Use=10,Pass=11,Drop=12,Close=13,ReplaceCell=14,GiveCell=15 };
        static constexpr float ActionY=501.f,ActionH=55.f;
        int Count,Columns;
        float Slot;
        float CellX(int I) const {return 34.f+(Slot+12.f)*(I%Columns);}
        float CellY(int I) const {return 290.f-Slot+(Slot+12.f)*(I/Columns);}
        static float ActionX(int I){return I==0?614.f:I==1?34.f:298.f;}
        static float ActionW(int I){return I==0?344.f:252.f;}
        float L,T,Scale;
        FPackLayout(float Width,float Height,double Start,int Pockets)
        {
            Count=Pockets;
            Columns=Count>6?4:3;
            Slot=Columns==4?120.f:164.f;
            Scale=FMath::Min(Width/(W+110.f),Height/(H+204.f));
            const double Fade=FMath::Clamp((FPlatformTime::Seconds()-Start)/.21,0.,1.);
            L=(Width-W*Scale)*.5f;
            T=(Height-H*Scale)*.5f+17*Scale*FMath::Square(1.-Fade);
        }
        int32 Hit(float X,float Y) const
        {
            X=(X-L)/Scale;Y=(Y-T)/Scale;
            if(X>=890&&Y>=23&&Y<63&&X<958)return Close;
            if(Y>=90&&Y<120)
            {
                if(X>=126&&X<304)return ReplaceCell;
                if(X>=312&&X<486)return GiveCell;
            }
            for(int I=0;I<Count;I++)
            {
                const float U=X-CellX(I),V=Y-CellY(I);
                if(U>=0&&U<Slot&&V>=0&&V<Slot)return I;
            }
            if(Y>=ActionY&&Y<ActionY+ActionH)
                for(int I=0;I<3;I++)if(X>=ActionX(I)&&X<ActionX(I)+ActionW(I))return Use+I;
            return -1;
        }
    };

    // Mirror the local preconditions for feedback. The server still checks
    // each use, including the precise edge, cooldown and stamina at that time.
    bool CanActivateTool(const ATinyCharacter* Hero,uint8 Id)
    {
        if(!Hero||!Hero->CanAct())return false;
        switch(Id)
        {
        case 1:return Hero->Stamina>=24.f&&Hero->Climb->CanUseLine(false);
        case 2:return true;
        case 3:return Hero->CanDeployGlider();
        case 4:return Hero->Health<100.f;
        case 5:return Hero->Stamina>=12.f&&Hero->Climb->CanUseLine(true);
        default:return UFieldPack::NightTool(Id)?Hero->Pack->CanUseNightTool(Id):Hero->Pack->CanUseKitchenTool(Id);
        }
    }
}

void ATinyController::Inventory()
{
    if(Screen==4){ResumePlay();return;}
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(InIntro()||Screen||!Hero||!Hero->CanAct()||!Match||Match->bLobby||Match->DeliveredMask==7)return;
    Selection=FMath::Clamp(Selection,0,Hero->Pack->Cells.Num()-1);
    UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Satchel")),.72f);
    ShowScreen(4);
}
void ATinyController::Quick(int Index)
{
    if(TryPulse(Index))return;
    if(InIntro()||Index<0||Index>=UFieldPack::LargestPack)return;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero||(Screen!=0&&Screen!=4))return;
    auto* Pack=Hero->Pack.Get();
    if(!Pack->Cells.IsValidIndex(Index))return;
    if(Screen==4)
    {
        if(uint8 Id=Pack->At(Selection);Id&&Index!=Selection)Pack->ServerMove(Selection,Index,Id);
        Selection=Index;
        Click();
    }
    else if(uint8 Id=Pack->At(Index))
    {
        if(Id==1)Hero->Climb->FireHook(Index);
        else Pack->ServerUse(Index,Id);
    }
}
void ATinyController::Navigate(int Step)
{
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(Screen!=4||!Hero)return;
    const int Count=Hero->Pack->Cells.Num();
    if(!Count)return;
    if(FMath::Abs(Step)==3)
    {
        const int Columns=Count>6?4:3;
        const int Other=Selection<Columns?Selection+Columns:Selection-Columns;
        Selection=FMath::Min(Other,Count-1);
    }
    else Selection=(Selection+Step+Count)%Count;
    Click();
}
int32 ATinyController::Hover() const
{
    float X,Y;
    int32 W,H;
    GetViewportSize(W,H);
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    return Hero&&W&&H&&GetMousePosition(X,Y)?FPackLayout(W,H,OpenedAt,Hero->Pack->Cells.Num()).Hit(X,Y):-1;
}
void ATinyController::CursorDown()
{
    if(Screen!=4)return;
    int Index=Hover();
    if(Index>=0&&Index<UFieldPack::LargestPack){Selection=Drag=Index;Click();}
    else if(Index==FPackLayout::Use)UseSelection();
    else if(Index==FPackLayout::Pass)PassSelection();
    else if(Index==FPackLayout::Drop)DropSelection();
    else if(Index==FPackLayout::Close)ResumePlay();
    else if(Index==FPackLayout::ReplaceCell)Torch();
    else if(Index==FPackLayout::GiveCell)
    {
        if(const auto* Hero=Cast<ATinyCharacter>(GetPawn());Hero&&Hero->Pack->Spares)
            Hero->Pack->ServerBattery(true,Hero->Pack->Spares,0,false);
    }
}
void ATinyController::CursorUp()
{
    if(Screen==4&&Drag>=0)
    {
        const int Index=Hover();
        if(Index>=0&&Index<UFieldPack::LargestPack&&Index!=Drag)Quick(Index);
    }
    Drag=-1;
}
void ATinyController::UseSelection()
{
    if(Screen!=4)return;
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero)return;
    if(Hero->Pack->HealthAt(Selection)<100&&ATinyState::AtBase(Hero->GetActorLocation()))
    {
        Hero->Pack->ServerRepair(Selection,Hero->Pack->At(Selection));return;
    }
    const bool Fold=Hero->Pack->At(Selection)==3&&Hero->bGliding;
    if((!Fold&&!Hero->Pack->HealthAt(Selection))||!CanActivateTool(Hero,Hero->Pack->At(Selection)))return;
    const uint8 Item=Hero->Pack->At(Selection);
    ResumePlay();
    if(Item==1)Hero->Climb->FireHook(Selection);
    else Hero->Pack->ServerUse(Selection,Item);
}
void ATinyController::DropSelection()
{
    if(Screen!=4)return;
    if(auto* Hero=Cast<ATinyCharacter>(GetPawn()))Hero->Pack->ServerDrop(Selection,Hero->Pack->At(Selection),false);
}
void ATinyController::PassSelection()
{
    if(Screen!=4)return;
    if(auto* Hero=Cast<ATinyCharacter>(GetPawn()))Hero->Pack->ServerDrop(Selection,Hero->Pack->At(Selection),true);
}

void ATinyHUD::DrawPack(ATinyController* PC,ATinyCharacter* Hero)
{
    const FPackLayout Layout(Canvas->SizeX,Canvas->SizeY,PC->OpenedAt,Hero->Pack->Cells.Num());
    const float S=Layout.Scale, L=Layout.L,T=Layout.T;
    UFieldPack* Pack=Hero->Pack;
    const int Focus=PC->Selection, Hover=PC->Hover();
    const uint8 Id=Pack->At(Focus);
    const auto& Data=UFieldPack::Spec(Id);
    const FLinearColor Milk(1.f,.94f,.83f),Ember(1.f,.35f,.13f),Iris(.45f,.63f,1.f),
        Pale(.66f,.69f,.82f),Ink(.014f,.011f,.034f),Rail(.71f,.74f,.95f,.18f),Dim(.38f,.37f,.46f);
    auto Tr=[&](const TCHAR* A,const TCHAR* B){return PC->L(A,B);};
    auto Box=[&](float X,float Y,float W,float H,FLinearColor Shade)
    {
        DrawRect(Shade,L+X*S,T+Y*S,W*S,H*S);
    };
    auto FontAt=[&](float Size)
    {
        return FSlateFontInfo(GEngine->GetMediumFont(),FMath::Max(7,FMath::RoundToInt(Size*S)),
            Size>=13.f?TEXT("Bold"):TEXT("Regular"));
    };
    auto Text=[&](const FString& Str,float X,float Y,float Size,FLinearColor Tint,bool Center=false)
    {
        FCanvasTextItem Line(FVector2D(FMath::RoundToInt(L+X*S),FMath::RoundToInt(T+Y*S)),FText::FromString(Str),FontAt(Size),Tint);
        Line.bCentreX=Center;
        Canvas->DrawItem(Line);
    };
    auto Icon=[&](int Index,float X,float Y,float Width)
    {
        if(!Pack->Icons.IsValidIndex(Index)||!Pack->Icons[Index])return;
        DrawTexture(Pack->Icons[Index],L+X*S,T+Y*S,Width*S,Width*S,0,0,1,1,FLinearColor::White,BLEND_Translucent);
    };
    auto Frame=[&](float X,float Y,float W,float H,float B,FLinearColor Tint)
    {
        Box(X,Y,W,B,Tint); Box(X,Y+H-B,W,B,Tint);
        Box(X,Y+B,B,H-2*B,Tint); Box(X+W-B,Y+B,B,H-2*B,Tint);
    };
    using Grid=FPackLayout;
    const bool Repair=Pack->Durable(Id)&&Pack->HealthAt(Focus)<100&&ATinyState::AtBase(Hero->GetActorLocation());
    const bool Fold=Id==3&&Hero->bGliding;
    const bool CanUse=Repair?(PC->Profile&&PC->Profile->Personal.Scrap>=1):((Fold||Pack->HealthAt(Focus)>0)&&CanActivateTool(Hero,Id));
    const bool CanDrop=Id&&Hero->CanAct()&&!Hero->bGliding&&Hero->GetCharacterMovement()->IsMovingOnGround();
    const auto* Nearby=Pack->Neighbor(true);
    const auto* Mate=CanDrop?Nearby:nullptr;
    const float Load=float(Pack->Weight())/float(Pack->MaxWeight());
    const FString Units=PC->bEnglish?TEXT("g"):TEXT("г");
    DrawRect(FLinearColor(.001f,.007f,.009f,.34f),0,0,Canvas->SizeX,Canvas->SizeY);
    Box(3,7,Grid::W,Grid::H,FLinearColor(0,0,0,.29f));
    Box(0,0,Grid::W,Grid::H,FLinearColor(.008f,.006f,.023f,.96f));
    Box(0,0,581,5,Ember);
    Box(581,0,411,Grid::H,FLinearColor(.072f,.064f,.16f,.53f));
    Box(581,0,411,5,Iris);
    Icon(6,25,10,68);
    Text(Tr(TEXT("Рюкзак"),TEXT("Backpack")),105,21,25,Milk);
    Text(FString::Printf(TEXT("%d  /  %d %s"),Pack->Weight(),Pack->MaxWeight(),*Units),376,26,12,Pale);
    Box(376,54,174,4,Rail);
    Box(376,54,174.f*FMath::Min(1.f,Load),4,Load>.85f?Ember:Iris);
    Box(34,85,516,1,Rail);
    Icon(UFieldPack::DryCell,34,88,32);
    Text(FString::Printf(TEXT("%d / %d"),Pack->Spares,UFieldPack::SpareLimit),74,96,11,Pack->Spares?Milk:Ember);
    const int Lamp=Pack->Flashlight(Id)?Focus:Pack->LampSlot();
    const auto CellButton=[&](int X,int Width,int Key,bool Enabled,const FString& Title)
    {
        const bool Hot=Enabled&&Hover==Key;
        Box(X,90,Width,30,Hot?Iris:FLinearColor(.18f,.19f,.32f,Enabled?.67f:.21f));
        Text(Title,X+Width*.5f,96,10.5f,Hot?Ink:Enabled?Milk:Dim,true);
    };
    CellButton(126,178,Grid::ReplaceCell,Pack->Spares&&Lamp>=0&&Pack->HealthAt(Lamp)<100,
        PC->KeyText(EKeys::F)+Tr(TEXT("   Заменить батарейку"),TEXT("   Replace cell")));
    CellButton(312,174,Grid::GiveCell,Pack->Spares&&Nearby,Tr(TEXT("Передать батарейку"),TEXT("Give spare cell")));
    int Occupied=0;
    for(int I=0;I<Layout.Count;I++)
    {
        const float X=Layout.CellX(I),Y=Layout.CellY(I);
        const bool Active=I==Focus,Over=I==Hover;
        const auto Item=Pack->At(I);
        const auto& Tool=UFieldPack::Spec(Item);
        if(Item)++Occupied;
        Box(X,Y,Layout.Slot,Layout.Slot,Active?FLinearColor(.48f,.104f,.046f,.43f):
            Over?FLinearColor(.22f,.23f,.46f,.53f):FLinearColor(.14f,.13f,.27f,Item?.31f:.12f));
        if(Active||Over)Box(X,Y,4,Layout.Slot,Active?Ember:Iris);
        if(Pack->Durable(Item))
        {
            const int Value=Pack->HealthAt(I);
            Box(X+14,Y+Layout.Slot-9,Layout.Slot-28,3,Rail);
            Box(X+14,Y+Layout.Slot-9,(Layout.Slot-28)*.01f*Value,3,Value<30?Ember:Iris);
        }
        if(Item)
        {
            Icon(Item,X+23,Y+5,Layout.Slot-46);
            Text(Tr(Tool.Ru,Tool.En),X+Layout.Slot*.5f,Y+Layout.Slot-34,Layout.Count>6?9.5f:11.5f,Active?Ember:Milk,true);
            if(Pack->IsLit(I)||Pack->IsFitted(I))Text(Tr(TEXT("ВКЛ"),TEXT("ON")),X+Layout.Slot-22,Y+10,9.5f,Iris,true);
        }
        else
        {
            Box(X+Layout.Slot*.5f-10,Y+Layout.Slot*.5f-1,20,2,Rail);
            Box(X+Layout.Slot*.5f-1,Y+Layout.Slot*.5f-10,2,20,Rail);
        }
        Box(X+9,Y+9,23,23,Active?Ember:Ink);
        Text(FString::FromInt(I+1),X+20.5f,Y+11,11.5f,Active?Ink:Pale,true);
    }
    Text(FString::Printf(TEXT("%d  /  %d"),Occupied,Layout.Count),525,95,10.5f,Pale,true);
    const FString Grade=(Id>=1&&Id<=4)||Pack->KitchenTool(Id)||Pack->NightTool(Id)?FString::Printf(TEXT("   /   MK %d"),Pack->Rank(Id)+1):TEXT("");
    Text(Tr(TEXT("ПРЕДМЕТ"),TEXT("ITEM"))+Grade,614,34,10.5f,Iris);
    Frame(890,23,68,40,1,Hover==Grid::Close?Ember:Rail);
    Text(PC->KeyText(EKeys::Tab),924,33,11.5f,Hover==Grid::Close?Ember:Milk,true);
    if(Id)
    {
        for(int J=0;J<12;++J)
        {
            const float A=UE_TWO_PI*J/12;
            Box(782+107*FMath::Cos(A),174+107*FMath::Sin(A),3,3,Rail);
        }
        Icon(Id,681,71,206);
        if(Pack->Durable(Id))
            Text((Pack->Flashlight(Id)?Tr(TEXT("Заряд    "),TEXT("Charge    ")):Tr(TEXT("Прочность    "),TEXT("Condition    ")))+FString::FromInt(Pack->HealthAt(Focus))+TEXT("%"),614,286,11.5f,Pack->HealthAt(Focus)<30?Ember:Iris);
        Text(FString::Printf(TEXT("%d %s"),Data.Grams,*Units),926,286,11.5f,Iris,true);
    }
    else Icon(6,706,115,158);
    Text(Tr(Data.Ru,Data.En),614,306,20,Milk);
    Box(614,353,344,1,Rail);
    TArray<FString> Words;
    FString Usage=Tr(Data.UseRu,Data.UseEn);
    if(Id==1)Usage=Tr(TEXT("Цель до "),TEXT("Range "))+FString::FromInt(Pack->HookRange()/36)+
        Tr(TEXT(" см. {0} — к крюку, {1} — назад, {2} — отпустить. Затраты 24 ед."),TEXT(" cm. {0} reels in, {1} pays out, {2} releases. Costs 24 stamina."));
    if(Pack->Flashlight(Id))Usage+=Tr(TEXT(" Ночью луч ярче. Полный заряд на "),TEXT(" Boost at night. One cell lasts "))+
        FString::FromInt(Pack->LampMinutes(Id)*60/(Id==2?4:3))+Tr(TEXT(" с."),TEXT(" s."));
    if(Id==4)Usage=Tr(TEXT("Восстанавливает до "),TEXT("Restore up to "))+FString::FromInt(Pack->Healing())+
        Tr(TEXT(" ед. здоровья. Одноразовая."),TEXT(" health. Single use."));
    if(Id==5)Usage=Tr(TEXT("Встаньте у края. Удерживайте {1} для спуска и {0} для подъёма. Затраты 12 ед."),
        TEXT("Face outwards at a ledge. Hold {1} to descend or {0} to climb. Costs 12 stamina."));
    FString::Format(*Usage,{PC->KeyText(EKeys::W),PC->KeyText(EKeys::S),PC->KeyText(EKeys::SpaceBar)}).ParseIntoArrayWS(Words);
    FString Row;
    float Base=368;
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const FSlateFontInfo Info=FontAt(12.f);
    for(const auto& Word:Words)
    {
        const FString Next=Row.IsEmpty()?Word:Row+TEXT(" ")+Word;
        if(!Row.IsEmpty()&&Measure->Measure(Next,Info).X>344.f*S)
        {
            Text(Row,614,Base,12,Pale);
            Base+=24;
            Row=Word;
        }
        else Row=Next;
    }
    Text(Row,614,Base,12,Pale);
    FString Action=Tr(TEXT("Применить"),TEXT("Use"));
    switch(Id)
    {
    case 1: Action=Tr(TEXT("Подняться"),TEXT("Climb"));break;
    case UFieldPack::Searchlight:
    case 2: Action=Pack->IsLit(Focus)?Tr(TEXT("Выключить"),TEXT("Switch off")):Tr(TEXT("Включить"),TEXT("Switch on"));break;
    case 3: Action=Hero->bGliding?Tr(TEXT("Сложить купол"),TEXT("Fold canopy")):Tr(TEXT("Раскрыть купол"),TEXT("Deploy canopy"));break;
    case 4: Action=Tr(TEXT("Лечиться"),TEXT("Heal"));break;
    case 5: Action=Tr(TEXT("Спуститься"),TEXT("Descend"));break;
    case UFieldPack::Lantern:
    case UFieldPack::Beacon: Action=Tr(TEXT("Установить"),TEXT("Deploy"));break;
    case UFieldPack::Rattle: Action=Tr(TEXT("Забросить"),TEXT("Cast lure"));break;
    case UFieldPack::Shell:
    case UFieldPack::Felt:
    case UFieldPack::Sponge:
    case UFieldPack::Skiff:
    case UFieldPack::Foil:
    case UFieldPack::Sling:
        Action=Pack->IsFitted(Focus)?Tr(TEXT("Снять"),TEXT("Stow")):Tr(TEXT("Надеть"),TEXT("Equip"));break;
    case UFieldPack::Paddle: Action=Tr(TEXT("Грести"),TEXT("Paddle"));break;
    case UFieldPack::Winch: Action=Tr(TEXT("Бросить трос"),TEXT("Throw line"));break;
    }
    if(Repair)Action=CanUse?Tr(TEXT("Починить · 1 лом"),TEXT("Repair · 1 scrap")):Tr(TEXT("Нужен 1 лом"),TEXT("Need 1 scrap"));
    else if(Pack->Flashlight(Id)&&!Pack->HealthAt(Focus))Action=Tr(TEXT("Замените батарейку"),TEXT("Replace cell first"));
    else if(!Fold&&!Pack->HealthAt(Focus))Action=Tr(TEXT("Нужен верстак"),TEXT("Repair at base"));
    const FString Key[]={TEXT("Enter"),PC->KeyText(EKeys::Q),PC->KeyText(EKeys::X)};
    FString Actions[]={Action,Tr(TEXT("Передать"),TEXT("Give")),Tr(TEXT("Выбросить"),TEXT("Drop"))};
    if(Mate&&Mate->GetPlayerState())
    {
        const auto MateName=Mate->GetPlayerState()->GetPlayerName();
        if(Measure->Measure(Actions[1]+TEXT("  ·  ")+MateName,FontAt(12.5f)).X<181.f*S)Actions[1]+=TEXT("  ·  ")+MateName;
    }
    for(int I=0;I<3;I++)
    {
        const bool Possible=I==0?CanUse:I==1?Mate!=nullptr:CanDrop;
        const bool Active=Possible&&(I+Grid::Use==Hover||I==0);
        const float X=Grid::ActionX(I),Y=Grid::ActionY,W=Grid::ActionW(I);
        const auto Shade=Active?Ink:(Possible?Milk:Dim);
        Box(X,Y,W,Grid::ActionH,Active?(I==0?Ember:Iris):FLinearColor(.18f,.19f,.32f,Possible?.53f:.15f));
        const float KeyWidth=FMath::Max(30.f,12.f+9.f*Key[I].Len());
        Frame(X+14,Y+13,KeyWidth,29,1,Active?Ink:Possible?Pale:Rail);
        Text(Key[I],X+14+KeyWidth*.5f,Y+18,11.f,Shade,true);
        Text(Actions[I],X+KeyWidth+29,Y+16,12.5f,Shade);
    }
    Box(34,577,516,1,Rail);
    Text(Tr(TEXT("Перетащите предмет или нажмите 1–"),TEXT("Drag an item or press 1–"))+FString::FromInt(Layout.Count),34,589,11,Pale);
    Text(PC->bSaveError?Tr(TEXT("Ошибка записи"),TEXT("Save failed")):
        PC->GetNetMode()==NM_Standalone?Tr(TEXT("Игра на паузе"),TEXT("Paused")):
        Tr(TEXT("Игра продолжается"),TEXT("Game in progress")),786,589,11,PC->bSaveError?Ember:Iris,true);
    if(PC->Drag>=0&&Id&&Hover!=PC->Drag)
    {
        float X,Y;
        if(PC->GetMousePosition(X,Y))Icon(Id,(X-L)/S-43,(Y-T)/S-43,86);
    }
}
