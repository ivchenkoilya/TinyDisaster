#include "TinyCharacter.h"
#include "FieldPack.h"
#include "TinyVoice.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "TinyClimb.h"
#include "DisasterManager.h"
#include "TinyController.h"
#include "HouseLife.h"
#include "ExplorerVisual.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ATinyCharacter::ATinyCharacter()
{
    // Even a player at the opposite end of the room can own a visible item.
    bAlwaysRelevant=true;
    PrimaryActorTick.bCanEverTick=true;
    GetCapsuleComponent()->InitCapsuleSize(34,90);
    GetCapsuleComponent()->SetNotifyRigidBodyCollision(true);
    GetCapsuleComponent()->OnComponentHit.AddDynamic(this,&ATinyCharacter::Struck);
    auto* Move=GetCharacterMovement();
    Move->GetNavAgentPropertiesRef().bCanCrouch=true;
    Move->SetCrouchedHalfHeight(57);
    Move->MaxWalkSpeed=420;
    Move->MaxWalkSpeedCrouched=215;
    Move->BrakingDecelerationWalking=2150;
    Move->MaxAcceleration=2650;
    Move->MaxStepHeight=42;
    Move->JumpZVelocity=490;
    Move->AirControl=.46f;
    Move->Mass=62;
    Move->StandingDownwardForceScale=0;
    Move->bIgnoreBaseRotation=true;
    Move->bImpartBaseAngularVelocity=false;
    Move->PushForceFactor=320;
    Move->InitialPushForceFactor=36;
    Move->RepulsionForce=0;
    Move->bOrientRotationToMovement=true;
    Move->RotationRate=FRotator(0,580,0);
    bUseControllerRotationYaw=false;
    Explorer=CreateDefaultSubobject<UExplorerVisual>(TEXT("Explorer"));
    Climb=CreateDefaultSubobject<UTinyClimb>(TEXT("Climb"));
    Pack=CreateDefaultSubobject<UFieldPack>(TEXT("FieldPack"));
    CreateDefaultSubobject<UTinyVoice>(TEXT("VoicePreview"));
    Explorer->SetupAttachment(RootComponent);
    Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
    Boom->SetupAttachment(RootComponent);
    Boom->bUsePawnControlRotation=true;
    Boom->TargetArmLength=388;
    Boom->TargetOffset=FVector(0,0,69);
    Boom->SocketOffset=FVector(0,34,6);
    Boom->ProbeSize=14;
    Boom->bEnableCameraLag=true;
    Boom->CameraLagSpeed=17;
    Boom->CameraLagMaxDistance=35;
    Boom->bUseCameraLagSubstepping=true;
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Camera->SetupAttachment(Boom,USpringArmComponent::SocketName);
    Camera->FieldOfView=86;
    BaseEyeHeight=68;
    CrouchedEyeHeight=40;
}
void ATinyCharacter::BeginPlay()
{
    Super::BeginPlay();
    Explorer->SetStyle(Seat);
}
void ATinyCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if(HasAuthority() && Reason==EEndPlayReason::Destroyed)
    {
        SetDown(true);
        if(IsValid(Carrier))Carrier->SetDown(true);
        Drop(false);
        if(auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>())Mode->ReturnPack(this);
    }
    Super::EndPlay(Reason);
}
void ATinyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATinyCharacter,Seat);
    DOREPLIFETIME(ATinyCharacter,Carry);
    DOREPLIFETIME(ATinyCharacter,Health);
    DOREPLIFETIME(ATinyCharacter,Stamina);
    DOREPLIFETIME(ATinyCharacter,WakeAt);
    DOREPLIFETIME(ATinyCharacter,RespawnAt);
    DOREPLIFETIME(ATinyCharacter,StunUntil);
    DOREPLIFETIME(ATinyCharacter,Knockback);
    DOREPLIFETIME(ATinyCharacter,bGliding);
    DOREPLIFETIME(ATinyCharacter,bBalancing);
    DOREPLIFETIME(ATinyCharacter,bExhausted);
    DOREPLIFETIME(ATinyCharacter,Casualty);
    DOREPLIFETIME(ATinyCharacter,Carrier);
    DOREPLIFETIME(ATinyCharacter,AssistUntil);
}
bool ATinyCharacter::Playing() const
{
    const ATinyController* C=Cast<ATinyController>(Controller);
    const ATinyState* State=GetWorld()->GetGameState<ATinyState>();
    return C && !C->InIntro() && C->Screen==0 && State && !State->bLobby && State->DeliveredMask!=7;
}
void ATinyCharacter::SetupPlayerInputComponent(UInputComponent* Component)
{
    Super::SetupPlayerInputComponent(Component);
    auto* PC=Cast<APlayerController>(Controller);
    auto* Input=Cast<UEnhancedInputComponent>(Component);
    if(!PC || !PC->GetLocalPlayer() || !Input)return;
    auto* Sub=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if(!Sub)return;
    Sub->ClearAllMappings();
    Keys=NewObject<UInputMappingContext>(this);
    Actions.Reset();
    auto Axis=[&](FKey Key,auto Fn,bool Negative=false){
        auto* Action=NewObject<UInputAction>(this);
        Action->ValueType=EInputActionValueType::Axis1D;
        Actions.Add(Action);
        auto& Map=Keys->MapKey(Action,Key);
        if(Negative)Map.Modifiers.Add(NewObject<UInputModifierNegate>(Keys));
        Input->BindAction(Action,ETriggerEvent::Triggered,this,Fn);
    };
    Axis(EKeys::W,&ATinyCharacter::Forward);
    Axis(EKeys::S,&ATinyCharacter::Forward,true);
    Axis(EKeys::D,&ATinyCharacter::Strafe);
    Axis(EKeys::A,&ATinyCharacter::Strafe,true);
    Axis(EKeys::MouseX,&ATinyCharacter::Turn);
    Axis(EKeys::MouseY,&ATinyCharacter::Look,true);
    using FKeyFn=void (ATinyCharacter::*)();
    auto Key=[&](FKey K,FKeyFn Down,FKeyFn Up=nullptr){
        auto* Action=NewObject<UInputAction>(this);
        Actions.Add(Action);
        Keys->MapKey(Action,K);
        Input->BindAction(Action,ETriggerEvent::Started,this,Down);
        if(Up)Input->BindAction(Action,ETriggerEvent::Completed,this,Up);
    };
    Key(EKeys::LeftShift,&ATinyCharacter::StartRunning,&ATinyCharacter::StopRunning);
    Key(EKeys::LeftControl,&ATinyCharacter::Duck,&ATinyCharacter::Stand);
    Key(EKeys::SpaceBar,&ATinyCharacter::DoJump,&ATinyCharacter::StopJumping);
    Key(EKeys::LeftAlt,&ATinyCharacter::StartOrbit,&ATinyCharacter::EndOrbit);
    Key(EKeys::RightAlt,&ATinyCharacter::StartOrbit,&ATinyCharacter::EndOrbit);
    Key(EKeys::V,&ATinyCharacter::ToggleView);
    Key(EKeys::E,&ATinyCharacter::Interact);
    Key(EKeys::H,&ATinyCharacter::Shoulder);
    Key(EKeys::R,&ATinyCharacter::Replay);
    Key(EKeys::G,&ATinyCharacter::BeginRelease,&ATinyCharacter::Release);
    Sub->AddMappingContext(Keys,0);
}
void ATinyCharacter::Forward(const FInputActionValue& V)
{
    if(Playing()&&CanAct())AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).Vector(),V.Get<float>());
}
void ATinyCharacter::Strafe(const FInputActionValue& V)
{
    if(Playing()&&CanAct())AddMovementInput(FRotator(0,GetControlRotation().Yaw+90,0).Vector(),V.Get<float>());
}
// Orbit the boom independently. Aiming, movement and held items keep the
// previous world-space heading. Neither the server nor a remote observer
// sees the local camera turn, even while carrying a second character.
FRotator ATinyCharacter::GetBaseAimRotation() const
{
    // APawn normally consumes the cached camera POV, which follows the Alt
    // orbit and may lag behind a turn by one frame. Use the same aim on both
    // authorities, preserving replicated pitch on proxies with no controller.
    return GetController()?GetControlRotation():Super::GetBaseAimRotation();
}
void ATinyCharacter::StartOrbit()
{
    if(!Playing()||bOrbit)return;
    OrbitAngles=Boom->GetComponentRotation();
    if(Boom->bUsePawnControlRotation)OrbitAngles=GetControlRotation();
    Boom->bUsePawnControlRotation=false;
    bOrbit=true;
}

void ATinyCharacter::EndOrbit(){bOrbit=false;}

void ATinyCharacter::Turn(const FInputActionValue& V)
{
    if(!Playing())return;
    const float Input=CastChecked<ATinyController>(Controller)->Sensitivity*V.Get<float>();
    if(bOrbit)OrbitAngles.Yaw=FRotator::NormalizeAxis(OrbitAngles.Yaw+Input);
    else AddControllerYawInput(Input);
}

void ATinyCharacter::Look(const FInputActionValue& V)
{
    if(!Playing())return;
    const float Input=CastChecked<ATinyController>(Controller)->Sensitivity*V.Get<float>();
    if(bOrbit)OrbitAngles.Pitch=FMath::Clamp(FRotator::NormalizeAxis(OrbitAngles.Pitch)+Input,-80.,80.);
    else AddControllerPitchInput(Input);
}

void ATinyCharacter::DoJump()
{
    if(!Playing()||IsDown()||IsStunned())return;
    if(Climb->IsClimbing())
    {
        if(Climb->IsHanging())ServerMantle();
        else if(Climb->IsOnLadder()||Climb->IsOnLine())ServerDismount();
        return;
    }
    if(!CanAct()||Casualty||bExhausted||(Carry&&Carry->IsHeavy()))return;
    if(GetCharacterMovement()->IsFalling())
    {
        // A second press asks to catch the next lip, never adds speed in midair.
        JumpBuffer=GetVelocity().Z<0?.115f:0.f;
        ServerMantle();
        return;
    }
    Jump();
}
void ATinyCharacter::ServerDismount_Implementation()
{
    if(IsDown()||IsStunned())return;
    if(Climb->Dismount()){CatchUntil=0.;JumpBuffer=0.f;}
}

void ATinyCharacter::ServerMantle_Implementation()
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby||State->DeliveredMask==7||IsDown()||IsStunned()||Casualty||bExhausted||(Carry&&Carry->IsHeavy()))return;
    if(Climb->IsHanging()){Climb->PullUp();return;}
    if(!CanAct())return;
    if(GetCharacterMovement()->IsFalling())CatchUntil=GetWorld()->GetTimeSeconds()+.48;
    else if(GetCharacterMovement()->IsMovingOnGround())Climb->TryMantle();
}
void ATinyCharacter::Replay()
{
    if(Playing()&&IsDown()){ServerGetUp();return;}
    const auto* PC=Cast<ATinyController>(Controller);
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(PC && !PC->Screen && PC->IsRoomHost() && State && State->DeliveredMask==7)ServerReplay();
}
void ATinyCharacter::ServerReplay_Implementation()
{
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(Mode&&State&&Seat==0&&State->DeliveredMask==7)Mode->StartExpedition();
}
void ATinyCharacter::Duck()
{
    if(!Playing())return;
    if(Climb->IsHanging()){ServerDismount();return;}
    if(CanAct()&&!Casualty)Crouch();
}
void ATinyCharacter::Stand(){UnCrouch();}
void ATinyCharacter::StartRunning(){if(Playing()) Sprint(true);}
void ATinyCharacter::StopRunning(){Sprint(false);}
void ATinyCharacter::Sprint(bool bActive)
{
    bRunning=bActive;
    UpdatePace();
    if(!HasAuthority())ServerSprint(bActive);
}
void ATinyCharacter::ServerSprint_Implementation(bool bActive){Sprint(bActive);}
void ATinyCharacter::ToggleView()
{
    if(!Playing())return;
    bFirstPerson=!bFirstPerson;
    Boom->TargetArmLength=bFirstPerson?0:388;
    Boom->SocketOffset=bFirstPerson?FVector::ZeroVector:FVector(0,34,6);
    Boom->bEnableCameraLag=!bFirstPerson;
    Explorer->SetFirstPerson(bFirstPerson);
    bUseControllerRotationYaw=bFirstPerson || Carry;
    GetCharacterMovement()->bOrientRotationToMovement=!bUseControllerRotationYaw;
}
void ATinyCharacter::ClientVacuumSeat_Implementation(int32 Slot,FVector Position)
{
    if(HasAuthority())return;
    VacuumSlot=Slot;
    auto* Move=GetCharacterMovement();
    Move->StopMovementImmediately();
    SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
    if(Slot==INDEX_NONE)Move->SetMovementMode(MOVE_Falling);
    else Move->DisableMovement();
}
void ATinyCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    TickSurvival(Dt);
    if(HasAuthority()&&CatchUntil>0.)
    {
        auto* Move=GetCharacterMovement();
        const double Now=GetWorld()->GetTimeSeconds();
        if(Now>CatchUntil||!Move->IsFalling()||bGliding||!CanAct())CatchUntil=0.;
        else if(Now>=NextAirProbe)
        {
            NextAirProbe=Now+.033;
            if(Climb->TryCatch()){CatchUntil=0.;JumpBuffer=0.f;}
        }
    }
    if(LastSeat!=Seat){LastSeat=Seat; Explorer->SetStyle(Seat);}
    if(bLastCarry!=(Carry!=nullptr))
    {
        bLastCarry=!!Carry;
        Explorer->SetCarrying(bLastCarry);
        bUseControllerRotationYaw=bFirstPerson || bLastCarry;
        GetCharacterMovement()->bOrientRotationToMovement=!bUseControllerRotationYaw;
        if(!bLastCarry)bPressed=false;
    }
    // Ownership and the lift's starting transform arrive independently.
    if(IsValid(Carry) && Carry->Holder==this)Carry->Follow();
    if(IsLocallyControlled())
    {
        if(!Boom->bUsePawnControlRotation)
        {
            if(!Playing())bOrbit=false;
            if(!bOrbit)OrbitAngles=FMath::RInterpTo(OrbitAngles,GetControlRotation(),Dt,16.f);
            Boom->SetWorldRotation(OrbitAngles);
            if(!bOrbit&&OrbitAngles.Equals(GetControlRotation(),.15f))Boom->bUsePawnControlRotation=true;
        }
        if(VacuumSlot>=0)
        {
            if(auto* Robot=ADisasterManager::Find(GetWorld()))
            {
                if(GetCharacterMovement()->MovementMode!=MOVE_None)GetCharacterMovement()->DisableMovement();
                SetActorLocation(Robot->PassengerPosition(VacuumSlot),false,nullptr,ETeleportType::TeleportPhysics);
            }
            else ClientVacuumSeat_Implementation(INDEX_NONE,GetActorLocation());
        }
        if(JumpBuffer>0)
        {
            JumpBuffer-=Dt;
            if(GetCharacterMovement()->IsMovingOnGround())
            {
                JumpBuffer=0;
                if(Playing()&&!Climb->IsClimbing())Jump();
            }
        }
        if(bPressed)HeldTime+=Dt;
        const bool Pinned=VacuumSlot==-2||(!IsDown()&&GetCharacterMovement()->MovementMode==MOVE_None&&!Climb->IsClimbing()&&
            [this](){auto* Hazard=ADisasterManager::Find(GetWorld());return Hazard&&Hazard->Life->Pinned==this;}());
        const float Eye=Pinned?35:(IsDown()||IsStunned())&&!Carrier?-28:(bFirstPerson?(bIsCrouched?39:68):(bGliding?113:(bIsCrouched?52:69)));
        if(!bFirstPerson)Boom->TargetArmLength=FMath::FInterpTo(Boom->TargetArmLength,bGliding?565.f:(Pinned?610.f:(Climb->IsOnLine()?323.f:388.f)),Dt,6.f);
        const float Injury=IsDead()?1.f:IsDown()?.78f:IsStunned()?.53f:FMath::Clamp((36.f-Health)/68.f,0.f,.47f);
        InjuryBlend=FMath::FInterpTo(InjuryBlend,Injury,Dt,IsDead()?2.f:5.f);
        auto& Fx=Camera->PostProcessSettings;
        Fx.bOverride_VignetteIntensity=Fx.bOverride_ColorSaturation=Fx.bOverride_SceneColorTint=true;
        Fx.VignetteIntensity=.82f;
        Fx.ColorSaturation=FVector4(.42,.36,.36,0.);
        Fx.SceneColorTint=IsDead()?FLinearColor(.03f,.03f,.04f):FLinearColor(.93f,.59f,.48f);
        Camera->PostProcessBlendWeight=InjuryBlend;
        const double Now=GetWorld()->GetTimeSeconds();
        if(Injury>.15f&&!IsDead()&&Now>LastBreath)
        {
            LastBreath=Now+FMath::FRandRange(1.8f,2.3f);
            TinyAudio::At(this,TEXT("HouseRumble"),.15f+.28f*Injury);
        }
        const float Pace=GetVelocity().Size2D();
        const bool Grounded=GetCharacterMovement()->IsMovingOnGround();
        const float Run=FMath::Clamp((Pace-400.f)/340.f,0.f,1.f);
        const float StrideLength=bIsCrouched?94.f:FMath::Lerp(205.f,340.f,Run);
        if(Grounded)Stride=FMath::Fmod(Stride+Dt*Pace*2.f*UE_PI/StrideLength,2.f*UE_PI);
        Bob=FMath::FInterpTo(Bob,Grounded?FMath::Clamp(Pace/420.f,0.f,1.f)*(1.f+.65f*Run):0.f,Dt,11.f);
        Landing=FMath::FInterpTo(Landing,0.f,Dt,12.f);
        const double Amplitude=Bob*(bFirstPerson?.82:1.65);
        Boom->SocketOffset=FVector(0,(bFirstPerson?0.:34.)+.73*Amplitude*FMath::Sin(Stride),
            (bFirstPerson?0.:6.)-Amplitude*FMath::Cos(2*Stride)-Landing);
        // Filter sub-centimetre solver motion on a resting rigid body even
        // in first person, where spring-arm lag is deliberately disabled.
        const double Height=GetActorLocation().Z;
        const auto* Base=Cast<UPrimitiveComponent>(GetMovementBaseObject());
        const bool OnProp=Grounded && Pace<8.f && Base && Base->IsSimulatingPhysics();
        if(!bOnProp || !OnProp || FMath::Abs(Height-StableFloorZ)>4.)StableFloorZ=Height;
        else if(FMath::Abs(Height-StableFloorZ)>.6)StableFloorZ=FMath::FInterpTo(StableFloorZ,Height,Dt,7.);
        bOnProp=OnProp;
        // First person has no spring-arm lag. Offset a change of capsule
        // height for one frame, then settle at the new eye level.
        const double Half=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const double Delta=(bFirstPerson && LastHalf>0.)?LastHalf-Half:0.;
        LastHalf=Half;
        const double Pivot=FMath::FInterpTo(Boom->TargetOffset.Z+Delta,double(Eye),Dt,16.);
        Boom->TargetOffset.Z=OnProp?Eye+StableFloorZ-Height:Pivot;
        const double Arm=FVector::Distance(Camera->GetComponentLocation(),GetActorLocation()+Boom->TargetOffset);
        const bool NearWall=!bFirstPerson&&Boom->IsCollisionFixApplied()&&Arm<(bHiddenNearWall?88.:65.);
        if(NearWall!=bHiddenNearWall)
        {
            bHiddenNearWall=NearWall;
            Explorer->SetFirstPerson(bFirstPerson||NearWall);
        }
        if(auto* PC=Cast<ATinyController>(Controller))
        {
            const float BaseFOV=bFirstPerson?PC->FOV:FMath::Clamp(PC->FOV-4.f,70.f,106.f);
            Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView,BaseFOV+(Grounded?Run*2.4f:0.f),Dt,7.f));
        }
    }
    if(GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Size2D()>20)
    {
        if(HasAuthority())
        {
            const FVector Boot=GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-7);
            for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            {
                if(It->Holder||It->Body->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Ignore ||
                    FVector::DistSquared(Boot,It->GetActorLocation())>225.*225.)continue;
                FVector Nearest;
                const float Distance=It->Body->GetClosestPointOnCollision(Boot,Nearest);
                if(Distance<0 || Distance>35)continue;
                const FVector Normal=(Nearest-Boot).GetSafeNormal2D();
                const double Speed=FVector::DotProduct(Normal,GetVelocity()-It->Body->GetPhysicsLinearVelocity());
                if(Speed>15)It->Body->AddImpulseAtLocation(Normal*It->Mass*FMath::Min(Speed*.44,220.)*FMath::Min(Dt*22.,1.),Nearest);
            }
        }
    }
}

// Feet trigger samples when the animation crosses heel strike. The movement
// component's current floor identifies the surface without another trace.
void ATinyCharacter::LandFoot(bool bLeft,float Weight)
{
    const auto* Move=GetCharacterMovement();
    if(!Move->IsMovingOnGround()||!CanAct())return;
    const FVector P=GetActorLocation();
    const bool Rug=P.Z<240&&((P.X>-2916&&P.X<3888&&P.Y>-4068&&P.Y<3744)
        ||(P.X>-21014&&P.X<-15577&&P.Y>-6969&&P.Y<-2232)||ATinyState::AtBase(P));
    const auto* Base=Move->CurrentFloor.HitResult.GetComponent();
    const bool Loose=Base&&Base->IsSimulatingPhysics();
    const bool Soft=Rug||(P.Y<-5000&&P.X>-4300&&P.X<3600&&P.Z>1300);
    const TCHAR* Clip=Loose?TEXT("Impact"):Soft?(bLeft?TEXT("StepRug1"):TEXT("StepRug2")):
        (bLeft?TEXT("StepWood1"):TEXT("StepWood2"));
    const float Intensity=FMath::FRandRange(.72f,.99f)*Weight;
    TinyAudio::At(this,Clip,Intensity*(bIsCrouched?.10f:(Loose?.21f:Soft?.25f:.34f)));
    if(!bIsCrouched&&Weight>.9f&&FMath::FRand()<.17f)
        TinyAudio::At(this,TEXT("HouseCloth"),.065f*Intensity);
}
bool ATinyCharacter::CanJumpInternal_Implementation() const
{
    return CanAct()&&!Casualty&&!bExhausted&&!(Carry&&Carry->IsHeavy())&&Super::CanJumpInternal_Implementation();
}
void ATinyCharacter::OnJumped_Implementation()
{
    Super::OnJumped_Implementation();
    if(HasAuthority())
    {
        CatchUntil=GetWorld()->GetTimeSeconds()+.84;
        Stamina=FMath::Max(0.f,Stamina-9.f);
        RegenAfter=GetWorld()->GetTimeSeconds()+.75;
    }
    TinyAudio::At(this,TEXT("Jump"),.31f);
}
void ATinyCharacter::Landed(const FHitResult& Hit)
{
    CatchUntil=0.;
    const float Speed=float(-GetVelocity().Z);
    if(HasAuthority())
    {
        if(bGliding){bGliding=false;ForceNetUpdate();}
        if(Speed>865.f)Harm(FMath::Min(125.f,(Speed-865.f)*.077f),GetVelocity()*.18);
    }
    Landing=FMath::Clamp(float(-GetVelocity().Z-170.)*.019f,0.f,9.f);
    Super::Landed(Hit);
    if(Landing>1)TinyAudio::At(this,TEXT("Land"),.6f);
}
ATinyItem* ATinyCharacter::Target() const
{
    FVector Eye=GetPawnViewLocation();
    FVector ForwardDir=GetBaseAimRotation().Vector();
    ATinyItem* Best=nullptr;
    double Score=-1;
    FCollisionQueryParams Filter(SCENE_QUERY_STAT(TinyReach),true,this);
    for(TActorIterator<ATinyItem> It(GetWorld()); It; ++It)
    {
        if(It->Holder)continue;
        FVector Delta=It->GetActorLocation()-Eye;
        if(Delta.SizeSquared()>FMath::Square(308.))continue;
        double Dot=FVector::DotProduct(Delta.GetSafeNormal(),ForwardDir);
        if(Dot<.23)continue;
        double S=Dot-.0011*Delta.Size();
        if(S<=Score)continue;
        FHitResult Hit;
        if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,It->GetActorLocation(),ECC_Visibility,Filter) && Hit.GetActor()!=*It)continue;
        Best=*It;
        Score=S;
    }
    return Best;
}
void ATinyCharacter::Interact()
{
    if(auto* C=Cast<ATinyController>(GetController());C&&C->SkipIntro())return;
    if(Playing())ServerAction();
}
void ATinyCharacter::ServerAction_Implementation()
{
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby||State->DeliveredMask==7||IsDown()||IsStunned())return;
    if(Climb->IsHanging()){Climb->PullUp();return;}
    if(Climb->IsClimbing())return;
    if(Casualty){SetDown();return;}
    if(auto* Danger=ADisasterManager::Find(GetWorld()))
        if(Danger->Intervene(this)||Danger->IsTrapped(this))return;
    if(GetCharacterMovement()->MovementMode==MOVE_None)return;
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(Mode&&Mode->Deposit(this))return;
    if(!Carry&&HelpTeammate())return;
    if(!Carry&&Pack->Interact())return;
    if(Carry&&Carry->IsHeavy()){Drop(false,false);return;}
    if(Climb->TryClimb())return;
    if(!Carry&&!Target()&&Climb->TryMantle())return;
    if(Carry)Drop(false,false);
    else if(auto* Item=Target())ServerUse(Item);
}
void ATinyCharacter::ServerUse_Implementation(ATinyItem* Item)
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby||State->DeliveredMask==7)return;
    if(!CanAct()||Casualty||!IsValid(Item)||Carry||Item->Holder||GetWorld()->GetTimeSeconds()<NextUse||Target()!=Item)return;
    if(GetCharacterMovement()->MovementMode==MOVE_None)return;
    NextUse=GetWorld()->GetTimeSeconds()+.15;
    if(!Item->SetGrip(this))return;
    Carry=Item;
    UE_LOG(LogTemp,Display,TEXT("TD pickup slot=%u item=%s"),Seat,*Item->Model);
}
void ATinyCharacter::BeginRelease()
{
    bPressed=Playing() && Carry;
    HeldTime=0;
}
void ATinyCharacter::Release()
{
    if(!bPressed)return;
    bPressed=false;
    if(Playing())ServerRelease(HeldTime>.24f);
}
void ATinyCharacter::ServerRelease_Implementation(bool bThrow){Drop(bThrow,false);}
void ATinyCharacter::Drop(bool bThrow,bool bForce)
{
    if(!HasAuthority())return;
    if(IsValid(Carry) && Carry->Assistant==this){Carry->Unpair(); Carry=nullptr;}
    if(IsValid(Carry) && Carry->Holder==this)
    {
        if(!Carry->SetGrip(nullptr,bThrow,bForce))return;
        UE_LOG(LogTemp,Display,TEXT("TD release slot=%u item=%s throw=%d"),Seat,*Carry->Model,bThrow);
    }
    Carry=nullptr;
    bPressed=false;
}
