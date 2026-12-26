#include "TinyItem.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

USoundBase* TinyAudio::Find(const TCHAR* Clip)
{
    const FString Path=FString::Printf(TEXT("/Game/Audio/%s.%s"),Clip,Clip);
    return LoadObject<USoundBase>(nullptr,*Path);
}
void TinyAudio::At(AActor* Source,const TCHAR* Clip,float Volume)
{
    if(Source->GetNetMode()==NM_DedicatedServer)return;
    if(USoundBase* Wave=Find(Clip))
    {
        static TWeakObjectPtr<USoundAttenuation> Cached;
        auto* Falloff=Cached.Get();
        if(!Falloff)
        {
            Falloff=NewObject<USoundAttenuation>();
            auto& Settings=Falloff->Attenuation;
            Settings.bSpatialize=true;
            Settings.AttenuationShapeExtents=FVector(355,0,0);
            Settings.FalloffDistance=2100;
            Settings.bEnableReverbSend=true;
            Settings.ReverbWetLevelMax=.18f;
            Cached=Falloff;
        }
        UGameplayStatics::PlaySoundAtLocation(Source,Wave,Source->GetActorLocation(),FRotator::ZeroRotator,Volume,
            FMath::FRandRange(.93f,1.06f),0.f,Falloff);
    }
}

ATinyItem::ATinyItem()
{
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionProfileName(TEXT("PhysicsActor"));
    Body->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    Body->SetLinearDamping(.36f);
    Body->SetAngularDamping(.7f);
    Body->SetUseCCD(true);
    Body->SetNotifyRigidBodyCollision(true);
    Body->OnComponentHit.AddDynamic(this,&ATinyItem::Impact);
    bReplicates=true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(36);
    SetMinNetUpdateFrequency(2);
    bAlwaysRelevant=true;
}
void ATinyItem::Setup(const FLooseItem& Item)
{
    Model=Item.Model;
    Label=Item.Label;
    Mass=Item.Mass;
    InitializeBody();
}
void ATinyItem::InitializeBody()
{
    if(Model.IsEmpty())return;
    const FString Path=FString::Printf(TEXT("/Game/Props/%s.%s"),*Model,*Model);
    if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path))
    {
        Body->SetStaticMesh(Mesh);
        UpdateGrip();
        Body->SetMassOverrideInKg(NAME_None,FMath::Clamp(Mass,.3f,35.f),true);
    }
}
void ATinyItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATinyItem,Mass);
    DOREPLIFETIME(ATinyItem,Model);
    DOREPLIFETIME(ATinyItem,Label);
    DOREPLIFETIME(ATinyItem,Holder);
}
void ATinyItem::UpdateGrip()
{
    if(!Body->GetStaticMesh())return;
    if(Holder)
    {
        Body->SetSimulatePhysics(false);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    else
    {
        Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Body->SetSimulatePhysics(true);
        Body->WakeAllRigidBodies();
    }
}
void ATinyItem::Follow()
{
    if(!IsValid(Holder))return;
    const FRotator View=Holder->GetBaseAimRotation();
    const FVector From=Holder->GetPawnViewLocation()-FVector(0,0,36);
    const FRotator Flat=FRotator(0,View.Yaw,0);
    const FVector To=From+Flat.Vector()*126+FVector(0,0,FMath::Clamp(View.Vector().Z*44,-29.,34.));
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyGrip),false,this);
    Params.AddIgnoredActor(Holder);
    const FQuat Q=FRotator(0,View.Yaw+90,0).Quaternion();
    const auto Shape=FCollisionShape::MakeBox(Body->GetStaticMesh()->GetBounds().BoxExtent+FVector(2));
    const bool bBlocked=GetWorld()->SweepSingleByChannel(Hit,From,To,Q,ECC_Visibility,Shape,Params);
    SetActorLocationAndRotation(bBlocked?Hit.Location:To,Q,false,nullptr,ETeleportType::TeleportPhysics);
}
void ATinyItem::SetGrip(ATinyCharacter* NewHolder,bool bLaunch)
{
    if(!HasAuthority())return;
    auto* Previous=Holder.Get();
    Holder=NewHolder;
    UpdateGrip();
    if(Holder)
    {
        Follow();
        Sound(true);
    }
    else if(Previous)
    {
        FVector Velocity=Previous->GetVelocity()*.42;
        if(bLaunch)Velocity+=Previous->GetBaseAimRotation().Vector()*FMath::Clamp(1430.-Mass*20.,720.,1350.)+FVector(0,0,158);
        Body->SetPhysicsLinearVelocity(Velocity);
        Body->SetPhysicsAngularVelocityInDegrees(bLaunch?FVector(100,250,55):FVector::ZeroVector);
    }
    ForceNetUpdate();
}
void ATinyItem::Impact(UPrimitiveComponent*,AActor*,UPrimitiveComponent*,FVector Impulse,const FHitResult&)
{
    if(!HasAuthority()||Holder)return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now>1.5 && Now-LastClink>.35 && Impulse.Size()>Mass*140){LastClink=Now;Sound(false);}
}
void ATinyItem::Sound_Implementation(bool bPickup)
{
    TinyAudio::At(this,bPickup?TEXT("Pickup"):TEXT("Impact"),bPickup?.65f:.8f);
}
