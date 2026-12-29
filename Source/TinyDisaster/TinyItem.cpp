#include "TinyItem.h"
#include "HouseLife.h"
#include "DisasterManager.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyClimb.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

USoundBase* TinyAudio::Find(const TCHAR* Clip)
{
    static TMap<FName,TWeakObjectPtr<USoundBase>> Clips;
    const FName Name(Clip);
    if(const auto* Existing=Clips.Find(Name))
        if(USoundBase* Sound=Existing->Get())return Sound;
    const FString Path=FString::Printf(TEXT("/Game/Audio/%s.%s"),Clip,Clip);
    USoundBase* Sound=LoadObject<USoundBase>(nullptr,*Path);
    if(Sound)Clips.Add(Name,Sound);
    return Sound;
}
void TinyAudio::At(AActor* Source,const TCHAR* Clip,float Volume,float Pitch,float StartTime)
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
            Settings.bEnableOcclusion=true;
            Settings.OcclusionLowPassFilterFrequency=1450.f;
            Settings.OcclusionVolumeAttenuation=.37f;
            Settings.bEnableReverbSend=true;
            Settings.ReverbWetLevelMax=.18f;
            Cached=Falloff;
        }
        UGameplayStatics::PlaySoundAtLocation(Source,Wave,Source->GetActorLocation(),FRotator::ZeroRotator,Volume,
            Pitch*FMath::FRandRange(.93f,1.06f),StartTime,Falloff);
    }
}

ATinyItem::ATinyItem()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionProfileName(TEXT("PhysicsActor"));
    Body->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    Body->CanCharacterStepUpOn=ECB_No;
    Body->SetLinearDamping(.38f);
    Body->SetAngularDamping(.95f);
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
    const FString Path=Model==TEXT("Dice") ? TEXT("/Game/Pop/Dice.Dice") :
        (Model==TEXT("Berry")||Model==TEXT("Wafer")||Model==TEXT("Lid")||Model==TEXT("Roll"))?
        FString::Printf(TEXT("/Game/Kitchen/SM_%s.SM_%s"),*Model,*Model):
        FString::Printf(TEXT("/Game/Props/%s.%s"),*Model,*Model);
    if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path))
    {
        Body->SetStaticMesh(Mesh);
        // Small, flat pieces yield to a boot. On larger objects the contact
        // normal decides whether the character can stand or must slide.
        const bool bSolid=Model==TEXT("Eraser") || Mesh->GetBounds().BoxExtent.Z>=19;
        Body->SetCollisionResponseToChannel(ECC_Pawn,bSolid?ECR_Block:ECR_Ignore);
        Body->CanCharacterStepUpOn=bSolid?ECB_Yes:ECB_No;
        if(Model==TEXT("Marble"))Body->SetAngularDamping(.48f);
        if(Model==TEXT("Spool")||Model==TEXT("Cork"))Body->SetAngularDamping(1.6f);
        UpdateGrip();
        Body->SetMassOverrideInKg(NAME_None,FMath::Clamp(Mass,.3f,35.f),true);
    }
}
void ATinyItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATinyItem,Assistant);
    DOREPLIFETIME(ATinyItem,bFreight);
    DOREPLIFETIME(ATinyItem,Mass);
    DOREPLIFETIME(ATinyItem,MissionPart);
    DOREPLIFETIME(ATinyItem,Model);
    DOREPLIFETIME(ATinyItem,Label);
    DOREPLIFETIME(ATinyItem,Holder);
    DOREPLIFETIME(ATinyItem,LiftStart);
    DOREPLIFETIME(ATinyItem,RestingPosition);
    DOREPLIFETIME(ATinyItem,RestingRotation);
}
void ATinyItem::UpdateGrip()
{
    if(!Body->GetStaticMesh())return;
    if(Holder)
    {
        GripHeight=Holder->bIsCrouched?71:110;
        Body->SetSimulatePhysics(false);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    else
    {
        const FRepMovement& State=GetReplicatedMovement();
        const bool bResume=!HasAuthority() && IsReplicatingMovement() && State.bRepPhysics
            && Body->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
        if(bResume)
            SetActorLocationAndRotation(State.Location,State.Rotation,false,nullptr,ETeleportType::TeleportPhysics);
        Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Body->SetSimulatePhysics(true);
        if(bResume)
        {
            Body->SetPhysicsLinearVelocity(State.LinearVelocity);
            Body->SetPhysicsAngularVelocityInDegrees(State.AngularVelocity);
        }
        Body->WakeAllRigidBodies();
    }
}
bool ATinyItem::Pair(ATinyCharacter* Mate)
{
    if(!HasAuthority()||!IsHeavy()||Assistant||!IsValid(Holder)||!IsValid(Mate)||Holder==Mate||
        Mate->Carry||!Mate->CanAct()||!Holder->CanAct()||Mate->Casualty||Holder->Casualty||
        Mate->Climb->IsClimbing()||Holder->Climb->IsClimbing()||
        FVector::DistSquared(Holder->GetActorLocation(),Mate->GetActorLocation())>310.*310.)return false;
    FCollisionQueryParams Check(SCENE_QUERY_STAT(TinyPair),true,Mate);
    Check.AddIgnoredActor(Holder);
    if(GetWorld()->LineTraceTestByChannel(Mate->GetPawnViewLocation(),Holder->GetPawnViewLocation(),ECC_Visibility,Check))return false;
    Assistant=Mate;
    Mate->Carry=this;
    Mate->ForceNetUpdate();
    ForceNetUpdate();
    Sound(true);
    return true;
}
void ATinyItem::Unpair()
{
    if(!HasAuthority())return;
    if(IsValid(Assistant)&&Assistant->Carry==this)
    {
        Assistant->Carry=nullptr;
        Assistant->ForceNetUpdate();
    }
    Assistant=nullptr;
    ForceNetUpdate();
}
void ATinyItem::Follow()
{
    if(!IsValid(Holder)||!Body->GetStaticMesh())return;
    // The viewing camera can orbit independently of the arms.
    const FRotator View=Holder->GetController()?Holder->GetControlRotation():Holder->GetBaseAimRotation();
    const auto* State=GetWorld()->GetGameState();
    const double Age=FMath::Max(0.,(State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds())-LiftStart);
    const float Progress=FMath::Clamp(float(Age/.58),0.f,1.f);
    const float Alpha=FMath::SmoothStep(.06f,1.f,Progress);
    const float Sweep=FMath::Sin(UE_PI*Alpha);
    const bool Low=Holder->bIsCrouched;
    GripHeight=FMath::FInterpTo(GripHeight,Low?71.f:110.f,GetWorld()->GetDeltaSeconds(),15.f);
    const FVector From=Holder->GetActorLocation()+FVector(0,0,GripHeight-Holder->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FRotator Flat=FRotator(0,View.Yaw,0);
    const FVector Right=Flat.RotateVector(FVector::RightVector);
    const float Move=FMath::Clamp(float(Holder->GetVelocity().Size2D()/525.),0.f,1.f);
    const float Sway=Move*FMath::Sin(14.*Age);
    FVector Grip=From+Flat.Vector()*(Low?63.:58.)+Right*(Sway*1.65)
        +FVector(0,0,FMath::Clamp(View.Vector().Z*17,-15.,15.)+Sway*1.7+1.1*FMath::Sin(Age*2.4));
    const bool Shared=IsValid(Assistant)&&Assistant->Carry==this;
    if(Shared)
    {
        const FVector Other=Assistant->GetActorLocation();
        const FVector Delta=Other-Holder->GetActorLocation();
        if(HasAuthority()&&(Delta.SizeSquared()>345.*345.||FMath::Abs(Delta.Z)>118.||!Assistant->CanAct()||!Holder->CanAct()))
        {
            Unpair();
            return;
        }
        Grip=(Holder->GetActorLocation()+Other)*.5+FVector(0,0,9+Sway*2);
    }
    const FVector To=FMath::Lerp(RestingPosition,Grip,double(Alpha))+FVector(0,0,19*Sweep)+Right*(9*Sweep);
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyGrip),false,this);
    Params.AddIgnoredActor(Holder);
    if(Shared)Params.AddIgnoredActor(Assistant);
    const bool Disc=Model==TEXT("Button")||Model==TEXT("Coin")||Model==TEXT("BottleCap")||Model==TEXT("Nut");
    const bool Long=Body->GetStaticMesh()->GetBounds().BoxExtent.X>60;
    FRotator Aim(Long?11.+3*Sway:4.+Sway,View.Yaw+(Long?81.:68.)+4*Sway,Disc?59.:-16.);
    if(Shared)Aim=(Assistant->GetActorLocation()-Holder->GetActorLocation()).Rotation();
    const FQuat Q=FQuat::Slerp(RestingRotation,Aim.Quaternion(),FMath::SmoothStep(.13f,.92f,Progress))
        *FRotator(13*Sweep,-14*Sweep,26*Sweep).Quaternion();
    const auto Shape=FCollisionShape::MakeBox(Body->GetStaticMesh()->GetBounds().BoxExtent);
    // Keep the whole oriented prop clear of walls even while it rolls up
    // from the floor. Ignore the holder and the mesh in the query.
    const bool bBlocked=GetWorld()->SweepSingleByChannel(Hit,From,To,Q,ECC_WorldStatic,Shape,Params);
    if(!bBlocked||!Hit.bStartPenetrating)
        SetActorLocationAndRotation(bBlocked?Hit.Location:To,Q,false,nullptr,ETeleportType::TeleportPhysics);
    else
    {
        // A long object may be able to move clear of a wall even if its
        // starting box (centred on the character) overlaps that wall.
        if(!GetWorld()->OverlapBlockingTestByChannel(To,Q,ECC_WorldStatic,Shape,Params)
            && !GetWorld()->LineTraceTestByChannel(From,To,ECC_WorldStatic,Params))
            SetActorLocationAndRotation(To,Q,false,nullptr,ETeleportType::TeleportPhysics);
    }
}
bool ATinyItem::FindRelease(FVector& Point,FQuat& Rotation) const
{
    if(!Holder||!Body->GetStaticMesh())return false;
    const FVector Centre=Holder->GetActorLocation();
    const auto* Capsule=Holder->GetCapsuleComponent();
    const FVector From=Centre+FVector(0,0,Holder->bIsCrouched?14.:20.);
    const FVector Extent=Body->GetStaticMesh()->GetBounds().BoxExtent+FVector(2);
    const auto Shape=FCollisionShape::MakeBox(Extent);
    const FCollisionQueryParams Test(SCENE_QUERY_STAT(TinyRelease),false,this);
    FCollisionQueryParams Path=Test;
    Path.AddIgnoredActor(Holder);
    const double Yaw=Holder->GetControlRotation().Yaw;
    // Before reactivating Chaos, fit a padded OBB outside the player's
    // capsule. Sweep the path as well to avoid dropping through thin walls.
    for(double Turn:{0.,35.,-35.,70.,-70.,100.,-100.})
    {
        const FVector Dir=FRotator(0,Yaw+Turn,0).Vector();
        for(int32 Attempt=0;Attempt<2;++Attempt)
        {
            const FQuat Q=Attempt==0?FRotator(0,Turn,0).Quaternion()*GetActorQuat()
                :FRotator(0,Yaw+Turn+90,0).Quaternion();
            const double Depth=FVector::DotProduct(Q.UnrotateVector(Dir).GetAbs(),Extent);
            const FVector Candidate=From+Dir*(Capsule->GetScaledCapsuleRadius()+Depth+3.);
            if(GetWorld()->OverlapBlockingTestByChannel(Candidate,Q,ECC_PhysicsBody,Shape,Test))continue;
            if(GetWorld()->SweepTestByChannel(From,Candidate,Q,ECC_PhysicsBody,Shape,Path))continue;
            Point=Candidate;
            Rotation=Q;
            return true;
        }
    }
    return false;
}
bool ATinyItem::SetGrip(ATinyCharacter* NewHolder,bool bLaunch,bool bForce)
{
    if(!HasAuthority()||(NewHolder&&Holder))return false;
    auto* Previous=Holder.Get();
    if(!NewHolder && Previous)
    {
        FVector Point;
        FQuat Rotation;
        if(!FindRelease(Point,Rotation))
        {
            // A normal release in a tight gap can be retried. At disconnect
            // the last resting pose is preferable to leaving an orphan.
            if(!bForce)return false;
            Point=RestingPosition;
            Rotation=RestingRotation;
        }
        SetActorLocationAndRotation(Point,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
    }
    if(!NewHolder&&Assistant)Unpair();
    if(IsHeavy())bLaunch=false;
    Thrower=bLaunch&&Previous&&MissionPart?Previous:nullptr;
    if(Thrower.IsValid())
    {
        LastFlight=GetActorLocation();
        CatchUntil=GetWorld()->GetTimeSeconds()+4.;
    }
    SetActorTickEnabled(Thrower.IsValid());
    Holder=NewHolder;
    // Carry is reconstructed in each view from replicated lift data.
    // Only free rigid bodies use networked physics transforms.
    SetReplicateMovement(!Holder);
    UpdateGrip();
    if(Holder)
    {
        RestingPosition=GetActorLocation();
        RestingRotation=GetActorQuat();
        LiftStart=GetWorld()->GetTimeSeconds();
        Follow();
        Sound(true);
    }
    else if(Previous)
    {
        FVector Velocity=Previous->GetVelocity()*.62;
        if(!bLaunch)Velocity+=Previous->GetActorForwardVector()*66;
        if(bLaunch)Velocity+=Previous->GetBaseAimRotation().Vector()*FMath::Clamp(1430.-Mass*20.,720.,1350.)+FVector(0,0,158);
        if(bLaunch)
            if(auto* D=ADisasterManager::Find(GetWorld()))D->Life->Hear(GetActorLocation()+Velocity*.65,true);
        Body->SetPhysicsLinearVelocity(Velocity);
        Body->SetPhysicsAngularVelocityInDegrees(bLaunch?FVector(100,250,55):FVector::ZeroVector);
    }
    ForceNetUpdate();
    return true;
}
void ATinyItem::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!HasAuthority()||Holder||!Thrower.IsValid()||GetWorld()->GetTimeSeconds()>CatchUntil)
    {SetActorTickEnabled(false);return;}
    const FVector P=GetActorLocation();
    // Count the leading edge of a tumbling component as it reaches the
    // mouth. The body's centre can stay outside when it hits the lip.
    const FVector Reach=Body->Bounds.BoxExtent;
    const FVector C(-2105,-5685,190);
    const FVector Half(114.,164.+FMath::Min(67.,Reach.Y),31.+FMath::Min(16.,Reach.Z));
    const FBox Bin(C-Half,C+Half);
    const bool Inside=Bin.IsInsideOrOn(P)||((P-LastFlight).SizeSquared()<FMath::Square(350.)&&
        FMath::LineBoxIntersection(Bin,LastFlight,P,P-LastFlight));
    LastFlight=P;
    if(Inside)
        if(auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>())Mode->AcceptPart(this,Thrower.Get());
}
void ATinyItem::Impact(UPrimitiveComponent*,AActor*,UPrimitiveComponent*,FVector Impulse,const FHitResult&)
{
    if(!HasAuthority()||Holder)return;
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now>1.5 && Now-LastClink>.35 && Impulse.Size()>Mass*140){
        LastClink=Now;
        Sound(false);
        if(Impulse.Size()>Mass*310)
            if(auto* D=ADisasterManager::Find(GetWorld()))D->Life->Hear(GetActorLocation(),false);
    }
}
void ATinyItem::Sound_Implementation(bool bPickup)
{
    TinyAudio::At(this,bPickup?TEXT("Pickup"):TEXT("Impact"),bPickup?.65f:.8f);
}
