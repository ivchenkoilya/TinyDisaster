#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyController.h"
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
    PrimaryActorTick.bCanEverTick=true;
    GetCapsuleComponent()->InitCapsuleSize(34,90);
    auto* Move=GetCharacterMovement();
    Move->GetNavAgentPropertiesRef().bCanCrouch=true;
    Move->SetCrouchedHalfHeight(57);
    Move->MaxWalkSpeed=420;
    Move->MaxWalkSpeedCrouched=215;
    Move->BrakingDecelerationWalking=1800;
    Move->MaxStepHeight=42;
    Move->JumpZVelocity=490;
    Move->AirControl=.36f;
    Move->Mass=62;
    Move->PushForceFactor=1600;
    Move->InitialPushForceFactor=85;
    Move->bOrientRotationToMovement=true;
    Move->RotationRate=FRotator(0,580,0);
    bUseControllerRotationYaw=false;
    Explorer=CreateDefaultSubobject<UExplorerVisual>(TEXT("Explorer"));
    Explorer->SetupAttachment(RootComponent);
    Boom=CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
    Boom->SetupAttachment(RootComponent);
    Boom->bUsePawnControlRotation=true;
    Boom->TargetArmLength=398;
    Boom->TargetOffset=FVector(0,0,69);
    Boom->SocketOffset=FVector(0,36,6);
    Boom->ProbeSize=10;
    Boom->bEnableCameraLag=true;
    Boom->CameraLagSpeed=19;
    Boom->CameraLagMaxDistance=30;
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
    if(HasAuthority() && Reason==EEndPlayReason::Destroyed)Drop(false);
    Super::EndPlay(Reason);
}
void ATinyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATinyCharacter,Seat);
    DOREPLIFETIME(ATinyCharacter,Carry);
}
bool ATinyCharacter::Playing() const
{
    const ATinyController* C=Cast<ATinyController>(Controller);
    return C && C->Screen==0;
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
    Key(EKeys::V,&ATinyCharacter::ToggleView);
    Key(EKeys::E,&ATinyCharacter::Interact);
    Key(EKeys::G,&ATinyCharacter::Release,&ATinyCharacter::Release);
    Sub->AddMappingContext(Keys,0);
}
void ATinyCharacter::Forward(const FInputActionValue& V)
{
    if(Playing())AddMovementInput(FRotator(0,GetControlRotation().Yaw,0).Vector(),V.Get<float>());
}
void ATinyCharacter::Strafe(const FInputActionValue& V)
{
    if(Playing())AddMovementInput(FRotator(0,GetControlRotation().Yaw+90,0).Vector(),V.Get<float>());
}
void ATinyCharacter::Turn(const FInputActionValue& V){if(Playing())AddControllerYawInput(.125f*V.Get<float>());}
void ATinyCharacter::Look(const FInputActionValue& V){if(Playing())AddControllerPitchInput(.125f*V.Get<float>());}
void ATinyCharacter::DoJump(){if(Playing())Jump();}
void ATinyCharacter::Duck(){if(Playing())Crouch();}
void ATinyCharacter::Stand(){UnCrouch();}
void ATinyCharacter::StartRunning(){if(Playing()) Sprint(true);}
void ATinyCharacter::StopRunning(){Sprint(false);}
void ATinyCharacter::Sprint(bool bActive)
{
    GetCharacterMovement()->MaxWalkSpeed=bActive?740:420;
    if(!HasAuthority())ServerSprint(bActive);
}
void ATinyCharacter::ServerSprint_Implementation(bool bActive){Sprint(bActive);}
void ATinyCharacter::ToggleView()
{
    if(!Playing())return;
    bFirstPerson=!bFirstPerson;
    Boom->TargetArmLength=bFirstPerson?0:398;
    Boom->SocketOffset=bFirstPerson?FVector::ZeroVector:FVector(0,36,6);
    Boom->bEnableCameraLag=!bFirstPerson;
    Explorer->SetFirstPerson(bFirstPerson);
    bUseControllerRotationYaw=bFirstPerson;
    GetCharacterMovement()->bOrientRotationToMovement=!bFirstPerson;
}
void ATinyCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    if(LastSeat!=Seat){LastSeat=Seat; Explorer->SetStyle(Seat);}
    if(bLastCarry!=(Carry!=nullptr)){bLastCarry=!!Carry; Explorer->SetCarrying(bLastCarry);}
    if(Carry && HasAuthority()) Carry->Follow();
    if(IsLocallyControlled())
    {
        if(bPressed)HeldTime+=Dt;
        const float Eye=bFirstPerson?(bIsCrouched?39:68):(bIsCrouched?52:69);
        Boom->TargetOffset.Z=FMath::FInterpTo(Boom->TargetOffset.Z,double(Eye),Dt,16.);
        if(auto* PC=Cast<ATinyController>(Controller))
            Camera->SetFieldOfView(bFirstPerson?PC->FOV:86);
    }
    if(GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Size2D()>20)
    {
        StepDistance+=Dt*GetVelocity().Size2D();
        if(StepDistance>(bIsCrouched?95:145))
        {
            StepDistance=0;
            bAltStep=!bAltStep;
            const FVector P=GetActorLocation();
            const bool Rug=P.X>-2916 && P.X<3888 && P.Y>-4068 && P.Y<3744;
            TinyAudio::At(this,Rug?(bAltStep?TEXT("StepRug1"):TEXT("StepRug2")):
                (bAltStep?TEXT("StepWood1"):TEXT("StepWood2")),bIsCrouched?.19f:(Rug?.42f:.58f));
        }
    }
}
void ATinyCharacter::OnJumped_Implementation(){Super::OnJumped_Implementation();TinyAudio::At(this,TEXT("Jump"),.31f);}
void ATinyCharacter::Landed(const FHitResult& Hit){Super::Landed(Hit);TinyAudio::At(this,TEXT("Land"),.6f);}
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
    if(!Playing())return;
    if(Carry)ServerRelease(false);
    else if(auto* Item=Target())ServerUse(Item);
}
void ATinyCharacter::ServerUse_Implementation(ATinyItem* Item)
{
    if(!IsValid(Item)||Carry||Item->Holder||GetWorld()->GetTimeSeconds()<NextUse||Target()!=Item)return;
    if(GetCharacterMovement()->MovementMode==MOVE_None)return;
    NextUse=GetWorld()->GetTimeSeconds()+.15;
    Carry=Item;
    Item->SetGrip(this);
    UE_LOG(LogTemp,Display,TEXT("TD pickup slot=%u item=%s"),Seat,*Item->Model);
}
void ATinyCharacter::Release()
{
    if(!bPressed){bPressed=Playing() && Carry; HeldTime=0;return;}
    bPressed=false;
    if(Playing())ServerRelease(HeldTime>.24f);
}
void ATinyCharacter::ServerRelease_Implementation(bool bThrow){Drop(bThrow);}
void ATinyCharacter::Drop(bool bThrow)
{
    if(IsValid(Carry) && Carry->Holder==this)
    {
        Carry->SetGrip(nullptr,bThrow);
        UE_LOG(LogTemp,Display,TEXT("TD release slot=%u item=%s throw=%d"),Seat,*Carry->Model,bThrow);
    }
    Carry=nullptr;
    bPressed=false;
}
