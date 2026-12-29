#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "FieldPack.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

// Development fixture. Only the listen host stages positions and shortens event timers.
// All four processes sample the cat's follow-through, the resident's grip and their own profile.
void ATinyController::CheckHouse(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(TestStep<0)return;
    auto* Local=Cast<ATinyCharacter>(GetPawn());
    auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* D=ADisasterManager::Find(GetWorld());
    if(!Local||!State||!D||!Profile)return;
    auto* Life=D->Life.Get();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    const double T=Life->Now();
    int32 Count=1;
    FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Count);
    TimeInGame+=Dt;Duration+=Dt;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD house FAIL step=%d seat=%d seen=%d mission=%d mask=%d t=%.2f reason=%s"),
            TestStep,Local->Seat,Samples,State->Mission,State->DeliveredMask,TimeInGame,Why);
        TestStep=-1;FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>91.f){Fail(TEXT("timeout"));return;}
    ATinyCharacter* Team[4]={};
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)if(It->Seat<4)Team[It->Seat]=*It;
    if(Count<1||Count>4){Fail(TEXT("invalid count"));return;}
    if(Life->Present())Samples|=1;
    if(Life->Cat.Pose==4)Samples|=2;
    static bool SawSwipe=false;
    if(Life->Cat.Pose==7)
    {
        if(Life->Pinned){Fail(TEXT("cat pinned a player"));return;}
        SawSwipe=true;
    }
    if(Life->InHand())
    {
        Samples|=4;
        if(Count>1&&Local->Seat==1&&T-Life->OwnerTrip.Start>1.7&&Life->Help(Local))Local->Interact();
    }
    if(Life->Active(EHouseEvent::Alert))Samples|=8;
    if(Life->Active(EHouseEvent::Falling))Samples|=16;
    if(Life->Window(7))Samples|=32;
    if(Life->Window(8))Samples|=64;
    if(Life->Window(9))Samples|=128;
    static double Done=0.;
    if(Profile->Completed>=5)
    {
        if(Done==0.)Done=T;
        if(T-Done<(Mode?3.:1.35))return;
        if(!SawSwipe){Fail(TEXT("missing replicated paw follow-through"));return;}
        if(State->DeliveredMask!=7||Samples!=255||Profile->Completed!=5||Profile->Crumbs!=600||
            Profile->Experience!=1250||Profile->Scrap!=30||bSaveError||Life->Pinned)
        {Fail(TEXT("final replication or rewards"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD house PASS seat=%d players=%d seen=255 rewards=5 seconds=%.1f"),Local->Seat,Count,TimeInGame);
        TestStep=-1;FPlatformMisc::RequestExit(false);
        return;
    }
    if(!Mode)return;
    for(int I=0;I<Count;++I)if(!Team[I])return;
    // Exercise the autonomous client launch as well as host movement in solo.
    const bool ClientSwipe=Count>1&&State->Mission==5&&(TestStep<7||TestStep==41||TestStep==45);
    auto* H=Team[ClientSwipe?1:0];
    auto Next=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("TD house step=%d mission=%d mask=%d seen=%d hp=%.0f"),TestStep,State->Mission,State->DeliveredMask,Samples,H->Health);
        ++TestStep;Duration=0;
    };
    const bool Reel=Count==1&&FParse::Param(FCommandLine::Get(),TEXT("TDPawReel"))&&!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    auto Shot=[&](const TCHAR* File)
    {
        if(!Reel&&!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),File),true,false);
    };
    auto Warp=[&](ATinyCharacter* Hero,FVector P,FRotator Aim)
    {
        auto* Move=Hero->GetCharacterMovement();
        Move->StopMovementImmediately();Move->ClearAccumulatedForces();
        Hero->SetActorLocationAndRotation(P,FRotator(0,Aim.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        if(auto* PC=Cast<APlayerController>(Hero->GetController()))
        {
            PC->SetControlRotation(Aim);
            if(!PC->IsLocalController())PC->ClientSetLocation(P,Aim);
        }
        Hero->ForceNetUpdate();
    };
    auto Stand=[&](FVector Point,uint8 Pose,float Yaw)
    {
        auto& V=Life->OwnerTrip;
        V.From=V.To=Point;V.Start=T;V.Seconds=4;V.Pose=Pose;V.Yaw=Yaw;
        Life->Sync();
    };
    auto Begin=[&](uint8 Route)
    {
        State->Mission=Route;
        Mode->StartExpedition();
        Life->ResetRound(State,T);
        Life->NextEvent=T+120;
    };
    const FVector Bin(-2102,-5420,112);
    const FVector Place(-5520,1160,110);
    auto Grab=[&]()
    {
        int N=0;
        ATinyItem* Cargo=nullptr;
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart){Cargo=*It;++N;}
        if(N!=1||!Cargo||Cargo->Holder||H->Carry||!Cargo->SetGrip(H))return false;
        H->Carry=Cargo;H->ForceNetUpdate();
        return true;
    };
    static FVector Prior=FVector::ZeroVector;
    static bool SawPaw=false,SawChase=false,SawReach=false;
    static float BeforeGrab=0.f;
    static double ContactDue=0.,ImpactAt=0.;
    static float ExpectedHealth=0.f;
    static FVector Away=FVector::ZeroVector;
    // Optional fixed-step side view of the real chase and impact for visual QA.
    if(Reel&&(TestStep==44||TestStep==4||TestStep==5||TestStep==6||TestStep==45||TestStep==46||TestStep==47))
    {
        static int32 Index=0;
        static TWeakObjectPtr<ACameraActor> PawCamera;
        if(!PawCamera.IsValid())
        {
            PawCamera=GetWorld()->SpawnActor<ACameraActor>();
            PawCamera->GetCameraComponent()->SetFieldOfView(62.f);
            PawCamera->GetCameraComponent()->bConstrainAspectRatio=false;
            SetViewTarget(PawCamera.Get());
        }
        const double Travel=FMath::Clamp((Place.X-H->GetActorLocation().X)/850.,0.,1.);
        const FVector Eye(-6550.-480.*Travel,-876.+175.*Travel,447.);
        const FVector Focus(-5110.-711.*Travel,1160.+273.*Travel,447.);
        PawCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        const FString Name=FString::Printf(TEXT("Swipe%04d.png"),Index++);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),TEXT("PawReel"),Name),false,false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("TDRoutine")))
    {
        // Real Windstorm itinerary. No forced poses, shortened timers or scripted footsteps.
        if(TimeInGame<.8||!State->Round)return;
        if(TestStep==0)
        {
            for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart)It->Destroy();
            State->Round=0;State->Mission=8;Mode->StartExpedition();
            Life->ResetRound(State,T);
            Warp(H,{-21130,-345,110},{19,166,0});
            Next();return;
        }
        if(Life->DoorUntil>T&&Life->OwnerTrip.Pose==14&&Life->OwnerTrip.Point(T).X<-34130.)Samples|=256;
        if(Life->Cat.Pose==1)Samples|=512;
        if(TestStep==1&&Life->Present()&&Life->OwnerTrip.Point(T).X>-29700.)
        {
            Shot(TEXT("Door.png"));

            Next();return;
        }
        if(TestStep==2&&Life->StepGrace.FindRef(H)>T)
        {
            UE_LOG(LogTemp,Display,TEXT("TD routine footstep hp=%.1f"),H->Health);
            Next();return;
        }
        if(TestStep==3&&Duration>1.2)
        {
            Warp(H,{-9600,310,115},{24,-37,0});
            Next();return;
        }
        if(TestStep==4&&Life->Moved==7)
        {
            Shot(TEXT("Moving.png"));
            Next();return;
        }
        if(TestStep==5&&!Life->Present())
        {
            if(Life->LastRoutine!=5||(Samples&833)!=833||H->Health>=100.f||!Life->Visits.IsEmpty())
            {Fail(TEXT("incomplete owner cycle"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD routine PASS door steps wind furniture=7 cat exit hp=%.1f t=%.2f"),H->Health,TimeInGame);
            TestStep=-1;FPlatformMisc::RequestExit(false);
        }
        return;
    }
    switch(TestStep)
    {
    case 0:
        if(Duration<2.f||!State->Round)return;
        if(State->bLobby)Mode->Launch();
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)if(It->MissionPart)It->Destroy();
        State->Round=0;
        Begin(5);
        Next();break;
    case 1:
        if(Duration<.75f)return;
        Warp(H,Place,{10,0,0});
        if(Count>1)Warp(Team[0],Bin,{0,60,0});
        Life->Cat.From=Life->Cat.To=FVector(-3490,1160,0);
        Life->SetCat(4,Life->Cat.To,4.f,180.f);
        Life->Announce(EHouseEvent::Alert,.25f,14.f);
        Next();break;
    case 2:
        if(Duration<2.25f)return;
        Shot(TEXT("Bengal.png"));
        Life->Hear({-4200,2510,60},true);
        Life->Animal(T);
        if(Life->Cat.Pose!=8||Life->Prey.IsValid()){Fail(TEXT("decoy ignored"));return;}
        Next();break;
    case 3:
        if(Duration<1.4f)return;
        // Only set starting positions. Let the actual server tick wake,
        // perceive, chase and attack after the decoy grace period expires.
        Life->Cat.From=Life->Cat.To=FVector(-4000,1160,0);
        Life->SetCat(2,Life->Cat.To,14.f,180);
        Life->Alert=FHomeAlert();
        Life->bForced=false;
        for(auto& Entry:Life->Attention)Entry.Animal=0.f;
        for(auto& Pair:Life->Suspicion)Pair&=0xff00;
        Life->CatFocus.Reset();
        TestStep=41;Duration=0;break;
    case 41:
        if(Duration>9.f){Fail(TEXT("sleeping cat awareness timeout"));return;}
        if(Life->Threat(H,true)!=1)return;
        if(Life->Awareness(H,true)<.99f||Life->Prey.Get()!=H){Fail(TEXT("cat detection"));return;}
        if(Count==1)
        {
            Warp(H,Bin,{0,90,0});
            TestStep=42;Duration=0;break;
        }
        TestStep=3;
        Next();break;
    case 42:
        if(Duration<1.25f)return;
        if(!Life->Sheltered(H->GetActorLocation())||Life->Threat(H,true)!=3||
           Life->Pinned||Life->Awareness(H,true)>.91f||FVector::Dist2D(Place,Life->LastAnimalSight)>100.)
        {Fail(TEXT("cat tracked a concealed explorer through cover"));return;}
        Shot(TEXT("Search.png"));
        TestStep=43;Duration=0;break;
    case 43:
        if(Duration<.26f)return;
        Warp(H,Place,{10,0,0});
        TestStep=44;Duration=0;break;
    case 44:
        if(Duration>1.4f){Fail(TEXT("cat failed to reacquire target"));return;}
        if(Life->Threat(H,true)!=1&&Life->Threat(H,true)!=2)return;
        UE_LOG(LogTemp,Display,TEXT("TD hide PASS pursuit, last sight search, reacquisition"));
        TestStep=3;
        Next();break;
    case 4:
        if(Life->Pinned){Fail(TEXT("grip during swat"));return;}
        if(Life->Threat(H,true)==2&&Life->Cat.Pose==6)
        {
            if(ContactDue==0.)
            {
                ContactDue=Life->Cat.Start+.76*Life->Cat.Seconds;
                ExpectedHealth=H->Health-9.f*(1.f-.09f*H->Pack->Rank(5));
                Prior=H->GetActorLocation();
                Away=(Prior-Life->Cat.Point(T)).GetSafeNormal2D();
            }
            if(!SawPaw&&Life->Cat.Alpha(T)>=.40f)
            {
                Shot(TEXT("PawStrike.png"));
                SawPaw=true;
            }
        }
        if(Duration>5.){Fail(TEXT("paw missed"));return;}
        if(Life->Cat.Pose!=7)return;
        ImpactAt=Life->Cat.Start;
        if(!SawPaw||ImpactAt+.001<ContactDue||!FMath::IsNearlyEqual(Life->Cat.Seconds,.50f,.01f))
        {Fail(TEXT("mistimed paw strike"));return;}
        if(!FMath::IsNearlyEqual(H->Health,ExpectedHealth,.1f)||FMath::Abs(Life->NextSwat-ImpactAt-2.)>.05)
        {Fail(TEXT("wrong paw damage or cooldown"));return;}
        Next();break;
    case 5:
        // LaunchCharacter queues the impulse for the next movement update.
        if(Life->Pinned){Fail(TEXT("grip in flight"));return;}
        if(Duration>1.1f){Fail(TEXT("no airborne knockback"));return;}
        if(!H->GetCharacterMovement()->IsFalling()||H->GetActorLocation().Z-Prior.Z<40.||
           FVector::DotProduct(H->GetActorLocation()-Prior,Away)<300.)return;
        Shot(TEXT("Paw.png"));
        UE_LOG(LogTemp,Display,TEXT("TD paw airborne height=%.1f distance=%.1f speed=%.1f"),
            H->GetActorLocation().Z-Prior.Z,FVector::Dist2D(H->GetActorLocation(),Prior),H->GetVelocity().Size2D());
        Next();break;
    case 6:
        if(Life->Pinned){Fail(TEXT("grip before landing"));return;}
        if(T-ImpactAt>1.9){Fail(TEXT("paw landing timeout"));return;}
        if(!H->GetCharacterMovement()->IsMovingOnGround())return;
        Shot(TEXT("PawLand.png"));
        UE_LOG(LogTemp,Display,TEXT("TD paw landed distance=%.1f flight=%.2f hp=%.1f"),
            FVector::Dist2D(H->GetActorLocation(),Prior),T-ImpactAt,H->Health);
        if(FVector::DotProduct(H->GetActorLocation()-Prior,Away)<550.||
           FVector::Dist2D(H->GetActorLocation(),Prior)>1450.||!H->CanAct())
        {Fail(TEXT("unsuccessful paw landing"));return;}
        TestStep=45;Duration=0;break;
    case 45:
        if(Life->Pinned||!FMath::IsNearlyEqual(H->Health,ExpectedHealth,.1f)||
           FMath::Abs(Life->NextSwat-ImpactAt-2.)>.05)
        {Fail(TEXT("duplicate paw damage or grip"));return;}
        if(T-ImpactAt<1.80||Duration<.15f)return;
        if(Life->Cat.Pose==7||Life->Prey.Get()!=H||T>=Life->PressTime)
        {Fail(TEXT("cat lost pursuit after swat"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD paw PASS launch, landing, no grip, pursuit and cooldown"));
        Shot(TEXT("PawChase.png"));
        if(Count==1){TestStep=46;Duration=0;break;}
        TestStep=48;Duration=0;break;
    case 46:
        if(Duration>2.1){Fail(TEXT("missing second swat"));return;}
        if(Life->Cat.Pose!=6)return;
        if(Life->Cat.Start+0.001<Life->NextSwat){Fail(TEXT("early second swat"));return;}
        TestStep=47;Duration=0;break;
    case 47:
        if(Life->Pinned||Life->Cat.Pose==7||!FMath::IsNearlyEqual(H->Health,ExpectedHealth,.1f))
        {Fail(TEXT("dodge still hit"));return;}
        if(Duration>1.4){Fail(TEXT("swat did not finish"));return;}
        if(Life->Cat.Pose==6)
        {
            // Walk across the locked strike point with ordinary movement input.
            H->AddMovementInput(FVector(0.,-1.,0.),1.f);
            return;
        }
        if(Life->Cat.Pose!=9||FVector::Dist2D(H->GetActorLocation(),Life->PawPoint)<213.)
        {Fail(TEXT("dodge failed to clear target"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD paw dodge PASS movement=%.1f"),FVector::Dist2D(H->GetActorLocation(),Life->PawPoint));
        Shot(TEXT("PawDodge.png"));
        TestStep=48;Duration=0;break;
    case 48:
        if(Reel){TestStep=-1;FPlatformMisc::RequestExit(false);return;}
        Life->bForced=true;
        Warp(H,Bin,{0,90,0});
        if(!Grab()){Fail(TEXT("unique chip"));return;}
        TestStep=6;Next();break;
    case 7:
        if(Duration<.65f)return;
        H->Interact();
        if(State->DeliveredMask!=7){Fail(TEXT("territory delivery"));return;}
        Next();break;
    case 8:
        if(Duration<.75f)return;
        // Keep the teammate out of the resident's cone until the hand rescue.
        if(Count>1)Warp(Team[1],{-2800,-4900,125},{0,90,0});
        Begin(6);Next();break;
    case 9:
        if(Duration<.65f)return;
        Warp(H,Bin,{0,90,0});
        if(!Grab()){Fail(TEXT("giant cargo"));return;}
        H->Interact();
        if(!H->Carry||State->DeliveredMask){Fail(TEXT("giant early credit"));return;}
        H->Drop(false);
        Warp(H,{-1450,2330,151},{26,-145,0});
        Stand({-6360,-630,0},8,34);
        Life->SetCat(3,{-3670,-1900,0},22,51);
        Next();break;
    case 10:
        if(Duration<2.55f)return;
        if(Life->Awareness(H,false)<=0.f){Fail(TEXT("resident failed to notice visible explorer"));return;}
        Shot(TEXT("TheGiant.png"));
        TestStep=51;Duration=0;break;
    case 51:
        if(Duration<.48)return;
        // A seated resident sees a stationary explorer on the open floor.
        // No meter writes, warps, attack calls or shortened poses after setup.
        Warp(H,{-4210,-2050,143},{23,-50,0});
        Stand({-1760,-5910,0},3,90);
        Life->OwnerTrip.Seconds=18.f;
        Life->Cat.From=Life->Cat.To=FVector(-13690,1940,0);
        Life->SetCat(2,Life->Cat.To,30.f,-16.f);
        Life->bForced=false;
        BeforeGrab=H->Health;
        Next();break;
    case 52:
        if(Life->Threat(H,false)==1&&Life->Awareness(H,false)>=.99f)SawChase=true;
        if(Life->Threat(H,false)==2&&Life->OwnerTrip.Pose==15)SawReach=true;
        if(Duration>13.f)
        {
            UE_LOG(LogTemp,Error,TEXT("TD pursuit pose=%d at=%s sight=%.2f threat=%d shelter=%d"),
                Life->OwnerTrip.Pose,*Life->OwnerTrip.Point(T).ToString(),Life->Awareness(H,false),
                Life->Threat(H,false),int(Life->Sheltered(H->GetActorLocation())));
            Fail(TEXT("resident chase timeout"));return;
        }
        if(!Life->InHand())return;
        if(!SawChase||!SawReach||Life->Pinned!=H||H->Health>=BeforeGrab)
        {Fail(TEXT("missing resident approach or contact"));return;}
        Next();break;
    case 53:
        if(Duration<1.2f)return;
        if(!Life->InHand()||H->GetActorLocation().Z-Life->HandPoint.Z<1200.)
        {Fail(TEXT("failed to lift"));return;}
        Shot(TEXT("InHand.png"));
        if(Count>1)Warp(Team[1],Life->HandPoint+FVector(0,-370,12),{8,90,0});
        Next();break;
    case 54:
        if(Count==1&&Life->Pinned&&T-Life->LastEscape>.21)ServerStruggle(Life->NextGrip());
        if(Duration>4.6f){Fail(TEXT("hand rescue timeout"));return;}
        if(Life->Pinned)return;
        if(Life->Protection.FindRef(H)<=T||FVector::Dist(H->GetActorLocation(),Life->HandPoint)>110.||!H->CanAct())
        {Fail(TEXT("unsafe release"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD attack PASS sleeping cat, seated resident, pursuit, swipe, grip, lift, release, grace"));
        Life->bForced=true;
        TestStep=11;Duration=0;break;
    case 11:
        if(Duration<.38f)return;
        Stand({-1760,-5910,0},3,90);
        Warp(H,{-5580,1080,124},{12,-56,0});
        Life->Announce(EHouseEvent::Falling,.62f,6);
        Next();break;
    case 12:
        if(Duration<2.3f)return;
        if(!Life->Falling.IsValid()||!Life->bActivated){Fail(TEXT("missing loose object"));return;}
        Shot(TEXT("Sofa.png"));
        Next();break;
    case 13:
        if(Duration<.4f)return;
        Stand({-18355,3890,0},4,90);
        Warp(H,{-12930,-1260,121},{15,137,0});
        Next();break;
    case 14:
        if(Duration<2.35f)return;
        Shot(TEXT("Work.png"));
        Next();break;
    case 15:
        if(Duration<.42f)return;
        if(!Grab()){Fail(TEXT("giant pickup"));return;}
        Warp(H,Bin,{0,90,0});
        H->Interact();
        if(State->DeliveredMask!=7){Fail(TEXT("owner delivery"));return;}
        Next();break;
    case 16:
        if(Duration<.7f)return;
        Begin(7);Next();break;
    case 17:
        if(Duration<.7f)return;
        Warp(H,Bin,{0,90,0});
        if(H->Pack->Has(7)||!H->Pack->Fits(7)){Fail(TEXT("pack capacity"));return;}
        H->Pack->Cells[H->Pack->Cells.Find(0)]=7;
        H->Interact();
        if(State->DeliveredMask||!H->Pack->Has(7)){Fail(TEXT("cleaning early credit"));return;}
        Life->Announce(EHouseEvent::Cleaning,.55f,30);
        Next();break;
    case 18:
        if(!Life->Window(7)||Duration<1.7f)return;
        H->Interact();
        if(State->Progress()!=1||H->Pack->Has(7)){Fail(TEXT("one nut"));return;}
        Next();break;
    case 19:
        if(Duration<.8f)return;
        H->Pack->Cells[H->Pack->Cells.Find(0)]=7;
        H->Interact();
        if(State->DeliveredMask!=7){Fail(TEXT("two nuts"));return;}
        Next();break;
    case 20:
        if(Duration<.7f||D->Phase!=EDisasterPhase::Docked)return;
        Begin(8);Next();break;
    case 21:
        if(Duration<.68f)return;
        Warp(H,Bin,{0,90,0});
        if(!Grab()){Fail(TEXT("wind chip"));return;}
        H->Interact();
        if(State->DeliveredMask||!H->Carry){Fail(TEXT("wind early credit"));return;}
        Prior=UHouseLife::Fan()+UHouseLife::Gust()*3580+FVector(0,0,110);
        Warp(H,Prior,{6,142,0});
        Life->Announce(EHouseEvent::Wind,.9f,28.f);
        Next();break;
    case 22:
        if(Duration<2.65f)return;
        Shot(TEXT("Wind.png"));
        UE_LOG(LogTemp,Display,TEXT("TD house gust dist=%.2f speed=%.2f"),FVector::Dist2D(H->GetActorLocation(),Prior),H->GetVelocity().Size2D());
        if(H->Stamina>=100.f||FVector::Dist2D(H->GetActorLocation(),Prior)<8.){Fail(TEXT("no wind response"));return;}
        H->Crouch();
        H->GetCharacterMovement()->StopMovementImmediately();
        H->GetCharacterMovement()->ClearAccumulatedForces();
        Prior=H->GetActorLocation();
        Next();break;
    case 23:
        if(Duration<.9f)return;
        if(!H->bIsCrouched||FVector::Dist2D(H->GetActorLocation(),Prior)>6.){Fail(TEXT("crouch cover"));return;}
        H->UnCrouch();
        Warp(H,Bin,{0,90,0});
        H->Interact();
        if(State->DeliveredMask!=7){Fail(TEXT("wind cargo delivery"));return;}
        Next();break;
    case 24:
        if(Duration<.7f)return;
        for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)if(It->Kind==7)It->Destroy();
        Begin(9);Next();break;
    case 25:
        if(Duration<.72f)return;
        Warp(H,State->Survey+FVector(0,0,20),{-6,23,0});
        Next();break;
    case 26:
        if(Duration<.7f)return;
        H->Interact();
        if(State->DeliveredMask){Fail(TEXT("blackout early credit"));return;}
        Life->Announce(EHouseEvent::Blackout,.6f,14.f);
        H->Pack->ServerUse(H->Pack->Cells.Find(2),2);
        Next();break;
    case 27:
        if(Duration<2.8f)return;
        if(!H->Pack->bLight||!Life->Window(9)||Life->Darkness<.95f){Fail(TEXT("blackout light"));return;}
        Shot(TEXT("Blackout.png"));Next();break;
    case 28:
        if(Duration<.48f)return;
        H->Interact();
        if(State->DeliveredMask!=7){Fail(TEXT("survey"));return;}
        Next();break;
    }
#endif
}
