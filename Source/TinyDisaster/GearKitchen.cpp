#include "FieldPack.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "KitchenLife.h"
#include "ExplorerVisual.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace KitchenGear
{
    constexpr double Stroke=.94;
    constexpr double Retract=4.3;
    constexpr double WetGrace=.38;
    double Clock(UWorld* World)
    {
        const auto* State=World->GetGameState();
        return State?State->GetServerWorldTimeSeconds():World->GetTimeSeconds();
    }

    bool CanTow(const ATinyCharacter* Hero)
    {
        return IsValid(Hero)&&!Hero->IsDead()&&!Hero->Carrier&&!Hero->Casualty&&!Hero->bGliding&&
            Hero->GetCharacterMovement()->MovementMode!=MOVE_None&&!Hero->Climb->IsClimbing();
    }

    bool Clear(UWorld* World,const ATinyCharacter* Rescuer,const ATinyCharacter* Target,const FVector& End)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(TDRescueLine),true,Rescuer);
        if(Target)Q.AddIgnoredActor(Target);
        const FVector From=Rescuer->GetActorLocation()+FVector(0.,0.,18.);
        return !World->LineTraceTestByChannel(From,End,ECC_Visibility,Q);
    }
}

bool UFieldPack::IsFitted(int Slot) const
{
    return Slot>=0&&(Slot==DeckSlot||Slot==FoilSlot||Slot==HaulSlot||Slot==ShellSlot||Slot==FeltSlot);
}

bool UFieldPack::Rowing(double Now) const
{
    const auto* Hero=OwnerHero();
    return StrokeEnd>Now&&Afloat()&&Hero->CanAct()&&!Hero->Carry&&!Hero->Casualty&&!Hero->bGliding;
}

bool UFieldPack::CanUseKitchenTool(uint8 Id) const
{
    const auto* Hero=OwnerHero();
    if(!KitchenTool(Id)||!Hero->CanAct()||Hero->Casualty||Hero->bGliding)return false;
    const double Now=KitchenGear::Clock(GetWorld());
    switch(Id)
    {
    case Paddle: return Afloat()&&!Hero->Carry&&!Hero->bIsCrouched&&Hero->Stamina>=5.f&&StrokeEnd<=Now&&LineEnd<=Now;
    case Winch: return !Hero->Carry&&!Hero->bIsCrouched&&Hero->Stamina>=8.f&&LineEnd<=Now&&StrokeEnd<=Now;
    default: return true;
    }
}

bool UFieldPack::UseKitchenTool(uint8 Cell,uint8 Id)
{
    if(!CanUseKitchenTool(Id))return false;
    auto* Hero=OwnerHero();
    switch(Id)
    {
    case Sponge:
    case Skiff:
        DeckSlot=DeckSlot==Cell?INDEX_NONE:Cell;
        Hull=0;
        StrokeEnd=0.;
        return true;
    case Foil:
        FoilSlot=FoilSlot==Cell?INDEX_NONE:Cell;
        return true;
    case Sling:
        HaulSlot=HaulSlot==Cell?INDEX_NONE:Cell;
        return true;
    case Paddle:
        StrokeEnd=KitchenGear::Clock(GetWorld())+KitchenGear::Stroke;
        bBladeDry=true;
        StrokeDirection=FRotator(0.,Hero->GetBaseAimRotation().Yaw,0.).Vector();
        WearSlot(Cell,3);
        Hero->WindEffort(5.f);
        return true;
    case Winch:
        if(!CastLifeline())return false;
        WearSlot(Cell,6);
        Hero->WindEffort(8.f);
        return true;
    default:return false;
    }
}

// A whole charge of wear is written as one inventory transaction, never per frame.
void UFieldPack::AccrueWear(int Slot,float& Sum,float Amount)
{
    if(Slot<0||Amount<=0.f)return;
    Sum+=Amount;
    const int Charge=FMath::FloorToInt(Sum);
    if(Charge<4&&Charge<HealthAt(Slot))return;
    Sum-=Charge;
    if(WearSlot(Slot,Charge))Commit();
}

void UFieldPack::Scorch(float Dt)
{
    if(GetOwner()->HasAuthority())AccrueWear(FoilSlot,FoilWear,Dt*1.25f);
}

FVector UFieldPack::ApplyWater(float SurfaceZ,FVector Flow,float Dt)
{
    auto* Hero=OwnerHero();
    if(!Hero->HasAuthority())return Flow;
    const double Now=KitchenGear::Clock(GetWorld());
    LastWet=Now;
    const uint8 Kind=At(DeckSlot);
    const bool Heavy=Hero->Carry&&Hero->Carry->IsHeavy();
    const bool Deploy=Hero->CanAct()&&!Hero->bGliding&&HealthAt(DeckSlot)&&
        (Kind==Sponge||(Kind==Skiff&&!Heavy&&!Hero->Casualty));
    const uint8 Old=Hull;
    Hull=Deploy?Kind:0;
    if(Hull!=Old)
    {
        Hero->ForceNetUpdate();
    }
    // Timed to the blade's entry rather than the start of the wind-up.
    const bool Dip=bBladeDry&&Rowing(Now)&&StrokeEnd-Now<.74;
    if(Dip)bBladeDry=false;
    if(((Hull&&!Old)||Dip)&&Now>=NextSplash)
    {
        NextSplash=Now+.45;
        if(auto* Kitchen=UKitchenLife::Find(GetWorld()))
        {
            FVector Where=Hero->GetActorLocation();
            if(Dip)Where+=Hero->GetActorRightVector()*88.;
            Where.Z=SurfaceZ;
            Kitchen->Cue(EKitchenSound::Splash,Where);
        }
    }
    if(RescueLead.IsValid()&&RescueLead->Pack->Towed==Hero)Flow*=.18;
    // A fixed anchor works even if the player has only a line, without a boat.
    if(Winding(Now)&&!bReelCrew)
    {
        const FVector D=FVector(Anchor)-Hero->GetActorLocation();
        Flow=Flow*.12+D.GetSafeNormal2D()*FMath::Min(440.,D.Size2D()*2.);
    }
    else if(Hull)
    {
        Flow*=((Hull==Sponge?.60:.38)-.10*Rank(Hull));
        if(Rowing(Now))
        {
            // Smooth power stroke, then a short feathered return.
            const double Phase=FMath::Clamp(1.-(StrokeEnd-Now)/KitchenGear::Stroke,0.,1.);
            const double Pull=FMath::Sin(UE_DOUBLE_PI*FMath::Min(Phase/.76,1.));
            Flow+=StrokeDirection*((432.+108.*Rank(Paddle))*Pull);
        }
    }
    if(Hull)AccrueWear(DeckSlot,DeckWear,Dt*(Hull==Sponge?.9f:.75f));
    return Flow;
}

bool UFieldPack::CastLifeline()
{
    const auto* Hero=OwnerHero();
    const FVector From=Hero->GetPawnViewLocation();
    const FVector Aim=Hero->GetBaseAimRotation().Vector();
    const double Reach=1440.+360.*Rank(Winch);
    const double Now=KitchenGear::Clock(GetWorld());
    ATinyCharacter* NearestMate=nullptr;
    double Best=.85;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        auto* Mate=*It;
        if(Mate==Hero||!KitchenGear::CanTow(Mate))continue;
        if(!Mate->IsDown()&&!Mate->IsStunned()&&Now-Mate->Pack->LastWet>KitchenGear::WetGrace)continue;
        const FVector D=Mate->GetActorLocation()-From;
        if(D.SizeSquared()>Reach*Reach||D.SizeSquared()<150.*150.)continue;
        const double Score=D.GetSafeNormal().Dot(Aim)-.04*D.Size()/Reach;
        if(Score<=Best||!KitchenGear::Clear(GetWorld(),Hero,Mate,Mate->GetActorLocation()))continue;
        Best=Score;
        NearestMate=Mate;
    }
    if(NearestMate)
    {
        if(NearestMate->Pack->RescueLead.IsValid())return false;
        NearestMate->Pack->RescueLead=OwnerHero();
        Towed=NearestMate;
        bReelCrew=true;
    }
    else
    {
        if(Now-LastWet>KitchenGear::WetGrace)return false;
        FHitResult Bank;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(TDBank),true,Hero);
        // Runtime kitchen shells are attached to the manager with absolute
        // transforms. Their BlockAll profile marks the fixed shore, while
        // drawers and doors are WorldDynamic and cannot serve as anchors.
        if(!GetWorld()->LineTraceSingleByChannel(Bank,From,From+Aim*Reach,ECC_Visibility,Q)||
            !Bank.GetComponent()||Bank.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic||
            Bank.bStartPenetrating||Bank.ImpactNormal.Z<-.1||Bank.Distance<140.)return false;
        const FVector End=Bank.ImpactPoint+Bank.ImpactNormal*4.;
        if(!KitchenGear::Clear(GetWorld(),Hero,nullptr,End))return false;
        Anchor=End;
        bReelCrew=false;
    }
    LineEnd=Now+KitchenGear::Retract;
    return true;
}

void UFieldPack::ClearLifeline()
{
    if(IsValid(Towed)&&Towed->Pack->RescueLead.Get()==GetOwner())Towed->Pack->RescueLead.Reset();
    Towed=nullptr;
    LineEnd=0.;
    bReelCrew=false;
}

void UFieldPack::TickEquipment(float Dt)
{
    auto* Hero=OwnerHero();
    const double Now=KitchenGear::Clock(GetWorld());
    if(Hull&&(!Hero->CanAct()||Now-LastWet>KitchenGear::WetGrace))
    {
        Hull=0;
        StrokeEnd=0.;
        Hero->ForceNetUpdate();
    }
    if(HaulSlot>=0&&Hero->Carry&&Hero->Carry->IsHeavy()&&!Hero->Carry->Assistant&&Hero->GetVelocity().SizeSquared2D()>25.)
        AccrueWear(HaulSlot,HaulWear,Dt*.25f);
    if(FeltSlot>=0&&Hero->GetCharacterMovement()->IsMovingOnGround())
        AccrueWear(FeltSlot,FeltWear,Dt*float(Hero->GetVelocity().Size2D())/2400.f);
    if(!LineEnd)return;
    auto* Mate=Towed.Get();
    if(!Winding(Now)||!Allowed()||Hero->Carry||Hero->bIsCrouched||Hero->bGliding||
       (bReelCrew&&!KitchenGear::CanTow(Mate))||(!bReelCrew&&Now-LastWet>KitchenGear::WetGrace))
    {
        ClearLifeline();return;
    }
    const FVector Endpoint=Mate?Mate->GetActorLocation():FVector(Anchor);
    const FVector ToRescuer=Hero->GetActorLocation()-Endpoint;
    const double Distance=ToRescuer.Size();
    if(Distance<=140.||Distance>1620.+360.*Rank(Winch)||!KitchenGear::Clear(GetWorld(),Hero,Mate,Endpoint))
    {
        ClearLifeline();return;
    }
    if(!Mate||LineEnd-Now>KitchenGear::Retract-.22)return;
    if(!Mate->IsDown()&&!Mate->IsStunned()&&Now-Mate->Pack->LastWet>KitchenGear::WetGrace)
    {
        ClearLifeline();return;
    }
    // Reel the real capsule with a blocking sweep. Never warp a patient or
    // bypass normal revive / contract delivery rules.
    const double Pull=FMath::Min(Distance-138.,(515.+55.*Rank(Winch))*Dt);
    FHitResult Block;
    Mate->GetCharacterMovement()->SafeMoveUpdatedComponent(ToRescuer.GetSafeNormal()*Pull,Mate->GetActorQuat(),true,Block);
    if(Block.bBlockingHit&&Block.ImpactNormal.Z<.6)ClearLifeline();
}

// Both arm IK and attached meshes call these functions with the same room
// clock. The blade is feathered out of the water on the recovery stroke.
FTransform UFieldPack::OarPose(double Now) const
{
    const double Phase=FMath::Clamp(1.-(StrokeEnd-Now)/KitchenGear::Stroke,0.,1.);
    const double Angle=UE_DOUBLE_PI*FMath::Min(Phase/.76,1.);
    const double Pull=FMath::Sin(Angle);
    const double Feather=Phase<.76?0.:FMath::Sin((Phase-.76)*UE_DOUBLE_PI/.24);
    const FVector Grip(39.-5.*Pull,-4.,48.-9.*Pull+9.*Feather);
    const FVector Axis(-.34*FMath::Cos(Angle)-.16*Feather,-.59-.18*Feather,.81);
    const FQuat Rot=FRotationMatrix::MakeFromZX(Axis,FVector::ForwardVector).ToQuat();
    return FTransform(Rot*FQuat(FVector::UpVector,Feather*1.45),Grip);
}

FTransform UFieldPack::ReelPose(double Now) const
{
    const double Age=KitchenGear::Retract-(LineEnd-Now);
    const double Cast=FMath::Sin(UE_DOUBLE_PI*FMath::Clamp(Age/.33,0.,1.));
    return FTransform(FRotator(-6.+5.*Cast,0.,90.),FVector(42.+12.*Cast,3.,20.+7.*Cast),FVector(.92));
}

void UFieldPack::AnimateEquipment(float Dt)
{
    if(!Hull&&!Worn&&!Jacket&&!Harness&&!Plating&&!LeftSole&&!Oar&&!LineEnd&&!Reel&&!Deck)return;
    auto* Hero=OwnerHero();
    const double Now=KitchenGear::Clock(GetWorld());
    const bool Eyes=Hero->bFirstPerson&&Hero->IsLocallyControlled();
    auto MeshFor=[](const TCHAR* Key)
    {
        const FString Asset=FString::Printf(TEXT("/Game/Gear/SM_%s.SM_%s"),Key,Key);
        return LoadObject<UStaticMesh>(nullptr,*Asset);
    };
    auto Make=[&](const TCHAR* Key)
    {
        auto* Part=NewObject<UStaticMeshComponent>(Hero);
        Part->SetupAttachment(Hero->GetRootComponent());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetStaticMesh(MeshFor(Key));
        Part->RegisterComponent();
        return Part;
    };
    if(Hull!=LastHull&&Hull)
    {
        if(!Deck)Deck=Make(Spec(Hull).Asset);
        else Deck->SetStaticMesh(MeshFor(Spec(Hull).Asset));
        LastHull=Hull;
    }
    HullBlend=FMath::FInterpConstantTo(HullBlend,Hull?1.f:0.f,Dt,4.f);
    if(Deck)
    {
        Deck->SetVisibility(HullBlend>.01f);
        if(HullBlend>.01f)
        {
            const float Spread=FMath::SmoothStep(0.f,1.f,HullBlend);
            const double Roll=FMath::Clamp(Hero->GetVelocity().Dot(Hero->GetActorRightVector())*.006,-4.,4.);
            const double Height=Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Deck->SetRelativeTransform(FTransform(FRotator(.65*FMath::Sin(Now*3.),0,Roll+1.3*FMath::Sin(Now*2.5)),
                FVector(0,0,-Height-1.+.7*FMath::Sin(Now*4.)),FVector(.1+.9*Spread,.15+.85*Spread,.62+.38*Spread)));
        }
    }
    auto Wearable=[&](TObjectPtr<UStaticMeshComponent>& Part,uint8 Kind,bool Fitted,float& Blend)
    {
        if(!Fitted&&!Part)return;
        Blend=FMath::FInterpConstantTo(Blend,Fitted?1.f:0.f,Dt,5.f);
        if(!Part)Part=Make(Spec(Kind).Asset);
        const bool Visible=!Eyes&&Blend>.01f&&!Hero->Carrier&&!Hero->IsDown()&&!Hero->IsStunned();
        Part->SetVisibility(Visible);
        if(!Visible)return;
        const auto& Chest=Hero->Explorer->VestPose();
        const double Outer=Kind==Sling&&(Worn&4)?1.42:Kind==Sling&&(Worn&1)?1.19:1.;
        const double Fit=.1+.9*FMath::SmoothStep(0.f,1.f,Blend);
        const FTransform Mount(FRotator(0,0,9.*(1.-Fit)),FVector(1.,0.,12.*(1.-Fit)),
            FVector(Fit*Outer,Fit*Outer,Fit));
        Part->SetRelativeTransform(Mount*Chest);
    };
    Wearable(Jacket,Foil,(Worn&1)!=0,FoilBlend);
    Wearable(Harness,Sling,(Worn&2)!=0,SlingBlend);
    Wearable(Plating,Shell,(Worn&4)!=0,ShellBlend);

    if((Worn&8)&&!LeftSole)
    {
        LeftSole=Make(Spec(Felt).Asset);
        RightSole=Make(Spec(Felt).Asset);
        BootRig=Hero->FindComponentByClass<UPoseableMeshComponent>();
    }
    if(LeftSole)
    {
        const bool Visible=(Worn&8)&&!Eyes&&BootRig.IsValid()&&!Hero->IsDown()&&!Hero->IsStunned();
        LeftSole->SetVisibility(Visible);
        RightSole->SetVisibility(Visible);
        if(Visible)
        {
            auto Fit=[&](UStaticMeshComponent* Shoe,FName Ankle,FName Toe)
            {
                const FVector A=BootRig->GetBoneLocation(Ankle);
                const FVector B=BootRig->GetBoneLocation(Toe);
                const FQuat Axis=FRotationMatrix::MakeFromXY(B-A,Hero->GetActorRightVector()).ToQuat();
                Shoe->SetWorldTransform(FTransform(Axis,FMath::Lerp(A,B,.47)-FVector(0,0,2.4),FVector(.97)));
            };
            Fit(LeftSole,TEXT("LeftFoot"),TEXT("LeftToeBase"));
            Fit(RightSole,TEXT("RightFoot"),TEXT("RightToeBase"));
        }
    }

    const bool Pull=Rowing(Now);
    if(Pull&&!Oar)Oar=Make(Spec(Paddle).Asset);
    if(Oar)Oar->SetVisibility(Pull);
    if(Pull)Oar->SetRelativeTransform(OarPose(Now));
    const bool Rescue=Winding(Now);
    if(Rescue&&!Reel)
    {
        Reel=Make(Spec(Winch).Asset);
        Cable=Make(TEXT("Line"));
    }
    if(!Reel)return;
    Reel->SetVisibility(Rescue);
    Cable->SetVisibility(Rescue);
    if(Rescue)
    {
        Reel->SetRelativeTransform(ReelPose(Now));
        const FVector Start=Reel->GetComponentTransform().TransformPosition(FVector(23.,4.,6.));
        const FVector End=IsValid(Towed)?Towed->GetActorLocation():FVector(Anchor);
        const double Age=KitchenGear::Retract-(LineEnd-Now);
        const FVector Span=(End-Start)*FMath::SmoothStep(0.,.22,Age);
        if(Span.IsNearlyZero()){Cable->SetVisibility(false);return;}
        Cable->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Span).ToQuat(),Start+.5*Span,
                                           FVector(1.35,1.35,.01*Span.Size())));
    }
}
