#include "TinyController.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "FieldPack.h"
#include "KitchenLife.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"
#include "UnrealClient.h"

// -TDKitchenNet. Each owner drives its own pawn across the shared threshold
// in both directions. No test RPCs or replicated success flags. The host only
// stages the initial positions and then the separate flood fixture.
void ATinyController::CheckKitchenLan(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(!IsLocalController()||TestStep<0)return;
    auto* World=GetWorld();
    const bool HostSide=GetNetMode()==NM_ListenServer;
    if(!HostSide&&GetNetMode()!=NM_Client)return;
    int32 Count=2;
    FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Count);
    auto* Local=Cast<ATinyCharacter>(GetPawn());
    auto* State=World->GetGameState<ATinyState>();
    auto* Room=UKitchenLife::Find(World);
    TimeInGame+=Dt;
    Duration+=Dt;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD kitchen LAN FAIL seat=%d step=%d seen=%d t=%.2f at=%s reason=%s"),
            Local?int(Local->Seat):-1,TestStep,Samples,TimeInGame,
            Local?*Local->GetActorLocation().ToString():TEXT("-"),Reason);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Count<2||Count>4||TimeInGame>94.f||(HostSide&&TestStep>0&&TestStep<5&&Duration>18.f))
    {Fail(TEXT("invalid player count or timeout"));return;}
    if(!Room||!State||!State->Round||!Local||!Profile)return;
    ATinyCharacter* Crew[4]={};
    for(TActorIterator<ATinyCharacter> It(World);It;++It)
        if(It->Seat<Count)Crew[It->Seat]=*It;
    for(int I=0;I<Count;++I)
    {
        if(!Crew[I])return;
        if(HostSide)
        {
            const auto* OwnerPC=Cast<ATinyController>(Crew[I]->GetController());
            if(!OwnerPC||!OwnerPC->Visitor.IsValid())return;
        }
    }
    if(Local->Seat>=Count||Crew[Local->Seat]!=Local)return;
    const FVector Center(-44300,-8500,0);
    auto Lane=[&](int I){return (I-(Count-1)*.5)*205.;};
    auto SplashPoint=[&](int I){return Center+FVector(Lane(I),310.,110.);};
    auto Stage=[&](ATinyCharacter* Hero,const FVector& P,FRotator View)
    {
        auto* Movement=Hero->GetCharacterMovement();
        Movement->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(P,View,false,nullptr,ETeleportType::TeleportPhysics);
        Movement->SetMovementMode(MOVE_Falling);
        auto* PC=Hero->GetController();
        PC->SetControlRotation(View);
        if(!Hero->IsLocallyControlled())PC->ClientSetLocation(P,View);
        Hero->ForceNetUpdate();
    };
    auto Advance=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("TD kitchen LAN step=%d at=%s seen=%d"),TestStep,*Local->GetActorLocation().ToString(),Samples);
        Duration=0.f;
        ++TestStep;
    };
    enum : int32 { Issued=1,Wood=2,Inward=4,Tile=8,Moving=16,Opened=32,Outward=64,Returned=128,
        Shut=256,Flood=512,Current=1024,OwnDeck=2048,OtherDeck=4096,Drift=8192,All=16383,
        Receding=16384,Dry=32768,Captured=65536 };
    static const bool Drain=FParse::Param(FCommandLine::Get(),TEXT("TDObserveDrain"));
    static const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
    using Device=EKitchenDevice;
    const FVector Here=Local->GetActorLocation();
    const bool Grounded=Local->GetCharacterMovement()->IsMovingOnGround();
    // A valid 42 UU step can drop a standing capsule to Z=48. Keep the
    // movement input down throughout that range, including while stepping.
    const bool Tracking=FMath::Abs(Here.Y+5508.)<900.&&Here.Z>45.&&Here.Z<150.;
    auto* Pack=Local->Pack.Get();
    if(!State->bLobby&&!Screen)
    {
        if(!(Samples&Issued)&&Pack->At(5)==UFieldPack::Sponge&&Local->CanAct())
        {
            Pack->ServerUse(5,UFieldPack::Sponge);
            Samples|=Issued;
        }
        if(Tracking&&Grounded&&Here.X>=-33400.&&Here.X<=-32500.)Samples|=Wood;
        if(Tracking&&(Samples&Wood)&&!(Samples&Tile))
        {
            if(Here.X< -34000.&&Here.X> -34500.)Samples|=Inward;
            if(Here.X> -35250.)Local->AddMovementInput(-FVector::ForwardVector);
            else if(Grounded&&Room->Inside(Here))
            {
                Samples|=Tile;
                UE_LOG(LogTemp,Display,TEXT("TD kitchen LAN crossed seat=%d kitchen=%s"),int(Local->Seat),*Here.ToString());
            }
        }
        const float Door=Room->Motion(Device::Fridge);
        const float Drawer=Room->Motion(Device::Drawer);
        if((Samples&Tile)&&Door>.02f&&Door<.98f)Samples|=Moving;
        if((Samples&Tile)&&Room->On(Device::Fridge)&&Room->On(Device::Drawer)&&Door>.95f&&Drawer>.95f)Samples|=Opened;
        if(Tracking&&(Samples&Opened)&&!(Samples&Returned))
        {
            if(Here.X< -34000.&&Here.X> -34500.)Samples|=Outward;
            if(Here.X< -33100.)Local->AddMovementInput(FVector::ForwardVector);
            else if(Grounded&&!Room->Inside(Here))
            {
                Samples|=Returned;
                UE_LOG(LogTemp,Display,TEXT("TD kitchen LAN crossed seat=%d lounge=%s"),int(Local->Seat),*Here.ToString());
            }
        }
        if((Samples&Returned)&&!Room->On(Device::Fridge)&&!Room->On(Device::Drawer)&&Door<.03f&&Drawer<.03f)
            Samples|=Shut;
        if(Room->Incident.Kind==EKitchenEvent::Flood&&Room->Incident.Source==1)
        {
            if(!(Samples&Flood))
                UE_LOG(LogTemp,Display,TEXT("TD kitchen LAN flood seat=%d start=%.3f source=%d"),
                    int(Local->Seat),Room->Incident.Start,int(Room->Incident.Source));
            Samples|=Flood;
            FVector Flow=FVector::ZeroVector;
            const float Depth=Room->Water(Center+FVector(240.,350.,0.),Flow);
            if(!(Samples&Current)&&Depth>20.f&&Flow.Size2D()>1.)
            {
                Samples|=Current;
                UE_LOG(LogTemp,Display,TEXT("TD kitchen LAN current seat=%d depth=%.1f speed=%.1f"),
                    int(Local->Seat),Depth,Flow.Size2D());
            }
            if(Pack->Afloat())
            {
                if(HostSide&&Capture&&!(Samples&OwnDeck))
                {
                    SetControlRotation(FRotator(-19.,55.,0.));
                    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots/KitchenRiver.png")),true,false);
                }
                Samples|=OwnDeck;
            }
            for(int I=0;I<Count;++I)if(Crew[I]!=Local&&Crew[I]->Pack->Afloat())Samples|=OtherDeck;
            if((Samples&OwnDeck)&&FVector::Dist2D(Here,SplashPoint(Local->Seat))>60.)
            {
                if(HostSide&&Capture&&!(Samples&Drift))
                    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots/KitchenRafts.png")),true,false);
                Samples|=Drift;
            }
            if(HostSide&&Capture&&!(Samples&Captured)&&Pack->Afloat()&&Room->Now()-Room->Incident.Start>8.5)
            {
                Samples|=Captured;
                FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots/KitchenCrew.png")),true,false);
            }
            if(Drain&&Room->Now()-Room->Incident.Start>35.&&Depth>20.f&&Depth<155.f&&Flow.Y<0.)
                Samples|=Receding;
        }
        if((Samples&Receding)&&Room->Incident.Kind==EKitchenEvent::Calm&&!Room->IsFlooded()&&!Pack->Afloat()&&!Room->On(Device::Tap))
            Samples|=Dry;
        if((Samples&All)==All&&(Drain?(Samples&Dry)!=0:Room->Now()-Room->Incident.Start>12.))
        {
            if(Local->IsDead()||Local->IsDown()||!Pack->IsFitted(5)||!Pack->Has(UFieldPack::Sponge))
            {Fail(TEXT("lost equipped raft or player"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD kitchen LAN PASS seat=%d players=%d seen=%d drained=%d wear=%d at=%s"),
                int(Local->Seat),Count,Samples&All,int((Samples&Dry)!=0),Pack->HealthAt(5),*Here.ToString());
            TestStep=-1;
            FTimerHandle ExitTimer;
            World->GetTimerManager().SetTimer(ExitTimer,[](){FPlatformMisc::RequestExit(false);},HostSide?5.f:2.f,false);
            return;
        }
    }
    if(!HostSide)return;
    switch(TestStep)
    {
    case 0:
        if(!State->bLobby||Duration<1.f)return;
        LaunchRoom();
        State->ForceNetUpdate();
        for(int I=0;I<Count;++I)
        {
            Stage(Crew[I],FVector(-32850.,-5508.+Lane(I),113.),FRotator(0.,180.,0.));
            if(!Crew[I]->Pack->Supply(UFieldPack::Sponge)){Fail(TEXT("raft issue"));return;}
        }
        Advance();break;
    case 1:
        for(int I=0;I<Count;++I)
            if(Crew[I]->GetActorLocation().X> -35200.||!Crew[I]->Pack->IsFitted(5))return;
        Advance();break;
    case 2:
        if(Duration<.55f)return;
        Room->Set(Device::Drawer,true);
        Room->Set(Device::Fridge,true);
        Advance();break;
    case 3:
        for(int I=0;I<Count;++I)if(Crew[I]->GetActorLocation().X< -33140.)return;
        Room->Set(Device::Drawer,false);
        Room->Set(Device::Fridge,false);
        Advance();break;
    case 4:
        if(!(Samples&Shut)||Duration<3.f)return;
        for(int I=0;I<Count;++I)Stage(Crew[I],SplashPoint(I),FRotator(0.,90.,0.));
        Advance();break;
    case 5:
        if(Duration<1.2f)return;
        Room->Begin(EKitchenEvent::Flood,1);
        Advance();break;
    }
#endif
}
