#include "PopSet.h"
#include "TinyMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

UPopSet::UPopSet()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickInterval=1.f/30.f;
    PrimaryComponentTick.bAllowTickOnDedicatedServer=false;
}

void UPopSet::BeginPlay()
{
    Super::BeginPlay();
    const FVector Origin(-2690,-4850,0);
    // Components owned by the disaster manager must not follow the vacuum's root.
    auto Place=[this](USceneComponent* C,const FVector& Location)
    {
        C->SetupAttachment(GetOwner()->GetRootComponent());
        C->SetAbsolute(true,true,true);
        C->SetWorldLocationAndRotation(Location,FRotator::ZeroRotator);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    auto Part=[&](const TCHAR* Key,FVector P,bool bShadow=true)
    {
        const FString Path=FString::Printf(TEXT("/Game/Pop/SM_%s.SM_%s"),Key,Key);
        auto* C=NewObject<UStaticMeshComponent>(GetOwner());
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCastShadow(bShadow);
        Place(C,P);
        return C;
    };
    const bool bRender=GetNetMode()!=NM_DedicatedServer;
    if(bRender)
    {
        Part(TEXT("Selvage"),FVector(486,-162,0),false);
        Part(TEXT("Estuary"),FVector(0,-8078,5356.8),false);
    }
    auto* Den=Part(TEXT("Den"),Origin);
    if(!Den->GetStaticMesh())
    {
        SetComponentTickEnabled(false);
        return;
    }
    // Keep the original level editable and retain the licensed bench tools.
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* C=It->GetStaticMeshComponent();
        if(!C->GetStaticMesh())continue;
        const FName Key=C->GetStaticMesh()->GetFName();
        if(Key!=TEXT("MakerDen") && Key!=TEXT("BaseKit"))continue;
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetHiddenInGame(true);
    }

    // Broad supports only. In particular, the side portal has 236 x 230 units
    // of clearance and the front of the cargo tray matches ATinyState::Crate().
    int32 Serial=0;
    auto Block=[&](FVector P,FVector Size)
    {
        const FName Id(*FString::Printf(TEXT("PopSupport_%d"),Serial++));
        auto* C=NewObject<UBoxComponent>(GetOwner(),Id);
        C->SetNetAddressable();
        C->SetBoxExtent(Size*.5,false);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        C->SetCollisionObjectType(ECC_WorldStatic);
        C->SetGenerateOverlapEvents(false);
        C->CanCharacterStepUpOn=ECB_Yes;
        Place(C,Origin+FVector(P.X,-P.Y,P.Z));
    };
    Block({0,515,4.5},{1548,1055,9});
    Block({15,325,12},{900,483,7});
    Block({-763,52.5,210},{17,105,418});
    Block({-763,692.5,210},{17,703,418});
    Block({-763,223,329},{17,236,179});
    Block({763,522,210},{17,1044,418});
    Block({0,1040,211},{1548,16,416});
    Block({-575,890,107},{282,238,196});
    Block({-634,866,251},{108,108,89});
    Block({-7,899,115},{835,230,16.6});
    for(int32 X:{-367,346})
        for(int32 Y:{817,970})Block(FVector(X,Y,60),{29,31,102});
    Block({166,884,58},{206,182,84});
    Block({-49,901,146},{266,136,45});
    Block({-49,901,258},{227,40,184});
    Block({-269,907,210},{152,145,172});
    Block({585,835,101},{263,336,186});

    if(!bRender)return;
    auto Light=[&](FVector P,FLinearColor Color,float Power,float Radius)
    {
        auto* C=NewObject<UPointLightComponent>(GetOwner());
        C->SetIntensityUnits(ELightUnits::Candelas);
        C->SetAttenuationRadius(Radius);
        C->SetLightColor(Color);
        C->SetSourceRadius(16.f);
        C->SetIntensity(Power);
        C->SetCastShadows(false);
        Place(C,P);
        return C;
    };
    Light({-2448,-5774,228},{1.f,.61f,.34f},4.5f,440.f);
    Light({-2751,-5210,320},{1.f,.79f,.59f},7.2f,935.f);
    Flux=Light({-2739,-5707,249},{.13f,.88f,1.f},.85f,412.f);
    Dial=Part(TEXT("Iris"),{-2739,-5751,249},false);
    for(int32 I=0;I<3;++I)
    {
        auto* Cell=Part(TEXT("Cell"),FVector(-2721+36*I,-5679,151),false);
        Cell->SetVisibility(false);
        Display.Add(Cell);
    }
    // The loose actors are consumed by the server. Their fitted versions no
    // longer move or accept input. The tray, not the contacts, supports players.
    const TCHAR* Models[]={TEXT("Battery"),TEXT("Chip"),TEXT("Gear")};
    const FVector Sockets[]={{-2180,-5685,163},{-2106,-5685,163},{-2045,-5685,163}};
    for(int32 I=0;I<3;++I)
    {
        auto* Fitted=NewObject<UStaticMeshComponent>(GetOwner());
        const FString Path=FString::Printf(TEXT("/Game/Props/%s.%s"),Models[I],Models[I]);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        Fitted->SetStaticMesh(Mesh);
        Fitted->SetVisibility(false);
        Fitted->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Fitted->SetGenerateOverlapEvents(false);
        const float Bottom=Mesh?Mesh->GetBounds().Origin.Z-Mesh->GetBounds().BoxExtent.Z:0.f;
        Place(Fitted,Sockets[I]-FVector(0,0,Bottom));
        Fitted->SetWorldRotation(FRotator(0,90,0));
        Display.Add(Fitted);
    }
}

void UPopSet::TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,TickType,Tick);
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||!Dial||!Flux)return;
    const int32 Progress=State->Mission==10?State->Fitted:State->DeliveredMask;
    const int32 Installed=(State->Mission==10||State->Mission==0)?Progress:0;
    const int32 Pattern=Progress|(Installed<<3);
    if(Mask!=Pattern)
    {
        Mask=Pattern;
        for(int32 I=0;I<Display.Num();++I)Display[I]->SetVisibility((Mask&(1<<I))!=0);
    }
    const float Charge=FMath::CountBits(uint32(Progress))/3.f;
    const float Calibration=float(State->Tuned)/FMath::Max(1,State->Order.Len());
    const float Target=State->Mission==10&&State->DeliveredMask!=7?.60f*Charge+.4f*Calibration:Charge;
    Energy=FMath::FInterpTo(Energy,Target,Dt,3.5f);
    const float Pulse=FMath::Sin(float(State->GetServerWorldTimeSeconds())*3.f);
    Flux->SetIntensity(.85f+Energy*(3.8f+.68f*Pulse));
    Dial->AddLocalRotation(FRotator(Dt*(3.f+76.f*Energy*Energy),0,0));
}
