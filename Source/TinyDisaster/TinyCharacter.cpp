#include "TinyCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "FieldPack.h"
#include "TinyVoice.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "TinyClimb.h"
#include "DisasterManager.h"
#include "KitchenLife.h"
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
    Move->BrakingDecelerationWalking=1550;
    Move->MaxAcceleration=1840;
    Move->GroundFriction=5.8f;
    Move->BrakingFrictionFactor=1.f;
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
    Move->RotationRate=FRotator(0,445,0);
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
    return C && !C->ScoutCamera && !C->bHostFlight && !C->InIntro() && C->Screen==0 && State && !State->bLobby && State->DeliveredMask!=7;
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
    // SceneViewport already converts upward cursor motion to positive MouseY.
    Axis(EKeys::MouseY,&ATinyCharacter::Look);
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
    Key(EKeys::V,&ATinyCharacter::ViewOrClimb);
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

void ATinyCharacter::ApplyLook(float Yaw,float Pitch)
{
    auto* Pilot=Cast<ATinyController>(Controller);
    if(!Pilot||Pilot->Screen)return;
    if(Pilot->ScoutCamera)
    {
        FRotator View=Pilot->ScoutCamera->GetActorRotation();
        View.Yaw+=Yaw*Pilot->Sensitivity;
        View.Pitch=FMath::Clamp(View.Pitch+Pitch*Pilot->Sensitivity,-89.,89.);
        Pilot->ScoutCamera->SetActorRotation(View);
        return;
    }
    if(!Playing()&&!Pilot->bHostFlight)return;
    // One conversion for both cameras. Legacy AddController*Input can
    // apply additional per-axis engine scaling after our user setting.
    auto* PC=CastChecked<ATinyController>(Controller);
    if(PC->IsLookInputIgnored())return;
    FRotator A=bOrbit?OrbitAngles:GetControlRotation();
    A.Yaw=FRotator::NormalizeAxis(A.Yaw+Yaw*PC->Sensitivity);
    A.Pitch=FMath::Clamp(FRotator::NormalizeAxis(A.Pitch)+Pitch*PC->Sensitivity,-88.,88.);
    if(bOrbit)OrbitAngles=A;
    else PC->SetControlRotation(A);
}
void ATinyCharacter::Turn(const FInputActionValue& V){ApplyLook(V.Get<float>(),0.f);}
void ATinyCharacter::Look(const FInputActionValue& V){ApplyLook(0.f,V.Get<float>());}

void ATinyCharacter::ViewOrClimb()
{
    if(Climb->IsOnLadder()||Climb->CanMount(1))return;
    ToggleView();
}

void ATinyCharacter::UpdateClimbInput()
{
    const auto* PC=Cast<ATinyController>(Controller);
    if(!PC)return;
    const bool Live=Playing();
    const bool Attached=Climb->IsManual();
    const bool V=PC->IsInputKeyDown(EKeys::V)&&!Climb->IsOnLine();
    const bool W=PC->IsInputKeyDown(EKeys::W);
    const bool S=PC->IsInputKeyDown(EKeys::S);
    const int32 Requested=Live?int32(W||V)-int32(S):0;
    const double Now=GetWorld()->GetTimeSeconds();
    // Landing against a ladder while running shouldn't carry a held W
    // into an unsolicited climb. Wait until the player chooses a direction.
    if(Attached&&!bManualLastFrame&&Climb->IsOnLadder()&&!ClimbAxis&&W)
        bWaitForRungRelease=true;
    bManualLastFrame=Attached;
    if(!Attached||!W||V||S)bWaitForRungRelease=false;
    if(!Attached&&Requested)
    {
        if(!CanAct()||!GetCharacterMovement()->IsMovingOnGround()||Now<NextMountProbe)return;
        NextMountProbe=Now+.12;
        if(!Climb->CanMount(Requested)){ClimbAxis=0;return;}
        // Retry only after the round trip if an authoritative mount failed.
        NextMountProbe=Now+.35;
        ClimbAxis=0;
    }
    const int32 Axis=bWaitForRungRelease?0:Requested;
    if(Axis!=ClimbAxis)
    {
        ClimbAxis=Axis;
        Climb->ServerDrive(Axis);
    }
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
void ATinyCharacter::PawLaunch(FVector Velocity,double HitTime)
{
    if(!HasAuthority())return;
    CatchUntil=0.;
    JumpBuffer=0.f;
    bGliding=false;
    StopJumping();
    LaunchCharacter(Velocity,true,true);
    if(IsLocallyControlled())Tremor(6.f);
    else if(IsPlayerControlled())ClientPawLaunch(Velocity,HitTime);
    ForceNetUpdate();
}

void ATinyCharacter::ClientPawLaunch_Implementation(FVector Velocity,double HitTime)
{
    // Predict the authority's absolute launch on the autonomous pawn only.
    // Never replay an old swipe after a correction, a grab or a respawn.
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(HasAuthority()||!IsLocallyControlled()||!State||State->GetServerWorldTimeSeconds()-HitTime>.32||!CanAct())return;
    JumpBuffer=0.f;
    StopJumping();
    if(!GetCharacterMovement()->IsFalling()||GetVelocity().Size2D()<Velocity.Size2D()*.86)
        LaunchCharacter(Velocity,true,true);
    Tremor(6.f);
}

void ATinyCharacter::ClientVacuumSeat_Implementation(int32 Slot,FVector Position)
{
    if(Slot>=0)
        if(auto* PC=Cast<APlayerController>(GetController());PC&&PC->IsLocalController())
        {
            PC->SetControlRotation(FRotator::ZeroRotator);
            if(PC->PlayerCameraManager)PC->PlayerCameraManager->StartCameraFade(1.f,0.f,.8f,FLinearColor::Black,true);
        }
    if(HasAuthority())return;
    VacuumSlot=Slot;
    auto* Move=GetCharacterMovement();
    Move->StopMovementImmediately();
    SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
    if(Slot!=-2)Move->SetMovementMode(MOVE_Falling);
    else Move->DisableMovement();
}
void ATinyCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    TickSurvival(Dt);
    if(IsLocallyControlled())UpdateClimbInput();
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
    // A torch user can strafe while keeping the lit hand aligned with the
    // view. Let the movement component turn the body, including on server.
    auto* Locomotion=GetCharacterMovement();
    Locomotion->bUseControllerDesiredRotation=Pack&&Pack->bLight&&!Carry&&!bFirstPerson&&!Climb->IsClimbing();
    Locomotion->bOrientRotationToMovement=!bUseControllerRotationYaw&&!Locomotion->bUseControllerDesiredRotation;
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
        const bool FallingOver=(IsDown()||IsStunned())&&!Carrier&&!Pinned;
        if(FallingOver)
        {
            if(TumbleAge==0.f)
                TumbleSide=FVector::DotProduct(GetActorRightVector(),Knockback)<0.?-1.f:1.f;
            TumbleAge+=Dt;
        }
        TumbleWeight=FMath::FInterpConstantTo(TumbleWeight,FallingOver?1.f:0.f,Dt,FallingOver?2.7f:2.f);
        if(TumbleWeight==0.f)TumbleAge=0.f;
        const float Tilt=FMath::SmoothStep(0.f,1.f,TumbleWeight);
        const float Bounce=FMath::Sin(FMath::Min(1.f,TumbleAge/.59f)*UE_PI);
        const float NeutralEye=Pinned?35.f:(bFirstPerson?(bIsCrouched?39.f:68.f):(bGliding?113.f:(bIsCrouched?52.f:69.f)));
        const float Eye=FMath::Lerp(NeutralEye,bFirstPerson?(bIsCrouched?-34.f:-64.f):-28.f,Tilt);
        if(!bFirstPerson)
        {
            const float Radius=bGliding?565.f:(Pinned?610.f:(Climb->IsOnLine()?323.f:388.f));
            Boom->TargetArmLength=FMath::FInterpTo(Boom->TargetArmLength,Radius+Tilt*(63.f+52.f*Bounce),Dt,6.f);
        }
        // Keep input and aim untouched. The first impact throws the eyes up
        // before the head settles on its side. The chase camera stays wide.
        const double BasePitch=FRotator::NormalizeAxis(GetControlRotation().Pitch);
        const double Pitch=bFirstPerson?(38.+32.*Bounce-BasePitch)*Tilt:-4.*Tilt;
        const double Roll=TumbleSide*Tilt*(bFirstPerson?58.+14.*Bounce:8.+9.*Bounce);
        Camera->SetRelativeRotation(FRotator(Pitch,0.,Roll));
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
    const float Intensity=FMath::FRandRange(.72f,.99f)*Weight*(Pack?Pack->StealthFactor():1.f);
    if(!Loose&&P.X< -34600&&P.Z<240&&UKitchenLife::Inside(P))
    {
        TinyAudio::At(this,bLeft?TEXT("KitchenStep1"):TEXT("KitchenStep2"),Intensity*(bIsCrouched?.04f:.12f),1.65f);
        return;
    }
    if(!Loose&&!Soft)
    {
        // sgrowe's floor contacts have a distinct heel strike. Start just
        // before that transient and shorten the decay for a tiny boot.
        TinyAudio::At(this,bLeft?TEXT("HouseStep1"):TEXT("HouseStep2"),
            Intensity*(bIsCrouched?.045f:.14f),bLeft?1.81f:1.87f,.034f);
        return;
    }
    const TCHAR* Clip=Loose?TEXT("Impact"):(bLeft?TEXT("StepRug1"):TEXT("StepRug2"));
    TinyAudio::At(this,Clip,Intensity*(bIsCrouched?.10f:(Loose?.21f:.25f)));
    if(!bIsCrouched&&Weight>.9f&&FMath::FRand()<.17f)
        TinyAudio::At(this,TEXT("HouseCloth"),.065f*Intensity);
}
bool ATinyCharacter::CanJumpInternal_Implementation() const
{
    if(!CanAct()||Casualty||bExhausted||(Carry&&Carry->IsHeavy()))return false;
    const auto* Move=GetCharacterMovement();
    // Keep the small capsule under low furniture. CharacterMovement still
    // simulates the normal jump through saved moves on both peers.
    if(bIsCrouched||Move->bWantsToCrouch)
        return Move->IsMovingOnGround()&&Move->IsJumpAllowed()&&JumpCurrentCount==0;
    return Super::CanJumpInternal_Implementation();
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
        const float Threshold=865.f+(Pack->Has(3)?40.f*Pack->Rank(3):0.f);
        if(!bHostLanding&&Speed>Threshold)Harm(FMath::Min(125.f,(Speed-Threshold)*.077f),GetVelocity()*.18);
    }
    bHostLanding=false;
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
    if(Climb->IsClimbing())return;
    if(Casualty){SetDown();return;}
    if(auto* Danger=ADisasterManager::Find(GetWorld()))
        if(Danger->Intervene(this)||Danger->IsTrapped(this))return;
    if(GetCharacterMovement()->MovementMode==MOVE_None)return;
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(Mode&&Mode->Deposit(this))return;
    if(!Carry&&HelpTeammate())return;
    if(!Carry&&Pack->Interact())return;
    if(!Carry&&UKitchenLife::Inside(GetActorLocation()))
        if(auto* Room=UKitchenLife::Find(GetWorld());Room&&Room->Use(this))return;
    if(Carry&&Carry->IsHeavy()){Drop(false,false);return;}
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
