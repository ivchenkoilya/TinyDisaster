#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "FieldPack.h"
#include "Camera/CameraComponent.h"
#include "ExplorerVisual.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Sound/SoundBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// -TDPlay -TDSurvivorCheck, Development only. Initial conditions are staged;
// the routes themselves use server traces and ordinary movement/gear code.
void ATinyController::CheckSurvival(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(GetNetMode()!=NM_Standalone||!IsLocalController()||TestStep<0)return;
    TimeInGame+=Dt;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero)return;
    auto* Move=Hero->GetCharacterMovement();
    auto* Pack=Hero->Pack.Get();
    const FVector Current=Hero->GetActorLocation();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD survivor FAIL step=%d %s at=%s speed=%s hp=%.1f stamina=%.1f"),
            TestStep,Reason,*Current.ToString(),*Hero->GetVelocity().ToString(),Hero->Health,Hero->Stamina);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>12.f){Fail(TEXT("timeout"));return;}
    auto Advance=[&](){++TestStep;TimeInGame=0;};
    auto Snap=[&](const TCHAR* Label)
    {
        if(Render)FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Label),true,false);
        UE_LOG(LogTemp,Display,TEXT("TD survivor %s step=%d at=%s hp=%.1f stamina=%.1f view=%d"),Label,TestStep,
            *Current.ToString(),Hero->Health,Hero->Stamina,int(Hero->bFirstPerson));
    };
    auto Warp=[&](const FVector& Where,double Yaw,double Pitch)
    {
        Move->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(Where,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(Pitch,Yaw,0));
        Move->SetMovementMode(MOVE_Falling);
    };
    static FVector FirstAnchor,ExpectedHit;
    static float PauseHeight=0.f;
    auto AimForEdge=[&](double Height,double Yaw)
    {
        if(!Hero->bFirstPerson)Hero->ToggleView();
        // Locate an actual point on the exposed fascia from the eye,
        // then let a rendered frame update the camera before firing.
        const FVector Aim=FRotator(0,Yaw,0).Vector();
        const FVector Eye=Hero->GetPawnViewLocation();
        const FCollisionQueryParams Q(SCENE_QUERY_STAT(VerifyHook),true,Hero);
        for(double Offset:{70.,46.,25.,105.,130.,159.,196.})
        {
            FVector P=Eye;
            P.Z=Height-Offset;
            FHitResult Face;
            if(!GetWorld()->LineTraceSingleByChannel(Face,P,P+Aim*760.,ECC_Visibility,Q)||
                Face.bStartPenetrating||FMath::Abs(Face.ImpactNormal.Z)>.4)continue;
            ExpectedHit=Face.ImpactPoint;
            SetControlRotation((ExpectedHit-Eye).Rotation());
            return true;
        }
        return false;
    };
    static bool Aimed=false;
    static int32 HookStage=0;
    auto FireAtEdge=[&](double Top,double Yaw)
    {
        if(!Aimed)
        {
            if(!AimForEdge(Top,Yaw)){Fail(TEXT("no visible fascia"));return false;}
            Aimed=true;
            TimeInGame=0.f;
            return false;
        }
        Aimed=false;
        Hero->Climb->FireHook(0);
        if(!Hero->Climb->IsOnLine()||FVector::Dist(Hero->Climb->AnchorPoint(),ExpectedHit)>18.)
        {Fail(TEXT("crosshair mismatch"));return false;}
        Hero->ToggleView();
        return true;
    };
    if(TestStep==0)
    {
        if(TimeInGame<(Render?3.f:.6f))return;
        for(const TCHAR* Clip:{TEXT("HouseStep1"),TEXT("HouseStep2")})
        {
            auto* PoseSample=TinyAudio::Find(Clip);
            if(!PoseSample||PoseSample->GetDuration()<=.10f){Fail(TEXT("missing hard floor contact"));return;}
        }
        Pack->Restore({1,2,3,4,5,0});
        Warp(FVector(1051,-2750,127),90.,26.);
        Advance();return;
    }
    if(TestStep==1)
    {
        if(TimeInGame<.55f||!Move->IsMovingOnGround())return;
        if(!FireAtEdge(1350.,90.))return;
        if(!Hero->Climb->IsOnLine()||Hero->Stamina>76.f){Fail(TEXT("hook rejected"));return;}
        FirstAnchor=Hero->Climb->AnchorPoint();
        FirstAnchor.Z=1346.;
        Hero->Climb->ServerDrive(1);
        SetControlRotation(FRotator(-12.,147.,0.));
        Advance();return;
    }
    if(TestStep==2)
    {
        if(!Hero->Climb->IsOnLine()){Fail(TEXT("hook interrupted"));return;}
        // Hold and reverse while still on the vertical leg. Check the
        // measured winch speed before pausing for the close-up.
        if(HookStage==0)
        {
            if(Hero->Climb->Progress()<.36f)
            {
                if(TimeInGame>1.1f)Fail(TEXT("slow hook"));
                return;
            }
            Hero->Climb->ServerDrive(0);
            HookStage=1;TimeInGame=0;return;
        }
        if(HookStage==1)
        {
            if(TimeInGame<.12f)return;
            PauseHeight=Current.Z;
            Snap(TEXT("GrappleClose.png"));
            HookStage=2;TimeInGame=0;return;
        }
        if(HookStage==2)
        {
            if(TimeInGame<.33f)return;
            if(FMath::Abs(Current.Z-PauseHeight)>3.){Fail(TEXT("hook idle motion"));return;}
            Hero->Climb->ServerDrive(-1);
            HookStage=3;TimeInGame=0;return;
        }
        if(HookStage==3)
        {
            if(TimeInGame<.18f)return;
            if(Current.Z>PauseHeight-40.){Fail(TEXT("hook reverse"));return;}
            Hero->Climb->ServerDrive(1);
            HookStage=4;TimeInGame=0;return;
        }
        if(Hero->Climb->Progress()<.66f)return;
        Snap(TEXT("Grapple.png"));Advance();return;
    }
    if(TestStep==3)
    {
        if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
        if(FMath::Abs(Current.Z-1442.)>15.){Fail(TEXT("wrong surface"));return;}
        if(!Hero->bFirstPerson)
        {
            Hero->ToggleView();
            SetControlRotation(FRotator(-56.,-90.,0.));
            TimeInGame=0;
            return;
        }
        if(TimeInGame<.35f)return;
        Pack->ServerUse(4,5);
        Hero->Climb->ServerDrive(-1);
        if(!Hero->Climb->IsOnLine()){Fail(TEXT("rappel rejected"));return;}
        Advance();return;
    }
    if(TestStep==4)
    {
        if(TimeInGame<1.65f)return;
        if(!Hero->Climb->IsOnLine()||!Hero->bFirstPerson){Fail(TEXT("rappel interrupted"));return;}
        Snap(TEXT("Rappel.png"));Advance();return;
    }
    if(TestStep==5)
    {
        if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
        if(FMath::Abs(Current.Z-124.)>15.||Hero->Health<100.f){Fail(TEXT("rappel landing"));return;}
        Hero->ToggleView();
        Warp(FVector(1051,-3350,1442),-162.,-12.);
        Move->Velocity=FRotator(0,-162.,0).Vector()*230.;
        Advance();return;
    }
    if(TestStep==6)
    {
        if(TimeInGame<.35f)return;
        Pack->Condition[2]=1;
        Pack->ServerUse(2,3);
        if(!Hero->bGliding||Pack->HealthAt(2)!=0||!Hero->CanDeployGlider()){Fail(TEXT("canopy rejected"));return;}
        Advance();return;
    }
    if(TestStep==7)
    {
        if(TimeInGame<1.05f)return;
        if(!Hero->bGliding||Hero->GetVelocity().Z< -315.){Fail(TEXT("canopy speed"));return;}
        Snap(TEXT("Glide.png"));
        Advance();return;
    }
    if(TestStep==8)
    {
        // Capture a true side view through the same orbit as Alt. A render
        // hitch after Glide.png must not skip the request on the next frame.
        if(!Hero->bOrbit)
        {
            Hero->StartOrbit();
            if(!Hero->bOrbit){Fail(TEXT("orbit rejected"));return;}
            Hero->OrbitAngles=FRotator(-6.,-76.,0.);
            TimeInGame=0.f;
            return;
        }
        if(TimeInGame<.45f)return;
        if(FMath::Abs(FRotator::NormalizeAxis(Hero->GetBaseAimRotation().Yaw+162.))>2.)
        {Fail(TEXT("orbit changed aim"));return;}
        if(TimeInGame-Dt<.45f){Snap(TEXT("GlideSide.png"));return;}
        if(TimeInGame<.65f)return;
        Hero->EndOrbit();
        Hero->ToggleView();
        Advance();return;
    }
    if(TestStep==9)
    {
        if(TimeInGame<.6f)return;
        if(!Hero->bGliding||!Hero->bFirstPerson){Fail(TEXT("canopy view"));return;}
        Snap(TEXT("GlideEyes.png"));Advance();return;
    }
    if(TestStep==10)
    {
        if(!Move->IsMovingOnGround())return;
        if(Hero->bGliding||Hero->Health<100.f){Fail(TEXT("canopy landing"));return;}
        Hero->ToggleView();
        Warp(FVector(-5256,1200,1442),15.,-18.);
        Advance();return;
    }
    if(TestStep==11)
    {
        if(!Move->IsMovingOnGround())return;
        if(!Hero->IsStunned()||Hero->IsDown()||Hero->Health>65.f){Fail(TEXT("fall damage"));return;}
        Advance();return;
    }
    if(TestStep==12)
    {
        if(TimeInGame<1.f)return;
        const auto* Skin=Hero->FindComponentByClass<UPoseableMeshComponent>();
        if(!Skin||Skin->GetRelativeLocation().Z> -112.){Fail(TEXT("fall pose"));return;}
        Snap(TEXT("Tumble.png"));Advance();return;
    }
    if(TestStep==13)
    {
        if(Hero->IsStunned())return;
        Pack->ServerUse(3,4);
        if(Hero->Health<99.f||Pack->Has(4)){Fail(TEXT("kit"));return;}
        Warp(FVector(-5256,1200,3000),0.,-8.);
        Advance();return;
    }
    if(TestStep==14)
    {
        if(!Move->IsMovingOnGround())return;
        if(!Hero->IsDown()||Hero->Health>0.f){Fail(TEXT("unconscious"));return;}
        Hero->Replay();
        if(!Hero->IsDown()){Fail(TEXT("early respawn"));return;}
        Advance();return;
    }
    if(TestStep==15)
    {
        if(TimeInGame>.8f&&TimeInGame<2.35f)
        {
            if(!Hero->bFirstPerson)Hero->ToggleView();
            if(TimeInGame>1.5f&&TimeInGame-Dt<=1.5f)
            {
                if(FMath::Abs(Hero->Camera->GetRelativeRotation().Roll)<35.){Fail(TEXT("fall camera"));return;}
                Snap(TEXT("TumbleEyes.png"));
            }
            return;
        }
        if(Hero->bFirstPerson)Hero->ToggleView();
        if(TimeInGame<3.15f)return;
        Snap(TEXT("Down.png"));
        Advance();return;
    }
    if(TestStep==16)
    {
        if(TimeInGame<.35f)return;
        if(TimeInGame-Dt<.35f)
        {
            Hero->Replay();
            if(!Hero->IsDead()||!Hero->IsDown()){Fail(TEXT("death state"));return;}
        }
        if(TimeInGame>=1.f&&TimeInGame-Dt<1.f)Snap(TEXT("Death.png"));
        if(TimeInGame<3.65f)return;
        if(!ATinyState::AtBase(Current)||Hero->IsDown()||Hero->Health<100.f||Pack->Has(4)){Fail(TEXT("respawn"));return;}
        Advance();return;
    }
    struct FSite{FVector At;double Top;const TCHAR* File;};
    const FSite Sites[]={
        {FVector(-27720,-5770,94),1638.,TEXT("EntryBench.png")},
        {FVector(-14570,-4110,94),1983.,TEXT("SideTable.png")}
    };
    if(TestStep<17+3*int32(UE_ARRAY_COUNT(Sites)))
    {
        const auto& Site=Sites[(TestStep-17)/3];
        switch((TestStep-17)%3)
        {
        case 0:Warp(Site.At,-90.,15.);break;
        case 1:
            if(TimeInGame<.4f||!Move->IsMovingOnGround())return;
            if(!FireAtEdge(Site.Top,-90.))return;
            Hero->Climb->ServerDrive(1);
            if(!Hero->Climb->IsOnLine()){Fail(Site.File);return;}
            SetControlRotation(FRotator(-9.,30.,0.));
            break;
        case 2:
            if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
            if(FMath::Abs(Current.Z-Site.Top-92.)>50.){Fail(Site.File);return;}
            Snap(Site.File);break;
        }
        Advance();return;
    }
    constexpr int32 RescueStep=17+3*int32(UE_ARRAY_COUNT(Sites));
    static TWeakObjectPtr<ATinyCharacter> Companion;
    if(TestStep==RescueStep)
    {
        // Lower and upper positions on the two books used by TDChaos.
        Warp({-8640,3400,298},-90.,-42.);
        auto* Partner=GetWorld()->SpawnActor<ATinyCharacter>(FVector(-8640,3153,94),FRotator(0,90,0));
        if(!Partner){Fail(TEXT("companion spawn"));return;}
        Partner->Seat=1;
        Partner->GetCharacterMovement()->bRunPhysicsWithNoController=true;
        Partner->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Companion=Partner;
        Advance();return;
    }
    if(TestStep==RescueStep+1)
    {
        if(TimeInGame<.5f||!Move->IsMovingOnGround())return;
        if(!Companion.IsValid()||Hero->RescueTarget()!=Companion.Get()){Fail(TEXT("pull targeting"));return;}
        Hero->Interact();
        if(!Companion->Climb->IsClimbing()){Fail(TEXT("pull rejected"));return;}
        Advance();return;
    }
    if(TestStep==RescueStep+2)
    {
        if(TimeInGame<.52f)return;
        Snap(TEXT("Assist.png"));
        Advance();return;
    }
    if(TestStep==RescueStep+3)
    {
        if(TimeInGame<1.f)return;
        if(!Companion.IsValid()||Companion->Climb->IsClimbing()||
           FMath::Abs(Companion->GetActorLocation().Z-Current.Z)>25.){Fail(TEXT("pull landing"));return;}
        Companion->Destroy();
        Warp({-5256,1200,96},0.,-9.);
        Advance();return;
    }
    if(TestStep==RescueStep+4)
    {
        if(TimeInGame<.45f||!Move->IsMovingOnGround())return;
        FLooseItem Prop;
        Prop.Model=TEXT("Battery");
        Prop.Mass=9.5f;
        Prop.Center=Current+FVector(285,0,25);
        auto* Projectile=GetWorld()->SpawnActor<ATinyItem>(Prop.Center,FRotator(0,90,0));
        if(!Projectile){Fail(TEXT("battery spawn"));return;}
        Projectile->Setup(Prop);
        Projectile->Body->SetPhysicsLinearVelocity(FVector(-1320,0,0));
        Advance();return;
    }
    if(TestStep==RescueStep+5)
    {
        if(TimeInGame<.65f)return;
        if(Hero->Health>=100.f||!Hero->IsStunned()){Fail(TEXT("battery impact"));return;}
        Snap(TEXT("Impact.png"));
        Advance();return;
    }
    if(TestStep==RescueStep+6)
    {
        if(Hero->IsStunned())return;
        // Use the measured coffee-table edge. The jump interception itself
        // must solve its own wall contact, walkable top and capsule sweeps.
        Warp(FirstAnchor-FVector(0,46,69),90.,8.);
        if(!Hero->Climb->TryCatch()||!Hero->Climb->IsHanging()){Fail(TEXT("ledge catch"));return;}
        SetControlRotation(FRotator(-9.,145.,0.));
        Advance();return;
    }
    if(TestStep==RescueStep+7)
    {
        if(TimeInGame<.6f)return;
        if(!Hero->Climb->IsHanging()){Fail(TEXT("hold lost"));return;}
        Hero->ServerAction();
        if(!Hero->Climb->IsHanging()){Fail(TEXT("interaction pulled hero up"));return;}
        Snap(TEXT("Hang.png"));
        Advance();return;
    }
    if(TestStep==RescueStep+8)
    {
        Hero->DoJump();
        if(!Hero->Climb->IsMantling()){Fail(TEXT("pull up"));return;}
        Advance();return;
    }
    if(TestStep==RescueStep+9)
    {
        if(TimeInGame>=.19f&&TimeInGame-Dt<.19f)Snap(TEXT("PullUp.png"));
        if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
        if(FMath::Abs(Current.Z-1442.)>15.){Fail(TEXT("ledge landing"));return;}
        Warp({-1047.6,-1710,126.4},0.,15.);
        Advance();return;
    }
    if(TestStep==RescueStep+10)
    {
        if(!Move->IsMovingOnGround()||TimeInGame<.35f)return;
        Hero->DoJump();
        Advance();return;
    }
    if(TestStep==RescueStep+11)
    {
        if(TimeInGame>=.35f&&TimeInGame-Dt<.35f)PauseHeight=Current.Z;
        if(TimeInGame>=.48f&&TimeInGame-Dt<.48f)Snap(TEXT("RungGrip.png"));
        if(TimeInGame<.87f)return;
        if(FMath::Abs(Current.Z-PauseHeight)>3.){Fail(TEXT("ladder drift"));return;}
        if(!Hero->Climb->IsOnLadder()){Fail(TEXT("ladder jump"));return;}
        // One palm must be planted on a real lashing station from kit.py.
        const int32 Arm=Hero->Climb->ReleaseWeight(0)<.01f?0:1;
        const FVector Palm=Hero->Climb->Handhold(Arm);
        const double Pitch=.366*3600./22.;
        const double Level=(Current.Z+Palm.Z-32.4-2.41-3.8)/Pitch-.62;
        if(Hero->Climb->ReleaseWeight(Arm)>.01f||FMath::Abs(Level-FMath::RoundToDouble(Level))>.02)
        {Fail(TEXT("floating ladder grip"));return;}
        SetControlRotation(FRotator(-9.,56.,0.));
        Hero->DoJump();
        Advance();return;
    }
    if(TestStep==RescueStep+12)
    {
        if(TimeInGame<.23f)return;
        if(!Move->IsFalling()||Hero->Climb->IsClimbing()||Hero->GetVelocity().X>=0.){Fail(TEXT("detach"));return;}
        Snap(TEXT("JumpOff.png"));
        Advance();return;
    }
    if(TestStep==RescueStep+13)
    {
        if(!Move->IsMovingOnGround())return;
        Hero->Duck();
        Advance();return;
    }
    if(TestStep==RescueStep+14)
    {
        if(TimeInGame<.31f)return;
        if(!Hero->bIsCrouched){Fail(TEXT("crouch"));return;}
        Hero->DoJump();
        Advance();return;
    }
    if(TestStep==RescueStep+15)
    {
        if(TimeInGame<.18f)return;
        if(!Move->IsFalling()||Hero->GetVelocity().Z<100.){Fail(TEXT("crouch jump"));return;}
        Hero->Stand();
        Advance();return;
    }
    if(TestStep==RescueStep+16)
    {
        if(!Move->IsMovingOnGround())return;
        Hero->ApplyLook(125.f,51.f);
        const FRotator Before=GetControlRotation();
        Hero->ApplyLook(125.f,51.f);
        const FRotator Regular=GetControlRotation()-Before;
        Hero->StartOrbit();
        const FRotator Orbit=Hero->OrbitAngles;
        Hero->ApplyLook(125.f,51.f);
        if(!Regular.Equals(Hero->OrbitAngles-Orbit,.01)){Fail(TEXT("orbit scales"));return;}
        Hero->EndOrbit();
        UE_LOG(LogTemp,Display,TEXT("TD survivor manual hold reverse crouch jump matched orbit PASS"));
        Warp({1051,-1860,128},0.,87.);
        Hero->ToggleView();
        Advance();return;
    }
    if(TestStep==RescueStep+17)
    {
        if(TimeInGame<.5f||!Move->IsMovingOnGround())return;
        Hero->Climb->FireHook(0);
        const FVector Hook=Hero->Climb->AnchorPoint();
        if(!Hero->Climb->IsOnLine()||Hook.Z<1040.||Hook.Z>1220.){Fail(TEXT("table underside anchor"));return;}
        Hero->Climb->ServerDrive(1);
        Advance();return;
    }
    if(TestStep==RescueStep+18)
    {
        if(TimeInGame<1.3f)return;
        if(!Hero->Climb->IsOnLine()||Current.Z<360.){Fail(TEXT("overhead winch"));return;}
        Hero->Climb->ServerDrive(-1);
        Advance();return;
    }
    if(TestStep==RescueStep+19)
    {
        if(Hero->Climb->IsClimbing()||!Move->IsMovingOnGround())return;
        if(FMath::Abs(Current.Z-124.)>15.){Fail(TEXT("return to floor"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD survivor underside hold and descent PASS"));
        if(Hero->bFirstPerson)Hero->ToggleView();
        Hero->Stamina=100.f;
        Warp({-5256,1200,96},180.,-9.);
        Advance();return;
    }
    static TWeakObjectPtr<AActor> Barrier;
    static FVector StopAt;
    if(TestStep==RescueStep+20)
    {
        if(TimeInGame<.68f||!Move->IsMovingOnGround())return;
        FVector Lens;
        FRotator Heading;
        GetPlayerViewPoint(Lens,Heading);
        FHitResult Floor;
        const FCollisionQueryParams Q(SCENE_QUERY_STAT(ThirdPersonCheck),true,Hero);
        if(!GetWorld()->LineTraceSingleByChannel(Floor,Lens,Lens+Heading.Vector()*3000.,ECC_Visibility,Q)
            ||FVector::Dist2D(Current,Floor.ImpactPoint)<475.)
        {Fail(TEXT("no visible floor"));return;}
        Hero->Climb->FireHook(0);
        if(!Hero->Climb->IsOnLine()||FVector::Dist(Hero->Climb->AnchorPoint(),Floor.ImpactPoint)>1.)
        {Fail(TEXT("third person dot mismatch"));return;}
        // A thin solid obstacle entering the path after the shot must
        // stop the capsule even when one frame covers its full thickness.
        Barrier=GetWorld()->SpawnActor<AActor>();
        if(!Barrier.IsValid()){Fail(TEXT("barrier spawn"));return;}
        auto* Box=NewObject<UBoxComponent>(Barrier.Get());
        Box->InitBoxExtent({3.,450.,300.});
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Barrier->SetRootComponent(Box);
        Box->RegisterComponent();
        StopAt=(Current+Floor.ImpactPoint)*.5;
        Barrier->SetActorLocation(StopAt);
        Hero->Climb->ServerDrive(1);
        Advance();return;
    }
    if(TestStep==RescueStep+21)
    {
        if(Hero->Climb->IsOnLine())return;
        if(Current.X<StopAt.X+30.){Fail(TEXT("crossed closed obstacle"));return;}
        if(Barrier.IsValid())Barrier->Destroy();
        UE_LOG(LogTemp,Display,TEXT("TD survivor third-person aim and obstacle PASS"));
    }
    UE_LOG(LogTemp,Display,TEXT("TD survivor PASS hook rappel canopy fall pose kit respawn bench lamp-table pull impact death ledge ladder jump-off"));
    TestStep=-1;
    FPlatformMisc::RequestExit(false);
#endif
}
