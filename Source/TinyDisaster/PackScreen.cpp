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
        static constexpr float Slot=164.f,ActionY=501.f,ActionH=55.f;
        static float CellX(int I){return 34.f+176.f*(I%3);}
        static float CellY(int I){return 126.f+176.f*(I/3);}
        static float ActionX(int I){return I==0?614.f:I==1?34.f:298.f;}
        static float ActionW(int I){return I==0?344.f:252.f;}
        float L,T,Scale;
        FPackLayout(float Width,float Height,double Start)
        {
            Scale=FMath::Min(Width/(W+110.f),Height/(H+204.f));
            const double Fade=FMath::Clamp((FPlatformTime::Seconds()-Start)/.21,0.,1.);
            L=(Width-W*Scale)*.5f;
            T=(Height-H*Scale)*.5f+17*Scale*FMath::Square(1.-Fade);
        }
        int32 Hit(float X,float Y) const
        {
            X=(X-L)/Scale;Y=(Y-T)/Scale;
            if(X>=890&&Y>=23&&Y<63&&X<958)return 9;
            for(int I=0;I<6;I++)
            {
                const float U=X-CellX(I),V=Y-CellY(I);
                if(U>=0&&U<Slot&&V>=0&&V<Slot)return I;
            }
            if(Y>=ActionY&&Y<ActionY+ActionH)
                for(int I=0;I<3;I++)if(X>=ActionX(I)&&X<ActionX(I)+ActionW(I))return 6+I;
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
        default:return false;
        }
    }
}

void ATinyController::Inventory()
{
    if(Screen==4){ResumePlay();return;}
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(InIntro()||Screen||!Hero||!Hero->CanAct()||!Match||Match->bLobby||Match->DeliveredMask==7)return;
    UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Satchel")),.72f);
    ShowScreen(4);
}
void ATinyController::Quick(int Index)
{
    if(TryPulse(Index))return;
    if(InIntro()||Index<0||Index>=UFieldPack::Slots)return;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero||(Screen!=0&&Screen!=4))return;
    auto* Pack=Hero->Pack.Get();
    if(Screen==4)
    {
        if(uint8 Id=Pack->At(Selection);Id&&Index!=Selection)Pack->ServerMove(Selection,Index,Id);
        Selection=Index;
        Click();
    }
    else if(uint8 Id=Pack->At(Index))Pack->ServerUse(Index,Id);
}
void ATinyController::Navigate(int Step)
{
    if(Screen==4){Selection=(Selection+Step)%6;Click();}
}
int32 ATinyController::Hover() const
{
    float X,Y;
    int32 W,H;
    GetViewportSize(W,H);
    return W&&H&&GetMousePosition(X,Y)?FPackLayout(W,H,OpenedAt).Hit(X,Y):-1;
}
void ATinyController::CursorDown()
{
    if(Screen!=4)return;
    int Index=Hover();
    if(Index>=0&&Index<6){Selection=Drag=Index;Click();}
    else if(Index==6)UseSelection();
    else if(Index==7)PassSelection();
    else if(Index==8)DropSelection();
    else if(Index==9)ResumePlay();
}
void ATinyController::CursorUp()
{
    if(Screen==4&&Drag>=0)
    {
        const int Index=Hover();
        if(Index>=0&&Index<6&&Index!=Drag)Quick(Index);
    }
    Drag=-1;
}
void ATinyController::UseSelection()
{
    if(Screen!=4)return;
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero||!CanActivateTool(Hero,Hero->Pack->At(Selection)))return;
    const uint8 Item=Hero->Pack->At(Selection);
    ResumePlay();
    Hero->Pack->ServerUse(Selection,Item);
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
    const FPackLayout Layout(Canvas->SizeX,Canvas->SizeY,PC->OpenedAt);
    const float S=Layout.Scale, L=Layout.L,T=Layout.T;
    UFieldPack* Pack=Hero->Pack;
    const int Focus=PC->Selection, Hover=PC->Hover();
    const uint8 Id=Pack->At(Focus);
    const auto& Data=UFieldPack::Spec(Id);
    const FLinearColor Milk(.92f,.988f,.956f),Honey(1.f,.59f,.155f),Mint(.36f,.89f,.74f),
        Pale(.52f,.72f,.69f),Ink(.006f,.024f,.024f),Rail(.56f,.84f,.78f,.18f),Dim(.31f,.42f,.4f);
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
    const bool CanUse=CanActivateTool(Hero,Id);
    const bool CanDrop=Id&&Hero->CanAct()&&!Hero->bGliding&&Hero->GetCharacterMovement()->IsMovingOnGround();
    const auto* Mate=CanDrop?Pack->Neighbor():nullptr;
    const float Load=float(Pack->Weight())/float(UFieldPack::Capacity);
    const FString Units=PC->bEnglish?TEXT("g"):TEXT("г");
    DrawRect(FLinearColor(.001f,.007f,.009f,.34f),0,0,Canvas->SizeX,Canvas->SizeY);
    Box(3,7,Grid::W,Grid::H,FLinearColor(0,0,0,.29f));
    Box(0,0,Grid::W,Grid::H,FLinearColor(.004f,.018f,.022f,.94f));
    Box(581,0,411,Grid::H,FLinearColor(.018f,.063f,.063f,.45f));
    Frame(0,0,Grid::W,Grid::H,1,Rail);
    Icon(6,25,10,68);
    Text(Tr(TEXT("Рюкзак"),TEXT("Backpack")),105,21,25,Milk);
    Text(FString::Printf(TEXT("%d  /  %d %s"),Pack->Weight(),UFieldPack::Capacity,*Units),376,26,12,Pale);
    Box(376,54,174,4,Rail);
    Box(376,54,174.f*FMath::Min(1.f,Load),4,Load>.85f?Honey:Mint);
    Box(34,85,516,1,Rail);
    Text(Tr(TEXT("БЫСТРЫЙ ДОСТУП"),TEXT("QUICK SLOTS")),34,95,10.5f,Mint);
    int Occupied=0;
    for(int I=0;I<6;I++)
    {
        const float X=Grid::CellX(I),Y=Grid::CellY(I);
        const bool Active=I==Focus,Over=I==Hover;
        const auto Item=Pack->At(I);
        const auto& Tool=UFieldPack::Spec(Item);
        if(Item)++Occupied;
        Box(X,Y,Grid::Slot,Grid::Slot,Active?FLinearColor(.32f,.17f,.046f,.4f):
            Over?FLinearColor(.12f,.34f,.29f,.53f):FLinearColor(.07f,.15f,.15f,Item?.31f:.12f));
        if(Active||Over||!Item)Frame(X,Y,Grid::Slot,Grid::Slot,Active?2.f:1.f,Active?Honey:Over?Mint:Rail);
        if(Item)
        {
            Icon(Item,X+23,Y+5,118);
            Text(Tr(Tool.Ru,Tool.En),X+82,Y+130,11.5f,Active?Honey:Milk,true);
            if(Item==2&&Pack->bLight)Text(Tr(TEXT("ВКЛ"),TEXT("ON")),X+142,Y+10,9.5f,Mint,true);
        }
        else
        {
            Box(X+72,Y+81,20,2,Rail);
            Box(X+81,Y+72,2,20,Rail);
        }
        Box(X+9,Y+9,23,23,Active?Honey:Ink);
        Text(FString::FromInt(I+1),X+20.5f,Y+11,11.5f,Active?Ink:Pale,true);
    }
    Text(FString::Printf(TEXT("%d  /  6"),Occupied),525,95,10.5f,Pale,true);
    Text(Tr(TEXT("ПРЕДМЕТ"),TEXT("ITEM")),614,34,10.5f,Mint);
    Frame(890,23,68,40,1,Hover==9?Honey:Rail);
    Text(TEXT("Tab"),924,33,11.5f,Hover==9?Honey:Milk,true);
    if(Id)
    {
        Icon(Id,672,74,228);
        Text(FString::Printf(TEXT("%d %s"),Data.Grams,*Units),926,286,11.5f,Mint,true);
    }
    else Icon(6,706,115,158);
    Text(Tr(Data.Ru,Data.En),614,306,20,Milk);
    Box(614,353,344,1,Rail);
    TArray<FString> Words;
    Tr(Data.UseRu,Data.UseEn).ParseIntoArrayWS(Words);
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
    case 2: Action=Pack->bLight?Tr(TEXT("Выключить"),TEXT("Switch off")):Tr(TEXT("Включить"),TEXT("Switch on"));break;
    case 3: Action=Hero->bGliding?Tr(TEXT("Сложить купол"),TEXT("Fold canopy")):Tr(TEXT("Раскрыть купол"),TEXT("Deploy canopy"));break;
    case 4: Action=Tr(TEXT("Лечиться"),TEXT("Heal"));break;
    case 5: Action=Tr(TEXT("Спуститься"),TEXT("Descend"));break;
    }
    const TCHAR* Key[]={TEXT("Enter"),TEXT("Q"),TEXT("X")};
    FString Actions[]={Action,Tr(TEXT("Передать"),TEXT("Give")),Tr(TEXT("Выбросить"),TEXT("Drop"))};
    if(Mate&&Mate->GetPlayerState())
    {
        const auto MateName=Mate->GetPlayerState()->GetPlayerName();
        if(Measure->Measure(Actions[1]+TEXT("  ·  ")+MateName,FontAt(12.5f)).X<181.f*S)Actions[1]+=TEXT("  ·  ")+MateName;
    }
    for(int I=0;I<3;I++)
    {
        const bool Possible=I==0?CanUse:I==1?Mate!=nullptr:CanDrop;
        const bool Active=Possible&&(I+6==Hover||I==0);
        const float X=Grid::ActionX(I),Y=Grid::ActionY,W=Grid::ActionW(I);
        const auto Shade=Active?Ink:(Possible?Milk:Dim);
        Box(X,Y,W,Grid::ActionH,Active?(I==0?Honey:Mint):FLinearColor(.12f,.27f,.25f,Possible?.53f:.15f));
        const float KeyWidth=I==0?58.f:30.f;
        Frame(X+14,Y+13,KeyWidth,29,1,Active?Ink:Possible?Pale:Rail);
        Text(Key[I],X+14+KeyWidth*.5f,Y+18,11.f,Shade,true);
        Text(Actions[I],X+KeyWidth+29,Y+16,12.5f,Shade);
    }
    Box(34,577,516,1,Rail);
    Text(Tr(TEXT("Перетащите предмет или нажмите 1–6"),TEXT("Drag an item or press 1–6 to reassign")),34,589,11,Pale);
    Text(PC->bSaveError?Tr(TEXT("Ошибка записи"),TEXT("Save failed")):
        PC->GetNetMode()==NM_Standalone?Tr(TEXT("Игра на паузе"),TEXT("Paused")):
        Tr(TEXT("Игра продолжается"),TEXT("Game in progress")),786,589,11,PC->bSaveError?Honey:Mint,true);
    if(PC->Drag>=0&&Id&&Hover!=PC->Drag)
    {
        float X,Y;
        if(PC->GetMousePosition(X,Y))Icon(Id,(X-L)/S-43,(Y-T)/S-43,86);
    }
}
