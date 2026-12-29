#include "HideoutScene.h"
#include "TinyMode.h"
#include "TinyController.h"
#include "TinyItem.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace HideoutArt
{
    // SM_Den already supplies the optical bench and cargo tray, including
    // their moving parts and collision. Fit the drawers under the free span.
    // Leave its 236 cm side passage and all three delivery sockets clear.
    struct FStation
    {
        const TCHAR* Mesh;
        FVector Origin;
        float Yaw;
        float Scale;
        FVector Focus;
        FVector CabinetExtent;
    };

    const FStation Stations[] = {
        {TEXT("ToolChest"),  {-2707,-5688,9},    0, .46f, {-2490,-5648,133}, {161,77,47}},
        {TEXT("Outfitter"),  {-3374,-5472,9},  -90, .90f, {-3303,-5472,137}, {119,67,143}},
        {TEXT("Vault"),      {-3186,-5644,232},  0, .55f, {-3186,-5625,232}, FVector::ZeroVector},
        {TEXT("Clinic"),     {-3384,-5282,9},  -90, .86f, {-3327,-5282,129}, {84,61,134}},
        {TEXT("AtlasBoard"), {-2107,-5872,286},  0, .52f, {-2107,-5856,286}, FVector::ZeroVector},
        // The damaged instrument is the menu model. Add only the new inner
        // gimbal to the existing room-space iris once diagnostics are fitted.
        {TEXT("Resizer"),    {-2739,-5751,249},  0, 0.f,  {-2739,-5688,241}, FVector::ZeroVector},
        {TEXT("Locker"),     {-1982,-4946,9},   90, .62f, {-2026,-4946,112}, {132,68,142}},
        {TEXT("Showcase"),   {-3411,-5073,302},-90, .76f, {-3370,-5073,345}, {119,52,60}}
    };

    UStaticMesh* Load(const TCHAR* Mesh)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Hideout/SM_%s.SM_%s"),Mesh,Mesh));
    }
}

FVector AHideoutScene::Station(int32 Index)
{
    return Index>=0 && Index<int32(UE_ARRAY_COUNT(HideoutArt::Stations)) ?
        HideoutArt::Stations[Index].Focus : FVector::ZeroVector;
}

UStaticMesh* AHideoutScene::StationMesh(int32 Index)
{
    return Index>=0 && Index<int32(UE_ARRAY_COUNT(HideoutArt::Stations)) ?
        HideoutArt::Load(HideoutArt::Stations[Index].Mesh) : nullptr;
}

AHideoutScene::AHideoutScene()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Hideout"));
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    PrimaryActorTick.bAllowTickOnDedicatedServer=false;
    PrimaryActorTick.TickInterval=1.f/30.f;
}

void AHideoutScene::BeginPlay()
{
    Super::BeginPlay();
    auto Attach=[this](USceneComponent* C,FVector Location,float Yaw)
    {
        C->SetupAttachment(RootComponent);
        C->SetRelativeLocationAndRotation(Location,FRotator(0,Yaw,0));
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    auto Part=[this,&Attach](const TCHAR* Name,FVector Location,float Yaw=0.f,float Scale=1.f)
    {
        auto* C=NewObject<UStaticMeshComponent>(this);
        C->SetStaticMesh(HideoutArt::Load(Name));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCastShadow(true);
        C->SetRelativeScale3D(FVector(Scale));
        C->SetCullDistance(5500.f);
        Attach(C,Location,Yaw);
        return C;
    };
    const bool bRender=GetNetMode()!=NM_DedicatedServer;
    for(const auto& Item:HideoutArt::Stations)
    {
        if(bRender&&Item.Scale>0.f)Part(Item.Mesh,Item.Origin,Item.Yaw,Item.Scale);
        if(Item.CabinetExtent.IsZero())continue;
        const FVector Extent=Item.CabinetExtent*Item.Scale;
        auto* Box=NewObject<UBoxComponent>(this);
        Box->InitBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetGenerateOverlapEvents(false);
        Box->CanCharacterStepUpOn=ECB_Yes;
        Attach(Box,Item.Origin+FVector(0,0,Extent.Z),Item.Yaw);
    }
    if(!bRender)return;

    const auto& Case=HideoutArt::Stations[7];
    for(int32 I=0;I<3;++I)
    {
        const FVector Hook=FRotator(0,Case.Yaw,0).RotateVector(FVector((I-1)*73.,43.,71.)*Case.Scale);
        Medals.Add(Part(TEXT("Badge"),Case.Origin+Hook,Case.Yaw,Case.Scale));
    }
    // Four additional pieces rest on the existing cabinet top. Their
    // collision stays off and the scale fits each original mesh's bounds.
    const TCHAR* Keepsakes[]={TEXT("/Game/Props/Chip.Chip"),TEXT("/Game/Props/Button.Button"),
        TEXT("/Game/Props/Marble.Marble"),TEXT("/Game/Hideout/SM_Badge.SM_Badge")};
    for(int32 I=0;I<4;++I)
    {
        auto* Item=NewObject<UStaticMeshComponent>(this);
        Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Item->SetCastShadow(false);
        Item->SetCullDistance(3600.f);
        FVector At=Case.Origin+FRotator(0,Case.Yaw,0).RotateVector(FVector((I-1.5)*56.,26.,126.)*Case.Scale);
        if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,Keepsakes[I]))
        {
            Item->SetStaticMesh(Mesh);
            const auto Bounds=Mesh->GetBounds();
            const double Scale=19./FMath::Max(1.,double(Bounds.SphereRadius));
            At.Z+=Scale*(Bounds.BoxExtent.Z-Bounds.Origin.Z);
            Item->SetRelativeScale3D(FVector(Scale));
        }
        Attach(Item,At,Case.Yaw);
        Medals.Add(Item);
    }
    Loupe=Part(TEXT("Loupe"),{-3176,-5798,207.5},-131.f,.70f);
    Switchgear=Part(TEXT("Switchgear"),{-2690,-5492,355},0.f,.86f);
    // Hang the lighting rail from the sofa lining, clear of the older
    // garland. The twine shares the visibility of the laboratory tier.
    if(auto* Twine=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Gear/SM_Line.SM_Line")))
        for(int32 Clip:{-570,-285,285,570})
        {
            auto* Tie=NewObject<UStaticMeshComponent>(this);
            Tie->SetupAttachment(Switchgear);
            Tie->SetStaticMesh(Twine);
            Tie->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Tie->SetCanEverAffectNavigation(false);
            Tie->SetGenerateOverlapEvents(false);
            Tie->SetCastShadow(false);
            Tie->SetCullDistance(2750.f);
            Tie->SetRelativeScale3D(FVector(1.7,1.7,.79));
            Tie->SetRelativeLocation(FVector(Clip,0,88));
            Tie->RegisterComponent();
        }
    Analyzer=Part(TEXT("Analyzer"),{-2901,-5679,9},0.f,.72f);
    Gimbal=Part(TEXT("Gimbal"),HideoutArt::Stations[5].Origin+FVector(0,11,0),0.f,.81f);
    Gimbal->SetCastShadow(false);
    Part(TEXT("CellLabel"),{-43000,-2500,2700.3},-11.f)->SetCastShadow(false);
    Regulator=Part(TEXT("Energy"),{-2707,-5688,52.24},0.f,.69f);
    SampleGear=NewObject<UStaticMeshComponent>(this);
    SampleGear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SampleGear->SetGenerateOverlapEvents(false);
    SampleGear->SetCastShadow(false);
    SampleGear->SetCullDistance(3100.f);
    if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Props/Gear.Gear")))
    {
        SampleGear->SetStaticMesh(Mesh);
        SampleScale=float(25./FMath::Max(1.,double(Mesh->GetBounds().SphereRadius)));
    }
    Attach(SampleGear,HideoutArt::Stations[5].Origin+FVector(0,15,0),0);

    auto Light=[this,&Attach](FVector Location,FLinearColor Color,float Candelas,float Radius)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetCastShadows(false);
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetIntensity(Candelas);
        L->SetSourceRadius(17.f);
        L->SetAttenuationRadius(Radius);
        L->SetLightColor(Color);
        Attach(L,Location,0);
        return L;
    };
    Light({-3174,-5265,301},{1.f,.71f,.44f},3.6f,580.f);
    Light({-2177,-4977,258},{1.f,.81f,.66f},1.5f,355.f);
    ReadingLight=Light({-3120,-5710,274},{1.f,.76f,.47f},1.8f,296.f);
    PulseLight=Light({-2780,-5638,211},{.12f,.75f,1.f},.76f,314.f);
    Present(Tier,Chapter,Accomplishments);
}

void AHideoutScene::Present(int32 BaseLevel,int32 StoryStep,int32 TrophyCount)
{
    Tier=BaseLevel;
    if(Chapter!=StoryStep)bPulseHeard=false;
    Chapter=StoryStep;
    Accomplishments=TrophyCount;
    if(!Gimbal)return;
    const auto* OwnerPC=Cast<ATinyController>(GetWorld()->GetFirstPlayerController());
    const int32 Collection=OwnerPC&&OwnerPC->Profile?OwnerPC->Profile->Personal.Collection:0;
    const int32 Bits[]={1,2,4,32};
    for(int32 I=0;I<Medals.Num();++I)
        Medals[I]->SetVisibility(I<3?I<TrophyCount:(Collection&Bits[I-3])!=0);
    Loupe->SetVisibility(Tier>=2);
    ReadingLight->SetVisibility(Tier>=2);
    Switchgear->SetVisibility(Tier>=3,true);
    Analyzer->SetVisibility(Chapter>=4);
    Gimbal->SetVisibility(Chapter>=4);
    Regulator->SetVisibility(Chapter>=10);
    SampleGear->SetVisibility(Chapter>=10);
    PulseLight->SetVisibility(Chapter>=5);
    SetActorTickEnabled(Chapter>=5);
}

void AHideoutScene::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Phase=FMath::Fmod(Phase+DeltaSeconds,18.f);
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC)return;
    FVector Eye;
    FRotator Look;
    PC->GetPlayerViewPoint(Eye,Look);
    if(FVector::DistSquared(Eye,Station(5))>3600.*3600.)return;
    if(Chapter<10)
    {
        Gimbal->SetRelativeRotation(FRotator(20.f*Phase,0.f,0.f));
        PulseLight->SetIntensity(.76f+.28f*FMath::Sin(Phase*PI*2.f/3.f));
        return;
    }
    // Every peer samples the same test pulse. A save loaded after the
    // experiment shows the enlarged gear without replaying its sound.
    const auto* S=GetWorld()->GetGameState<ATinyState>();
    if(!S)return;
    const double T=S->GetServerWorldTimeSeconds();
    const float Age=Chapter<11?-1.f:(S->SamplePulseAt<0.?5.f:float(T-S->SamplePulseAt));
    if(!bPulseHeard&&Age>=0.f&&Age<1.f)
    {
        bPulseHeard=true;
        UGameplayStatics::PlaySoundAtLocation(this,TinyAudio::Find(TEXT("Transfer")),Station(5),.48f,1.17f);
    }
    const float Growth=FMath::SmoothStep(.4f,1.8f,Age);
    const float Pulse=FMath::SmoothStep(0.f,.4f,Age)*(1.f-FMath::SmoothStep(.5f,2.1f,Age));
    // The powered ring oscillates after the reference test. The
    // counter holds two divisions for 0.8 seconds before the echo arrives.
    float Diameter=1.f+2.f*Growth;
    if(Chapter>=12)
    {
        Diameter=3.f-.38f*Pulse*FMath::Abs(FMath::Sin(Age*11.f));
        if(Chapter>=15)
        {
            Diameter=3.f-FMath::SmoothStep(.15f,.7f,Age)+.5f*FMath::SmoothStep(1.5f,1.95f,Age);
            PulseLight->SetLightColor(Age<1.5f?FLinearColor(.12f,1.f,.75f):FLinearColor(1.f,.32f,.11f));
        }
    }
    Gimbal->SetRelativeRotation(FRotator(20.*T+360.*Growth,0.,0.));
    SampleGear->SetRelativeRotation(FRotator(0.,0.,90.));
    SampleGear->SetRelativeScale3D(FVector(SampleScale*Diameter/3.f));
    PulseLight->SetIntensity(1.2f+4.6f*Pulse);
}
