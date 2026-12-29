#include "HouseLife.h"
#include "ResidentKitchen.h"
#include "PopDevices.h"
#include "ResidentVisual.h"
#include "CatVisual.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TinyItem.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SpotLightComponent.h"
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
    static float GoldenHour(float M)
    {
        return FMath::SmoothStep(995.f,1115.f,M)*(1.f-FMath::SmoothStep(1115.f,1240.f,M))+
            .67f*FMath::SmoothStep(300.f,395.f,M)*(1.f-FMath::SmoothStep(395.f,555.f,M));
    }
    constexpr int Count=3;
    const FVector Home[]={{-7930,-3700,0},{1270,-1900,1354},{-3010,-5370,1640}};
    const FVector Away[]={{-6660,-2880,0},{1410,-510,1354},{-1030,-5360,1640}};
    const FVector TV(299,7365,3654);
    const FVector Laptop(-18355,5960,3500);

    // Rest pose from both instances of window() in Art/Wide/room.py.
    // Interpolate the same 138 segments along the gathered cloth. A shader
    // falloff alone was triggering several body lengths out into the room.
    static bool ClothContact(const FVector& P,double Radius,double Half)
    {
        const bool East=P.X>0.;
        const double Along=East?P.Y:P.X+18360.;
        const double Inward=East?P.X:-P.Y-1440.;
        if(Inward<5450.||Inward>6430.||FMath::Abs(Along)>5780.||P.Z-Half>8878.)return false;
        const double Side=Along<0.?-1.:1.,X=FMath::Abs(Along);
        const double Spine=FMath::Max(0.,Half-Radius);
        for(bool Sheer:{false,true})
        {
            const double Start=Sheer?.55:.982,Width=Sheer?.593:.556;
            for(double Height:{P.Z-Spine,P.Z,P.Z+Spine})
            {
                const double V=FMath::Clamp((Height/3600.-.014)/2.45,0.,1.);
                const double Drop=(1.-V)*(1.-V);
                const double U=(X/3600.-Start+.061*Drop)/(Width+.086*Drop);
                if(U<-.03||U>1.03)continue;
                const int32 At=FMath::FloorToInt(U*138.);
                auto Hem=[&](int32 I)
                {
                    const double S=I/138.;
                    const double A=14.*UE_DOUBLE_PI*S+(.41+1.01*(1.-V))*FMath::Sin(13.*S+.62*Side)+.22*FMath::Sin(4.*V+19.*S);
                    const double Fold=FMath::Sin(A+.35*FMath::Sin(A));
                    const double Y=(Sheer?1.699:1.595)+(.023+.019*(1.-V))*Fold+.006*FMath::Sin(2.*A+.65)
                                   +.004*FMath::Sin(5.*V+9.*S)+.008*FMath::Sin(3.*V+S*6.);
                    const double Z=.014+2.45*V+(.005*FMath::Sin(14.*S+Side*2.)+.004*Fold)*(1.-V);
                    return FVector(Start+Width*S+(.086*S-.061)*Drop,Y,Z)*3600.;
                };
                const int32 Begin=FMath::Max(0,At-4);
                FVector Previous=Hem(Begin);
                for(int32 I=Begin+1;I<=FMath::Min(138,At+5);++I)
                {
                    const FVector Next=Hem(I);
                    if(FMath::PointDistToSegment(FVector(X,Inward,Height),Previous,Next)<=Radius)return true;
                    Previous=Next;
                }
            }
        }
        return false;
    }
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
    SetUpMeal();
    if(GetOwner()->HasAuthority())Devices=GetWorld()->SpawnActor<APopDevices>();
    const bool bVisual=GetNetMode()!=NM_DedicatedServer;
    if(bVisual)
    {
        auto Instance=[this](const TCHAR* Path) -> UMaterialInstanceDynamic*
        {
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,Path);
            return Mat?UMaterialInstanceDynamic::Create(Mat,this):nullptr;
        };
        Drape=Instance(TEXT("/Game/Pop/M_DrapeTouch.M_DrapeTouch"));
        Veil=Instance(TEXT("/Game/Pop/M_BreezeTouch.M_BreezeTouch"));
        Outside=Instance(TEXT("/Game/House/M_WindowHour.M_WindowHour"));
        Lamp=Instance(TEXT("/Game/House/M_SwitchedLamp.M_SwitchedLamp"));
        Contacts.Init(FVector(0,0,-40000),4);
    }
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* C=It->GetStaticMeshComponent();
        if(!C->GetStaticMesh())continue;
        const FName Key=C->GetStaticMesh()->GetFName();
        if(Key==TEXT("Voile"))
        {
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            if(Veil)
            {
                C->SetEvaluateWorldPositionOffset(true);
                C->SetBoundsScale(1.06f);
                C->SetMaterial(0,Veil);
            }
        }
        else if(Key==TEXT("Park")&&Outside)C->SetMaterial(0,Outside);
        else if(Key==TEXT("LivingShell")&&bVisual)DressWindow(C);
    }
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
    if(auto* Film=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Pop/M_Alpine.M_Alpine")))
    {
        Broadcast=UMaterialInstanceDynamic::Create(Film,this);
        Screen->SetMaterial(0,Broadcast);
    }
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
    DeviceLight->SetIntensityUnits(ELightUnits::Candelas);
    DeviceLight->SetSourceRadius(625.f);
    DeviceLight->SetAttenuationRadius(9100.f);
    DeviceLight->SetWorldLocation(HouseArt::TV-FVector(0,485,0));
    MonitorLight=NewObject<UPointLightComponent>(GetOwner());
    MonitorLight->SetCastShadows(false);
    MonitorLight->SetLightColor(FLinearColor(.41f,.78f,1.f));
    MonitorLight->SetIntensityUnits(ELightUnits::Candelas);
    MonitorLight->SetSourceRadius(280.f);
    MonitorLight->SetAttenuationRadius(3900.f);
    MonitorLight->SetIntensity(0);
    Attach(MonitorLight,HouseArt::Laptop-FVector(0,420,0),FRotator::ZeroRotator);
    // A small local diffuse bounce approximates eye adaptation near the
    // explorer. It never enters the AI light model or paints a distant target.
    Adaptation=NewObject<UPointLightComponent>(GetOwner());
    Adaptation->SetIntensityUnits(ELightUnits::Candelas);
    Adaptation->SetAttenuationRadius(610.f);
    Adaptation->SetSourceRadius(93.f);
    Adaptation->SetCastShadows(false);
    Adaptation->SetSpecularScale(0.f);
    Adaptation->SetIntensity(0.f);
    Attach(Adaptation,FVector::ZeroVector,FRotator::ZeroRotator);
    // Narrow sodium spill comes from the street side of the window. Its
    // specular lobe slides across the lacquer as the player moves.
    auto Street=[&](FVector Source,FRotator Aim)
    {
        auto* C=NewObject<USpotLightComponent>(GetOwner());
        C->SetIntensityUnits(ELightUnits::Candelas);
        C->SetLightColor(FLinearColor(1.f,.44f,.145f));
        C->SetInnerConeAngle(9.f);
        C->SetOuterConeAngle(27.f);
        C->SetAttenuationRadius(13800.f);
        C->SetSourceRadius(185.f);
        C->SetIntensity(0.f);
        C->SetCastShadows(true);
        Attach(C,Source,Aim);
        StreetLights.Add(C);
    };
    Street({5940,1520,4320},{-27,-148,0});
    Street({-19840,-7330,4570},{-32,67,0});
    Street({-44900,540,4690},{-29,-63,0});
    for(TActorIterator<ALight> It(GetWorld());It;++It)
    {
        auto* L=It->GetLightComponent();
        if(!L||L->Mobility!=EComponentMobility::Movable)continue;
        if(ATinyState::AtBase(L->GetComponentLocation()))
        {
            // Two tiny omnidirectional desk lights were inside the bounds of
            // every section of the den. Keep sunlight shadows, use these as fill.
            if(L->IsA<UPointLightComponent>())L->SetCastShadows(false);
            continue;
        }
        Lights.Add(L,FDaylight{L->Intensity,L->GetLightColor()});
    }
    for(TActorIterator<ASkyLight> It(GetWorld());It;++It)
    {
        Sky=*It;SkyLevel=It->GetLightComponent()->Intensity;break;
    }
    auto Loop=[&](const TCHAR* Key,FVector P,float Radius)
    {
        auto* A=NewObject<UAudioComponent>(GetOwner());
        A->bAutoActivate=false;
        A->bOverrideAttenuation=true;
        A->AttenuationOverrides.bSpatialize=true;
        A->AttenuationOverrides.bEnableOcclusion=true;
        A->AttenuationOverrides.OcclusionVolumeAttenuation=.34f;
        A->AttenuationOverrides.OcclusionLowPassFilterFrequency=1030.f;
        A->AttenuationOverrides.OcclusionInterpolationTime=.24f;
        A->AttenuationOverrides.AttenuationShapeExtents=FVector(820,0,0);
        A->AttenuationOverrides.FalloffDistance=Radius;
        A->SetSound(TinyAudio::Find(Key));
        Attach(A,P,FRotator::ZeroRotator);
        return A;
    };
    FanSound=Loop(TEXT("FanLoop"),Rotor->GetComponentLocation(),16700);
    Purr=Loop(TEXT("CatPurr"),Bengal->GetComponentLocation(),5400);
    NightLoops.Add(Loop(TEXT("NightStreet"),{5850,-920,3840},18000));
    NightLoops.Add(Loop(TEXT("NightStreet"),{-18200,-7130,4070},15500));
    NightLoops.Add(Loop(TEXT("NightStreet"),{-43000,320,4490},15000));
    NightLoops.Add(Loop(TEXT("NightBreath"),Person->GetComponentLocation(),11000));
}
void UHouseLife::DressWindow(UStaticMeshComponent* Surface)
{
    for(int32 I=0;I<Surface->GetNumMaterials();++I)
    {
        auto* Mat=Surface->GetMaterial(I);
        if(!Mat)continue;
        if(Drape&&Mat->GetFName()==TEXT("M_Curtain"))
        {
            Surface->SetMaterial(I,Drape);
            Surface->SetEvaluateWorldPositionOffset(true);
        }
        if(Lamp&&Mat->GetFName()==TEXT("M_Bulb"))Surface->SetMaterial(I,Lamp);
    }
}
void UHouseLife::TouchCurtain(float Dt)
{
    CheckCloth-=Dt;
    if(CheckCloth>0.f||Contacts.Num()!=4)return;
    CheckCloth=1.f/30.f;
    const FVector Off(0,0,-40000);
    FVector Positions[4]={Off,Off,Off,Off};
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(It->Seat>=4||It->IsDead())continue;
        const FVector P=It->GetActorLocation();
        const auto* Capsule=It->GetCapsuleComponent();
        if(HouseArt::ClothContact(P,Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()))
            Positions[It->Seat]=P;
    }
    static const FName Keys[]={TEXT("Contact0"),TEXT("Contact1"),TEXT("Contact2"),TEXT("Contact3")};
    for(int32 I=0;I<4;++I)
    {
        const FVector& P=Positions[I];
        if(Contacts[I].Equals(P,2.))continue;
        Contacts[I]=P;
        const FLinearColor Center(P.X,P.Y,P.Z,1.f);
        if(Veil)Veil->SetVectorParameterValue(Keys[I],Center);
        if(Drape)Drape->SetVectorParameterValue(Keys[I],Center);
    }
}
void UHouseLife::SetLights(float Amount,float Dusk,bool bPower)
{
    // Window light survives a mains outage. Only the warm lamps respond to
    // the wall switch, and the battery-powered workbench is independent.
    const float Mains=bPower?1.f-Amount:0.f;
    const float Gold=HouseArt::GoldenHour(SolarMinute());
    const float Moon=FMath::Lerp(1.f,.237f,Dusk)*(1.f-.34f*Gold);
    const float Fill=FMath::Lerp(1.f,.115f,Dusk)*(1.f-.47f*Gold)*(1.f-.62f*Amount);
    for(auto& C:StreetLights)C->SetIntensity(2980.f*FMath::SmoothStep(.46f,.93f,Dusk));
    LastGold=Gold;
    for(const auto& Entry:Lights)
        if(auto* C=Entry.Key.Get())
        {
            const bool Sun=C->IsA<UDirectionalLightComponent>();
            const bool RoomLight=C->IsA<UPointLightComponent>();
            const auto P=C->GetComponentLocation();
            const bool Window=!RoomLight&&(P.X>5500||P.Y<-7100);
            const float Factor=RoomLight?Mains:(Sun?Moon*(1.f-.39f*Dusk):Window?Moon:Fill);
            C->SetIntensity(Entry.Value.Strength*Factor);
            if(!RoomLight)
            {
                const FLinearColor Warm=FMath::Lerp(Entry.Value.Color,FLinearColor(1.f,.48f,.185f),Gold);
                C->SetLightColor(FMath::Lerp(Warm,FLinearColor(.32f,.55f,1.f),Dusk));
            }
        }
    if(Sky.IsValid())Sky->GetLightComponent()->SetIntensity(SkyLevel*Fill);
    if(Lamp)Lamp->SetVectorParameterValue(TEXT("Glow"),FLinearColor(22.f,14.f,7.6f)*Mains);
    if(Outside)
    {
        Outside->SetVectorParameterValue(TEXT("SkyTint"),FMath::Lerp(
            FLinearColor(2.85f,2.85f-1.23f*Gold,2.85f-2.1f*Gold),FLinearColor(.058f,.155f,.36f),Dusk));
        Outside->SetVectorParameterValue(TEXT("Haze"),FMath::Lerp(
            FLinearColor(.08f,.08f,.08f),FLinearColor(.008f,.022f,.055f),Dusk));
    }
    if(Veil)Veil->SetVectorParameterValue(TEXT("Sheen"),FLinearColor(.40f,.41f,.43f)*Moon);
    ShadeApplied=Amount;
    LastNight=Dusk;
    bLamps=bPower;
}
void UHouseLife::EndPlay(const EEndPlayReason::Type Reason)
{
    if(ShadeApplied>0.f||LastNight>0.f||!bLamps)SetLights(0.f,0.f,true);
    if(Veil)Veil->SetScalarParameterValue(TEXT("Breeze"),0);
    if(Drape)Drape->SetScalarParameterValue(TEXT("Breeze"),0);
    for(auto& A:NightLoops)if(A)A->Stop();
    if(Purr)Purr->Stop();
    if(FanSound)FanSound->Stop();
    Super::EndPlay(Reason);
}
void UHouseLife::Visuals(float Dt,double T)
{
    if(!Rotor)return;
    if(!Devices.IsValid())Devices=APopDevices::Find(GetWorld());
    const bool Stool=OwnerTrip.Pose==7&&OwnerTrip.To.Y<0;
    const int Manipulated=Stool?0:(OwnerTrip.Pose==6?(OwnerTrip.To.Y<-2700?2:1):INDEX_NONE);
    for(int I=0;I<HouseArt::Count;++I)
    {
        const float Target=(Moved&(1<<I))?1.f:0.f;
        if(PropBlend[I]==Target)continue;
        if(I==Manipulated&&OwnerTrip.Alpha(T)>=.28f)
        {
            const float Phase=FMath::Clamp((OwnerTrip.Alpha(T)-.28f)/.42f,0.f,1.f);
            PropBlend[I]=FMath::Lerp(1.f-Target,Target,Phase);
        }
        else PropBlend[I]=FMath::FInterpConstantTo(PropBlend[I],Target,Dt,I?.72f:.5f);
        const float A=FMath::SmoothStep(0.f,1.f,PropBlend[I]);
        auto Pos=FMath::Lerp(HouseArt::Home[I],HouseArt::Away[I],A);
        if(I)Pos.Z+=FMath::Sin(A*UE_PI)*(I==1?522.:775.);
        const FVector Delta=Pos-Props[I]->GetComponentLocation();
        Props[I]->SetWorldLocation(Pos);
        Blocks[I]->AddWorldOffset(Delta);
        if(I==0)for(int J=3;J<=6;++J)Blocks[J]->AddWorldOffset(Delta);
    }
    FVector MealLeft=FVector::ZeroVector,MealRight=FVector::ZeroVector,MealLook=FVector::ZeroVector;
    FQuat MealAxis=FQuat::Identity;
    float MealWeight=0;
    MealMotion(T,MealLeft,MealRight,MealWeight,MealAxis,MealLook);
    if(GetNetMode()==NM_DedicatedServer)return;
    if(Devices.IsValid()&&Devices->Portal&&DressedShell.Get()!=Devices->Portal.Get())
    {
        DressedShell=Devices->Portal.Get();
        DressWindow(DressedShell.Get());
    }
    TouchCurtain(Dt);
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
        if(Drape)Drape->SetScalarParameterValue(TEXT("Breeze"),FanPower);
    }
    if((Power>0)!=bFanAudio)
    {
        bFanAudio=Power>0;
        if(bFanAudio)FanSound->FadeIn(.55f,.47f);else FanSound->FadeOut(1.15f,0);
    }
    const float Dark=Active(EHouseEvent::Blackout)?1.f:0.f;
    Darkness=FMath::FInterpConstantTo(Darkness,Dark,Dt,Dark>0?4.1f:1.25f);
    const float Dusk=bPreviewNight?1.f:Night();
    const bool bPower=!Devices.IsValid()||Devices->LightOn;
    const float Gold=HouseArt::GoldenHour(SolarMinute());
    if(FMath::Abs(Gold-LastGold)>.005f||bPower!=bLamps||FMath::Abs(Darkness-ShadeApplied)>.045f||
        (Darkness==Dark&&Darkness!=ShadeApplied)||FMath::Abs(Dusk-LastNight)>.004f||
        ((Dusk==0.f||Dusk==1.f)&&Dusk!=LastNight))SetLights(Darkness,Dusk,bPower);
    auto Place=[this,Dt,T](USceneComponent* Root,const FHomeTrip& V)
    {
        FVector P=V.Point(T);
        if(Root==Bengal&&V.Pose==10)
        {
            const float Leap=V.Alpha(T);
            P.Z+=4.*268.*Leap*(1.-Leap);
        }
        const bool Snap=Root->bHiddenInGame||FVector::DistSquared(Root->GetComponentLocation(),P)>FMath::Square(4900.);
        if(Root->bHiddenInGame!=(V.Pose==255))Root->SetHiddenInGame(V.Pose==255,true);
        if(V.Pose==255)return;
        if(Root==Person&&KitchenVisit::Serving(V.Pose))
        {
            Root->SetWorldLocationAndRotation(P,FRotator(0,MealYaw(T),0));
            return;
        }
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
    FVector Left=FVector::ZeroVector,Right=FVector::ZeroVector;
    float Weight=0;
    FQuat Axis=FQuat::Identity;
    if(Devices.IsValid())Devices->Goals(Left,Right,Weight,OwnerTrip.Pose,T,Axis);
    if(Manipulated!=INDEX_NONE)
    {
        // Fingers land before the server starts moving the load and release
        // after the last frame. Targets share the same motion as collision.
        const FVector Prop=Props[Manipulated]->GetComponentLocation();
        const FVector Face=FRotator(0,OwnerTrip.Yaw,0).Vector();
        const FVector Across=FVector::CrossProduct(FVector::UpVector,Face);
        const double Height=Stool?1608.:(Manipulated==1?188.:538.);
        const FVector Top=Prop+FVector(0,0,Height)-Face*(Stool?155.:130.);
        Left=Top-Across*(Stool?303.:238.);
        Right=Top+Across*(Stool?303.:238.);
        Weight=FMath::SmoothStep(.05f,.28f,A)*(1.f-FMath::SmoothStep(.71f,.95f,A));
    }
    else if(OwnerTrip.Pose==14)
    {
        Left=Leaf->GetComponentTransform().TransformPosition(FVector(-258,-2530,3636));
        Weight=FMath::SmoothStep(.03f,.26f,A)*(1.f-FMath::SmoothStep(.36f,.52f,A));
    }
    const float Raise=Lift(T);
    if(OwnerTrip.Pose==15||OwnerTrip.Pose==16)
    {
        FVector Grasp=HandPoint;
        if(InHand()&&IsValid(Pinned))
        {
            // Autonomous client movement is disabled during a hold. Sample
            // the vertical animation on the same clock as the server.
            if(!GetOwner()->HasAuthority()&&Pinned->IsLocallyControlled()&&
                Pinned->GetCharacterMovement()->MovementMode==MOVE_None)
            {
                const FVector Goal=HandPoint+FVector(0,0,1390.*Raise);
                Pinned->SetActorLocation(Goal,true,nullptr,ETeleportType::TeleportPhysics);
            }
            Grasp=Pinned->GetActorLocation();
        }
        // Rest-frame measurements from SK_ResidentHands, corrected for
        // floor clearance under the fingertips. The lifted feet stay free.
        const FQuat Frame=Person->GetComponentQuat()*FQuat(FVector::ForwardVector,FMath::DegreesToRadians(-45.));
        Axis=Frame*FRotator(0,90,0).Quaternion();
        Right=Grasp+Frame.RotateVector(FVector(1.30,-5.11,14.73)*(6480./178.));
        Left=FVector::ZeroVector;
        Weight=InHand()?1.f:FMath::SmoothStep(.14f,.88f,A);
    }
    if(KitchenVisit::Serving(OwnerTrip.Pose))
    {
        Left=MealLeft;Right=MealRight;Weight=MealWeight;Axis=MealAxis;
    }
    ResidentArt->LiftPlayer(Raise);
    ResidentArt->SetHands(Left,Right,Weight,Axis,Stool);
    ResidentArt->LookAt(IsValid(Watched)?Watched->GetActorLocation():MealLook);
    ResidentArt->Animate(Dt,float(T),Walking?OwnerTrip.Speed():0.f,OwnerTrip.Pose,Walking?Gait:A);
    if(Cat.Pose!=255)
    {
        if(Cat.Pose==4||Cat.Pose==6||Cat.Pose==7)
            CatArt->Contact(Bengal->GetComponentTransform().InverseTransformPosition(PawPoint));
        // Use the already replicated threat to look at the correct player.
        // The gaze can follow a dodge without retargeting the committed paw.
        FVector LookPoint=FVector::ZeroVector;
        if(AnimalThreat)
        {
            for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
            {
                const uint8 AlertLevel=Threat(*It,true);
                if(AlertLevel!=1&&AlertLevel!=2)continue;
                const FVector AimPoint=It->GetActorLocation()+FVector(0.,0.,44.)+It->GetVelocity()*.042;
                LookPoint=Bengal->GetComponentTransform().InverseTransformPosition(AimPoint);
                break;
            }
        }
        CatArt->LookAt(LookPoint);
        CatArt->Animate(Dt,float(T),Cat.Speed(),Cat.Pose,Cat.Alpha(T));
    }
    const bool Rumble=(Cat.Pose==2||Cat.Pose==3)&&!bInMenu;
    if(Rumble!=bPurring)
    {
        bPurring=Rumble;
        if(Rumble)Purr->FadeIn(.8f,.33f);else Purr->FadeOut(.38f,0);
    }
    if(bPurring)Purr->SetWorldLocation(Bengal->GetComponentLocation()+FVector(0,0,335));
    const bool TV=Devices.IsValid()&&Devices->TVOn&&!Dark;
    const bool PC=Devices.IsValid()&&Devices->Monitor(T)&&!Dark;
    if(Screen->IsVisible()!=TV)Screen->SetVisibility(TV);
    if(TV&&Broadcast)
    {
        // Two 8 x 14 reels, driven by apartment time. Stay a texel
        // inside each cell to avoid bleeding into neighbouring shots.
        const int32 Frame=FMath::FloorToInt(T*12.)%224;
        if(Frame!=BroadcastFrame)
        {
            BroadcastFrame=Frame;
            const int32 Tile=Frame%112;
            Broadcast->SetVectorParameterValue(TEXT("FrameUV"),
                FLinearColor(((Tile%8)*512+1.f)/4096.f,((Tile/8)*288+287.f)/4096.f,0,1));
            Broadcast->SetScalarParameterValue(TEXT("SecondReel"),Frame>=112?1.f:0.f);
        }
    }
    if(TV||DeviceLight->Intensity>0)
        DeviceLight->SetIntensity(TV?1620.f*(1.f+.072f*FMath::Sin(T*4.)):0.f);
    if(PC||MonitorLight->Intensity>0)MonitorLight->SetIntensity(PC?410.f:0.f);
    if(auto* Local=UGameplayStatics::GetPlayerPawn(this,0);Local&&Dusk>.04f&&!bInMenu)
    {
        const FVector P=Local->GetActorLocation();
        const bool Inside=ATinyState::AtBase(P);
        Adaptation->SetLightColor(Inside?FLinearColor(1.f,.61f,.34f):FLinearColor(.43f,.65f,1.f));
        Adaptation->SetWorldLocation(P+FVector(0,0,158)-Local->GetActorForwardVector()*134);
        Adaptation->SetIntensity((Inside?2.65f:1.24f)*Dusk);
    }
    else if(Adaptation->Intensity>0.f)Adaptation->SetIntensity(0.f);
    NightSound(T,Dusk);
}
void UHouseLife::NightSound(double T,float Dark)
{
    const bool Street=Dark>.28f;
    if(Street!=bStreet)
    {
        bStreet=Street;
        for(int I=0;I<3;++I)
        {
            if(Street)NightLoops[I]->FadeIn(6.f,.23f,I*10.f);
            else NightLoops[I]->FadeOut(6.f,0.f);
        }
    }
    const bool Breathe=Present()&&!bInMenu;
    auto* Breath=NightLoops[3].Get();
    if(Breathe!=bBreathing)
    {
        bBreathing=Breathe;
        if(Breathe)Breath->FadeIn(1.1f,.25f,FMath::FRandRange(0.f,12.f));
        else Breath->FadeOut(.65f,0.f);
    }
    if(Breathe)
    {
        const bool Seated=(OwnerTrip.Pose>=2&&OwnerTrip.Pose<=4)||KitchenVisit::Seated(OwnerTrip.Pose);
        Breath->SetWorldLocation(OwnerTrip.Point(T)+FVector(0,0,Seated?3980.:5300.));
        Breath->SetVolumeMultiplier(.48f+.39f*Dark);
    }
}
void UHouseLife::Cue_Implementation(uint8 Index,FVector_NetQuantize Point)
{
    if(GetNetMode()==NM_DedicatedServer)return;
    static const TCHAR* Names[]={TEXT("HouseStep1"),TEXT("HouseStep2"),TEXT("DoorOpen"),TEXT("HouseCloth"),
        TEXT("SeatCreak"),TEXT("CatCall"),TEXT("HouseFall"),TEXT("CatPurr"),TEXT("SwitchOn"),TEXT("HouseRumble"),TEXT("Land")};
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
        Att->Attenuation.bEnableOcclusion=true;
        Att->Attenuation.OcclusionLowPassFilterFrequency=1350.f;
        Att->Attenuation.OcclusionVolumeAttenuation=.36f;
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
