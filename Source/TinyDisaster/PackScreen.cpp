#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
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
        float L,T,Scale;
        FPackLayout(float W,float H,double Start)
        {
            Scale=FMath::Min(W/1180.f,H/910.f);
            const double Fade=FMath::Clamp((FPlatformTime::Seconds()-Start)/.18,0.,1.);
            L=(W-1000*Scale)*.5f;
            T=(H-650*Scale)*.5f+24*Scale*FMath::Square(1.-Fade);
        }
        int32 Hit(float X,float Y) const
        {
            X=(X-L)/Scale;Y=(Y-T)/Scale;
            if(X>=897&&Y>=15&&Y<75&&X<985)return 9;
            for(int I=0;I<6;I++)
            {
                const float U=X-44-178*(I%3), V=Y-120-178*(I/3);
                if(U>=0&&U<=162&&V>=0&&V<=162)return I;
            }
            if(Y>=519&&Y<574&&X>=43&&X<951)return 6+int((X-43)/303);
            return -1;
        }
    };
}

void ATinyController::Inventory()
{
    if(Screen==4){ResumePlay();return;}
    const auto* Hero=Cast<ATinyCharacter>(GetPawn());
    const auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(Screen||!Hero||!Hero->CanAct()||!Match||Match->bLobby||Match->DeliveredMask==7)return;
    UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Satchel")),.72f);
    ShowScreen(4);
}
void ATinyController::Quick(int Index)
{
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
    if(!Hero||!Hero->Pack->At(Selection)||Hero->Pack->At(Selection)==7)return;
    ResumePlay();
    Quick(Selection);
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
    const FLinearColor Milk(.99f,.89f,.72f),Honey(1.f,.58f,.145f),Pale(.78f,.71f,.63f),
        Ink(.023f,.016f,.014f,.93f),Rail(.96f,.85f,.72f,.19f),Dim(.42f,.38f,.33f);
    auto Tr=[&](const TCHAR* A,const TCHAR* B){return PC->L(A,B);};
    auto Box=[&](float X,float Y,float W,float H,FLinearColor Shade)
    {
        DrawRect(Shade,L+X*S,T+Y*S,W*S,H*S);
    };
    auto Text=[&](const FString& Str,float X,float Y,float Size,FLinearColor Tint,bool Center=false)
    {
        // Canvas validates a UFont even when the requested size comes from Slate.
        const FSlateFontInfo Font(GEngine->GetMediumFont(),FMath::Max(7,FMath::RoundToInt(Size*S*9.85f)),Size>1.5f?TEXT("Bold"):TEXT("Regular"));
        FCanvasTextItem Line(FVector2D(FMath::RoundToInt(L+X*S),FMath::RoundToInt(T+Y*S)),FText::FromString(Str),Font,Tint);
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
    DrawRect(FLinearColor(.014f,.008f,.004f,.17f),0,0,Canvas->SizeX,Canvas->SizeY);
    Box(0,4,1000,650,FLinearColor(0,0,0,.3f));
    Box(0,0,1000,650,Ink);
    Frame(0,0,1000,650,1.5f,Rail);
    Icon(6,32,10,69);
    Text(Tr(TEXT("Рюкзак"),TEXT("Backpack")),115,21,2.56f,Milk);
    Text(FString::Printf(TEXT("%d / %d %s"),Pack->Weight(),UFieldPack::Capacity,PC->bEnglish?TEXT("g"):TEXT("г")),673,24,1.22f,Pale);
    Box(674,58,175,5,Rail);Box(674,58,175.f*Pack->Weight()/float(UFieldPack::Capacity),5,Honey);
    Frame(906,25,53,36,1.5f,Hover==9?Honey:Rail);
    Text(TEXT("Esc"),932,32,1.03f,Milk,true);
    Box(42,88,916,1,Rail);
    for(int I=0;I<6;I++)
    {
        const float X=44+178*(I%3),Y=120+178*(I/3);
        const bool Active=I==Focus;
        Box(X,Y,162,162,Active?FLinearColor(.45f,.235f,.06f,.22f):FLinearColor(.01f,.009f,.008f,.39f));
        Frame(X,Y,162,162,Active?3:1.5,Active||I==Hover?Honey:Rail);
        Icon(Pack->At(I),X+11,Y+11,140);
        Text(FString::FromInt(I+1),X+12,Y+8,1.12f,Active?Honey:Pale);
        if(Pack->At(I)==2&&Pack->bLight)Box(X+135,Y+13,12,12,Honey);
    }
    Box(593,116,1,350,Rail);
    Text(Tr(Data.Ru,Data.En),624,115,1.98f,Milk);
    Box(624,164,334,1,Rail);
    Icon(Id,681,166,207);
    if(Id)Text(FString::Printf(TEXT("%d %s"),Data.Grams,PC->bEnglish?TEXT("g"):TEXT("г")),884,336,1.09f,Honey);
    TArray<FString> Words;
    Tr(Data.UseRu,Data.UseEn).ParseIntoArrayWS(Words);
    FString Row;
    float Base=376;
    for(auto& Word:Words)
    {
        FString Next=Row.IsEmpty()?Word:Row+TEXT(" ")+Word;
        float TW,TH;
        GetTextSize(Next,TW,TH,GEngine->GetMediumFont(),1.15f*S);
        if(!Row.IsEmpty()&&TW>310*S){Text(Row,624,Base,1.15f,Pale);Base+=25;Row=Word;}
        else Row=Next;
    }
    Text(Row,624,Base,1.15f,Pale);
    Box(42,489,916,1,Rail);
    const auto* Mate=Pack->Neighbor();
    FString Actions[]={Tr(TEXT("Enter    Применить"),TEXT("Enter    Use")),Tr(TEXT("F    Передать"),TEXT("F    Give")),Tr(TEXT("X    Выбросить"),TEXT("X    Drop"))};
    if(Mate&&Mate->GetPlayerState())Actions[1]+=TEXT("  ·  ")+Mate->GetPlayerState()->GetPlayerName();
    for(int I=0;I<3;I++)
    {
        const bool Possible=Id&&(I!=1||Mate)&&(I!=0||Id!=7);
        const bool Active=Possible&&(I+6==Hover||(Hover<6&&!I));
        const float X=43+303*I;
        Box(X,519,289,55,Active?Honey:FLinearColor(.2f,.16f,.13f,.27f));
        Frame(X,519,289,55,1,Rail);
        Text(Actions[I],X+144,534,1.2f,Active?Ink:(Possible?Milk:Dim),true);
    }
    Text(Tr(TEXT("Быстрый доступ    •    Перетащите предмет или нажмите 1–6"),TEXT("Quick slots    •    Drag an item or press 1–6")),44,599,1.07f,Pale);
    Text(PC->bSaveError?Tr(TEXT("Ошибка записи"),TEXT("Save failed")):(PC->GetNetMode()==NM_Standalone?Tr(TEXT("Пауза"),TEXT("Paused")):Tr(TEXT("Игра продолжается"),TEXT("Game in progress"))),843,599,1.07f,Honey,true);
    if(PC->Drag>=0&&Id&&Hover!=PC->Drag)
    {
        float X,Y;
        if(PC->GetMousePosition(X,Y))Icon(Id,(X-L)/S-43,(Y-T)/S-43,86);
    }
}
