#include "PopSet.h"
#include "TinyMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace PopInterior
{
    // On bare wood between walking lanes. The box sleeves have open ends
    // on both sides, so a crouching explorer cannot be cornered inside.
    const FVector Refuges[]={{2650,4750,0},{-11200,-3360,0},{-14900,3520,0},{-25000,-4100,0}};
}

bool UPopSet::ShelterAt(const FVector& P)
{
    if(P.Z<0.||P.Z>=287.)return false;
    for(const FVector& Centre:PopInterior::Refuges)
        if(FMath::Abs(P.X-Centre.X)<=319.&&FMath::Abs(P.Y-Centre.Y)<=269.)return true;
    return false;
}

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
        for(const TCHAR* Print:{TEXT("Print1"),TEXT("Print2"),TEXT("Print3")})
            Part(Print,FVector(0,-8078,5356.8),false);
        // The two landscape frames share the same UV layout. Fit each print
        // to the existing mat and compensate its source triptych pivot.
        auto Frame=[&](const TCHAR* Path,FVector Centre,double W,double H,double Yaw)
        {
            auto* Art=Part(TEXT("Print2"),Centre,false);
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,Path);
            UStaticMesh* Mesh=Art->GetStaticMesh();
            if(!Mesh||!Mat){Art->SetVisibility(false);return;}
            const auto Bounds=Mesh->GetBounds();
            const FVector Scale(W/(2.*Bounds.BoxExtent.X),1.,H/(2.*Bounds.BoxExtent.Z));
            const FRotator Facing(0,Yaw,0);
            Art->SetMaterial(0,Mat);
            Art->SetWorldScale3D(Scale);
            Art->SetWorldLocationAndRotation(Centre-Facing.RotateVector(Bounds.Origin*Scale),Facing);
        };
        Frame(TEXT("/Game/Pop/M_Print4.M_Print4"),{-33966,-468,6030},4104,2581,-90);
        Frame(TEXT("/Game/Pop/M_Print5.M_Print5"),{-9435.6,-8036,7772.4},3157,2046,0);
    }
    auto* Den=Part(TEXT("Den"),Origin);
    if(!Den->GetStaticMesh())
    {
        SetComponentTickEnabled(false);
        return;
    }
    AActor* ShellActor=nullptr;
    // Keep the original level editable and retain the licensed bench tools.
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* C=It->GetStaticMeshComponent();
        if(!C->GetStaticMesh())continue;
        const FName Key=C->GetStaticMesh()->GetFName();
        // Keep the floor on its original level actor, including on a
        // dedicated server. Render-only folds can never obstruct a pawn or
        // catch a rope, independently of Nanite fallback section ordering.
        const bool Shell=Key==TEXT("LivingShell");
        if(Shell)ShellActor=*It;
        if(Shell||Key==TEXT("LivedIn"))
        {
            const TCHAR* Path=Shell?TEXT("/Game/Kitchen/SM_Contact.SM_Contact"):
                                    TEXT("/Game/Pop/SM_DeskProps.SM_DeskProps");
            if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path))
            {
                auto* Solid=NewObject<UStaticMeshComponent>(*It,TEXT("StaticContactGeometry"));
                Solid->SetNetAddressable();
                Solid->SetMobility(EComponentMobility::Static);
                Solid->SetupAttachment(C);
                Solid->SetStaticMesh(Mesh);
                Solid->SetCollisionProfileName(TEXT("BlockAll"));
                Solid->SetGenerateOverlapEvents(false);
                Solid->SetCanEverAffectNavigation(false);
                Solid->CanCharacterStepUpOn=ECB_Yes;
                Solid->SetVisibility(false);
                Solid->SetHiddenInGame(true);
                Solid->SetCastShadow(false);
                Solid->RegisterComponent();
                if(Shell)C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
            continue;
        }
        if(Key==TEXT("Voile"))C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
    Block({585,835,86},{263,336,154});
    for(int32 Side:{461,709})Block({double(Side),835,181},{13,321,36});
    Block({585,992,181},{261,14,36});
    Block({731,418,243},{42,456,278});

    // Three traces of earlier trials, placed where the team can inspect
    // them while following the room routes. Match the physical device case.
    for(FVector P:{FVector(740,-2170,34),FVector(-15200,5370,1),FVector(4250,-3540,1)})
    {
        if(bRender)Part(TEXT("Relay"),P);
        Block({P.X-Origin.X,Origin.Y-P.Y,P.Z+20.},{155,97,40});
    }
    // The vacuum deliberately ignores components on its own actor. Attach
    // shelter collision to the stationary level shell for all query channels.
    for(int32 I=0;I<UE_ARRAY_COUNT(PopInterior::Refuges);++I)
    {
        const FVector Centre=PopInterior::Refuges[I];
        if(bRender)Part(I%2?TEXT("Parcel"):TEXT("Folio"),Centre);
        auto Wall=[&](FVector Offset,FVector Size)
        {
            auto* Owner=ShellActor?ShellActor:GetOwner();
            auto* C=NewObject<UBoxComponent>(Owner,FName(*FString::Printf(TEXT("Refuge_%d"),Serial++)));
            C->SetNetAddressable();
            C->SetCollisionProfileName(TEXT("BlockAll"));
            C->SetGenerateOverlapEvents(false);
            C->CanCharacterStepUpOn=ECB_Yes;
            C->SetBoxExtent(Size*.5,false);
            C->SetCanEverAffectNavigation(false);
            C->SetupAttachment(Owner->GetRootComponent());
            C->SetAbsolute(true,true,true);
            C->SetWorldLocationAndRotation(Centre+Offset,FRotator::ZeroRotator);
            C->RegisterComponent();
        };
        Wall({0,0,306},{760,560,36});
        for(int Side:{-1,1})Wall({352.*Side,0,144},{54,560,288});
    }
    if(!bRender)return;
    Part(TEXT("Signs"),Origin,false);
    auto Light=[&](FVector P,FLinearColor Color,float Power,float Radius)
    {
        auto* C=NewObject<UPointLightComponent>(GetOwner());
        C->SetIntensityUnits(ELightUnits::Candelas);
        C->SetAttenuationRadius(Radius);
        C->SetLightColor(Color);
        C->SetSourceRadius(16.f);
        C->SetSpecularScale(.16f);
        C->SetIntensity(Power);
        C->SetCastShadows(false);
        Place(C,P);
        return C;
    };
    Light({-2411,-5684,233},{1.f,.71f,.47f},5.7f,421.f);
    Light({-2154,-5235,295},{1.f,.82f,.65f},8.3f,545.f);
    Light({-2751,-5210,320},{1.f,.82f,.68f},12.4f,935.f);
    Flux=Light({-2739,-5707,249},{.32f,.56f,1.f},.85f,412.f);
    Dial=Part(TEXT("Iris"),{-2739,-5751,249},false);
    for(int32 I=0;I<3;++I)
    {
        auto* Cell=Part(TEXT("Cell"),FVector(-2721+36*I,-5679,151),false);
        Cell->SetVisibility(false);
        Display.Add(Cell);
    }
    for(int32 I=0;I<3;++I)
    {
        auto* Ready=Part(TEXT("Cell"),FVector(-2176+71*I,-5503,45),false);
        Ready->SetVisibility(false);
        Indicators.Add(Ready);
    }
    // The loose actors are consumed by the server. Their fitted versions no
    // longer move or accept input. The tray, not the contacts, supports players.
    const TCHAR* Models[]={TEXT("Battery"),TEXT("Chip"),TEXT("Gear")};
    const FVector Sockets[]={{-2186,-5685,163},{-2126,-5685,163},{-2043,-5685,163}};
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

        if(!Mesh)continue;
        // Scale an actual loose model into a recessed physical display.
        // The gear sits face-on. The long axis of a battery or chip is up.
        auto* Sample=NewObject<UStaticMeshComponent>(GetOwner());
        Sample->SetStaticMesh(Mesh);
        Sample->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Sample->SetGenerateOverlapEvents(false);
        const FRotator Pose(90,0,0);
        const float Scale=34.f/FMath::Max(1.f,float(Mesh->GetBounds().BoxExtent.GetMax()));
        const FVector Span=Pose.RotateVector(Mesh->GetBounds().BoxExtent*Scale).GetAbs();
        const FVector Centre(-1972.-Span.X,-5268.-(1-I)*138.,249.);
        Place(Sample,Centre-Pose.RotateVector(Mesh->GetBounds().Origin*Scale));
        Sample->SetWorldRotation(Pose);
        Sample->SetWorldScale3D(FVector(Scale));
        auto* Ready=Part(TEXT("Cell"),FVector(-1979,Centre.Y,164),false);
        Ready->SetWorldRotation(FRotator(0,-90,0));
        Ready->SetWorldScale3D({1.11,1.,.58});
        Ready->SetVisibility(false);
        Indicators.Add(Ready);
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
        for(int32 I=0;I<Indicators.Num();++I)Indicators[I]->SetVisibility((Progress&(1<<(I%3)))!=0);
    }
    const float Charge=FMath::CountBits(uint32(Progress))/3.f;
    const float Calibration=float(State->Tuned)/FMath::Max(1,State->Order.Len());
    const float Target=State->Mission==10&&State->DeliveredMask!=7?.60f*Charge+.4f*Calibration:Charge;
    Energy=FMath::FInterpTo(Energy,Target,Dt,3.5f);
    const float Pulse=FMath::Sin(float(State->GetServerWorldTimeSeconds())*3.f);
    Flux->SetIntensity(.85f+Energy*(3.8f+.68f*Pulse));
    Dial->AddLocalRotation(FRotator(Dt*(3.f+76.f*Energy*Energy),0,0));
}
