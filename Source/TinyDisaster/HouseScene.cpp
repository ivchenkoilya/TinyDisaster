#include "HouseLife.h"
#include "ResidentVisual.h"
#include "CatVisual.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Light.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"

namespace HouseArt
{
    constexpr int Count=3;
    const FVector Home[]={{-7930,-3700,0},{1270,-1900,1354},{-3010,-5370,1640}};
    const FVector Away[]={{-6660,-2880,0},{2380,-1810,1354},{-600,-5360,1640}};
    const FVector TV(299,7365,3654);
    const FVector Laptop(-18345,6690,3220);
}
void UHouseLife::SetupRoom()
{
    auto Attach=[this](USceneComponent* C,FVector P,FRotator R)
    {
        C->SetupAttachment(GetOwner()->GetRootComponent());
        C->SetAbsolute(true,true,true);
        C->SetWorldLocationAndRotation(P,R);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    auto Part=[&](const TCHAR* Name,FVector P,float Yaw=0.f)
    {
        auto* C=NewObject<UStaticMeshComponent>(GetOwner());
        const FString Path=FString::Printf(TEXT("/Game/House/SM_%s.SM_%s"),Name,Name);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCastShadow(true);
        Attach(C,P,FRotator(0,Yaw,0));return C;
    };
    auto Block=[&](FVector Centre,FVector Extent)
    {
        const FName Id(*FString::Printf(TEXT("HouseBlock_%d"),Blocks.Num()));
        auto* C=NewObject<UBoxComponent>(GetOwner(),Id);
        C->SetNetAddressable();
        C->SetBoxExtent(Extent,false);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        C->SetGenerateOverlapEvents(false);
        C->CanCharacterStepUpOn=ECB_Yes;
        Attach(C,Centre,FRotator::ZeroRotator);
        Blocks.Add(C);
    };
    // The ottoman leaves the opening between the legs free. A single bounding box would seal the hideout.
    Props.Add(Part(TEXT("Ottoman"),HouseArt::Home[0]));
    Props.Add(Part(TEXT("Atlas"),HouseArt::Home[1],12));
    Props.Add(Part(TEXT("Pillow"),HouseArt::Home[2],-8));
    Block(HouseArt::Home[0]+FVector(0,0,1390),FVector(520,520,161));
    Block(HouseArt::Home[1]+FVector(0,0,76),FVector(468,349,76));
    Block(HouseArt::Home[2]+FVector(0,0,220),FVector(632,533,207));
    for(int I=0;I<4;++I)Block(HouseArt::Home[0]+FVector(I&1?365:-365,I&2?365:-365,620),FVector(72,72,620));
    Part(TEXT("Circulator"),Fan(),Gust().Rotation().Yaw);
    Block(Fan()+FVector(0,0,58),FVector(403,403,58));
    Block(Fan()+FVector(-153,118,500),FVector(98,98,429));
    Block(Fan()+FVector(0,0,1050),FVector(196,590,551));
    Blocks.Last()->SetWorldRotation(Gust().Rotation());
    Rotor=Part(TEXT("Impeller"),Fan()+FVector(0,0,1050),Gust().Rotation().Yaw);
    Rotor->SetCastShadow(false);
    Leaf=Part(TEXT("DoorLeaf"),FVector(-33495,6055,0));
    Part(TEXT("Threshold"),FVector(-33590,4500,0));
    if(GetNetMode()==NM_DedicatedServer)return;
    Person=NewObject<USceneComponent>(GetOwner());
    Bengal=NewObject<USceneComponent>(GetOwner());
    Attach(Person,FVector(-34600,4500,0),FRotator::ZeroRotator);
    Attach(Bengal,FVector(-7150,-1850,0),FRotator::ZeroRotator);
    ResidentArt=MakeShared<FResidentVisual>();
    CatArt=MakeShared<FCatVisual>();
    ResidentArt->Setup(GetOwner(),Person);
    CatArt->Setup(GetOwner(),Bengal);
    Person->SetHiddenInGame(true,true);
    Bengal->SetHiddenInGame(true,true);
    Screen=NewObject<UStaticMeshComponent>(GetOwner());
    Screen->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
    Screen->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/House/M_Television.M_Television")));
    Screen->SetCastShadow(false);
    Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Screen->SetVisibility(false);
    Screen->SetWorldScale3D(FVector(47.65,26.52,1));
    Attach(Screen,HouseArt::TV,FRotator(0,0,-90));
    DeviceLight=NewObject<UPointLightComponent>(GetOwner());
    DeviceLight->SetLightColor(FLinearColor(.43f,.67f,1.f));
    DeviceLight->SetIntensity(0);
    DeviceLight->SetCastShadows(false);
    Attach(DeviceLight,HouseArt::TV,FRotator::ZeroRotator);
    for(TActorIterator<ALight> It(GetWorld());It;++It)
    {
        auto* L=It->GetLightComponent();
        if(L&&L->Mobility==EComponentMobility::Movable&&!ATinyState::AtBase(L->GetComponentLocation()))
            Lights.Add(L,L->Intensity);
    }
    for(TActorIterator<ASkyLight> It(GetWorld());It;++It)
    {
        Sky=*It;SkyLevel=It->GetLightComponent()->Intensity;break;
    }
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* C=It->GetStaticMeshComponent();
        if(!C->GetStaticMesh()||C->GetStaticMesh()->GetFName()!=TEXT("Voile"))continue;
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/House/M_Breeze.M_Breeze"));
        if(Base)Veil=C->CreateDynamicMaterialInstance(0,Base);
        break;
    }
    auto Loop=[&](const TCHAR* Key,FVector P,float Radius)
    {
        auto* A=NewObject<UAudioComponent>(GetOwner());
        A->bAutoActivate=false;
        A->bOverrideAttenuation=true;
        A->AttenuationOverrides.bSpatialize=true;
        A->AttenuationOverrides.AttenuationShapeExtents=FVector(820,0,0);
        A->AttenuationOverrides.FalloffDistance=Radius;
        A->SetSound(TinyAudio::Find(Key));
        Attach(A,P,FRotator::ZeroRotator);
        return A;
    };
    FanSound=Loop(TEXT("FanLoop"),Rotor->GetComponentLocation(),16700);
    Purr=Loop(TEXT("CatPurr"),Bengal->GetComponentLocation(),5400);
}
void UHouseLife::SetLights(float Amount)
{
    for(const auto& Entry:Lights)
        if(auto* C=Entry.Key.Get())
        {
            const bool Daylight=C->IsA<UDirectionalLightComponent>();
            C->SetIntensity(Entry.Value*(1.f-Amount*(Daylight?.948f:1.f)));
        }
    if(Sky.IsValid())Sky->GetLightComponent()->SetIntensity(SkyLevel*(1.f-.90f*Amount));
    ShadeApplied=Amount;
}
void UHouseLife::EndPlay(const EEndPlayReason::Type Reason)
{
    if(ShadeApplied>0.f)SetLights(0);
    if(Veil)Veil->SetScalarParameterValue(TEXT("Breeze"),0);
    if(Purr)Purr->Stop();
    if(FanSound)FanSound->Stop();
    Super::EndPlay(Reason);
}
void UHouseLife::Visuals(float Dt,double T)
{
    if(!Rotor)return;
    for(int I=0;I<HouseArt::Count;++I)
    {
        const float Target=(Moved&(1<<I))?1.f:0.f;
        if(PropBlend[I]==Target)continue;
        PropBlend[I]=FMath::FInterpConstantTo(PropBlend[I],Target,Dt,I?.72f:.5f);
        const float A=FMath::SmoothStep(0.f,1.f,PropBlend[I]);
        auto Pos=FMath::Lerp(HouseArt::Home[I],HouseArt::Away[I],A);
        if(I)Pos.Z+=FMath::Sin(A*UE_PI)*(I==1?522.:775.);
        const FVector Delta=Pos-Props[I]->GetComponentLocation();
        Props[I]->SetWorldLocation(Pos);
        Blocks[I]->AddWorldOffset(Delta);
        if(I==0)for(int J=3;J<=6;++J)Blocks[J]->AddWorldOffset(Delta);
    }
    if(GetNetMode()==NM_DedicatedServer)return;
    const float Open=T<DoorUntil?1.f:0.f;
    if(Door!=Open)
    {
        Door=FMath::FInterpConstantTo(Door,Open,Dt,1.13f);
        Leaf->SetWorldRotation(FRotator(0,92.f*FMath::SmoothStep(0.f,1.f,Door),0));
    }
    const float Power=Active(EHouseEvent::Wind)?1.f:0.f;
    if(Power>0||FanPower>.0f)
    {
        FanPower=FMath::FInterpConstantTo(FanPower,Power,Dt,.72f);
        Angle=FMath::Fmod(Angle+Dt*FanPower*936.f,360.f);
        Rotor->SetWorldRotation(FRotator(0,Gust().Rotation().Yaw,Angle));
        if(Veil)Veil->SetScalarParameterValue(TEXT("Breeze"),FanPower);
    }
    if((Power>0)!=bFanAudio)
    {
        bFanAudio=Power>0;
        if(bFanAudio)FanSound->FadeIn(.55f,.47f);else FanSound->FadeOut(1.15f,0);
    }
    const float Dark=Active(EHouseEvent::Blackout)?1.f:0.f;
    if(Darkness!=Dark)
    {
        Darkness=FMath::FInterpConstantTo(Darkness,Dark,Dt,Dark>0?4.1f:1.25f);
        if(FMath::Abs(Darkness-ShadeApplied)>.095f||Darkness==Dark)SetLights(Darkness);
    }
    auto Place=[Dt,T](USceneComponent* Root,const FHomeTrip& V)
    {
        const FVector P=V.Point(T);
        const bool Snap=Root->bHiddenInGame||FVector::DistSquared(Root->GetComponentLocation(),P)>FMath::Square(4900.);
        if(Root->bHiddenInGame!=(V.Pose==255))Root->SetHiddenInGame(V.Pose==255,true);
        if(V.Pose==255)return;
        const FRotator R(0,V.Yaw,0);
        const float Rate=V.Speed()>0?28.f:7.f;
        Root->SetWorldLocationAndRotation(Snap?P:FMath::VInterpTo(Root->GetComponentLocation(),P,Dt,Rate),
            Snap?R:FMath::RInterpTo(Root->GetComponentRotation(),R,Dt,9.f));
    };
    Place(Person,OwnerTrip);
    Place(Bengal,Cat);
    const float A=OwnerTrip.Alpha(T);
    const bool Walking=OwnerTrip.Pose==1||OwnerTrip.Pose==9;
    const float Gait=FMath::Fmod(float(OwnerTrip.Gait+FVector::Dist2D(OwnerTrip.From,OwnerTrip.Point(T)))/5315.f,1.f);
    ResidentArt->Animate(Dt,float(T),Walking?OwnerTrip.Speed():0.f,OwnerTrip.Pose,Walking?Gait:A);
    if(Cat.Pose!=255)CatArt->Animate(Dt,float(T),Cat.Speed(),Cat.Pose,Cat.Alpha(T));
    const bool Rumble=(Cat.Pose==2||Cat.Pose==3)&&!bInMenu;
    if(Rumble!=bPurring)
    {
        bPurring=Rumble;
        if(Rumble)Purr->FadeIn(.8f,.33f);else Purr->FadeOut(.38f,0);
    }
    if(bPurring)Purr->SetWorldLocation(Bengal->GetComponentLocation()+FVector(0,0,335));
    const bool TV=OwnerTrip.Pose==3&&!Dark;
    const bool PC=OwnerTrip.Pose==4&&!Dark;
    if(Screen->IsVisible()!=TV)Screen->SetVisibility(TV);
    if(PC||TV)
    {
        DeviceLight->SetWorldLocation(PC?HouseArt::Laptop:HouseArt::TV-FVector(0,485,0));
        DeviceLight->SetAttenuationRadius(PC?3350.f:9900.f);
        DeviceLight->SetIntensity((PC?121.f:2020.f)*(1.f+.072f*FMath::Sin(T*4.)));
    }
    else if(DeviceLight->Intensity>0)DeviceLight->SetIntensity(0);
}
void UHouseLife::Cue_Implementation(uint8 Index,FVector_NetQuantize Point)
{
    if(GetNetMode()==NM_DedicatedServer)return;
    static const TCHAR* Names[]={TEXT("HouseStep1"),TEXT("HouseStep2"),TEXT("DoorOpen"),TEXT("HouseCloth"),
        TEXT("SeatCreak"),TEXT("CatCall"),TEXT("HouseFall"),TEXT("CatPurr"),TEXT("SwitchOn"),TEXT("HouseRumble")};
    if(Index>=UE_ARRAY_COUNT(Names))return;
    auto* Clip=TinyAudio::Find(Names[Index]);
    if(!Clip)return;
    static TWeakObjectPtr<USoundAttenuation> Big,Small;
    auto& Cache=(Index<=2||Index==9)?Big:Small;
    if(!Cache.IsValid())
    {
        auto* Att=NewObject<USoundAttenuation>();
        Att->Attenuation.bSpatialize=true;
        Att->Attenuation.AttenuationShapeExtents=FVector(1700,0,0);
        Att->Attenuation.FalloffDistance=Index<=2||Index==9?42800.f:14600.f;
        Att->Attenuation.bEnableReverbSend=true;
        Att->Attenuation.ReverbWetLevelMax=.24f;
        Cache=Att;
    }
    UGameplayStatics::PlaySoundAtLocation(this,Clip,Point,FRotator::ZeroRotator,Index==3?.5f:.83f,
        FMath::FRandRange(.94f,1.04f),0.f,Cache.Get());
    if(Index<2)
        if(auto* Hero=Cast<ATinyCharacter>(UGameplayStatics::GetPlayerPawn(this,0)))
        {
            const float D=FVector::Distance(Hero->GetActorLocation(),Point);
            Hero->Tremor((Hero->bFirstPerson?3.f:8.f)*FMath::Clamp(1.f-D/7900.f,0.f,1.f));
        }
}
