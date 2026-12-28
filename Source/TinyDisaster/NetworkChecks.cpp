#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "DisasterManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

void ATinyController::CheckNetwork(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(!IsLocalController() || TestStep<0)return;
    UWorld* World=GetWorld();
    const bool bHost=World->GetNetMode()==NM_ListenServer;
    if(!bHost && World->GetNetMode()!=NM_Client)return;
    TimeInGame+=Dt;
    auto* State=World->GetGameState<ATinyState>();
    auto* Manager=ADisasterManager::Find(World);
    auto* LocalHero=Cast<ATinyCharacter>(GetPawn());
    const int32 LocalSeat=LocalHero?int32(LocalHero->Seat):-1;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD net FAIL seat=%d step=%d seen=%d mask=%d t=%.2f reason=%s"),
            LocalSeat,TestStep,Samples,State?int32(State->DeliveredMask):-1,TimeInGame,Reason);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>90.f){Fail(TEXT("timeout"));return;}
    if(!State||!Manager||!LocalHero)return;
    const double Now=State->GetServerWorldTimeSeconds();
    auto Next=[&](){Duration=float(Now); ++TestStep;};
    const double Elapsed=Now-Duration;

    // Each process independently latches observations from its own replicated actors.
    ATinyCharacter* Team[4]={};
    for(TActorIterator<ATinyCharacter> It(World);It;++It)
        if(It->Seat<4)Team[It->Seat]=*It;
    auto* Leader=Team[0];
    const bool bFull=Leader&&Team[1]&&Team[2]&&Team[3];
    enum : int32
    {
        TeamReady=1, OnLadder=2, OnTable=4, Warned=8, Sweeping=16,
        Captured=32, Rescued=64, HeldFirst=128, DeliveredFirst=1024, AllSeen=8191
    };
    auto Observe=[&](int32 Bit,const TCHAR* Event)
    {
        if(Samples&Bit)return;
        Samples|=Bit;
        UE_LOG(LogTemp,Display,TEXT("TD net seat=%d serverT=%.2f event=%s bit=%d mask=%d phase=%d hostZ=%.1f"),
            LocalSeat,Now,Event,Bit,int32(State->DeliveredMask),int32(Manager->Phase),Leader?Leader->GetActorLocation().Z:0.);
    };
    if(bFull && !State->bLobby && State->Round>0)Observe(TeamReady,TEXT("four-playing"));
    if(Leader && Leader->Climb)
    {
        if(Leader->Climb->IsClimbing())Observe(OnLadder,TEXT("climbing"));
        else if((Samples&OnLadder) && Leader->GetActorLocation().Z>1400.)Observe(OnTable,TEXT("landed"));
        if(Manager->Phase==EDisasterPhase::Warning)Observe(Warned,TEXT("warning"));
        if(Manager->Phase==EDisasterPhase::Cleaning)
        {
            Observe(Sweeping,TEXT("cleaning"));
            if(Manager->IsTrapped(Leader))Observe(Captured,TEXT("captured"));
            else if(Samples&Captured)Observe(Rescued,TEXT("rescued"));
        }
    }
    for(int32 I=0;I<3;++I)
    {
        auto* Courier=Team[I+1];
        if(Courier && IsValid(Courier->Carry.Get()) && Courier->Carry->Holder==Courier && Courier->Carry->MissionPart==I+1)
            Observe(HeldFirst<<I,TEXT("carrying"));
        if(State->DeliveredMask==(2<<I)-1)Observe(DeliveredFirst<<I,TEXT("delivered"));
    }

    // Keep the host alive while clients inspect the final replicated result.
    if(State->DeliveredMask==7)
    {
        if(TestStep!=20){TestStep=20; Duration=float(Now); return;}
        if(Elapsed<(bHost?5.:1.6))return;
        if(Samples!=AllSeen || State->FinishSeconds<=0){Fail(TEXT("incomplete replication"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD net PASS seat=%d seen=%d mask=7 seconds=%d t=%.2f"),
            LocalSeat,Samples,State->FinishSeconds,TimeInGame);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(!bHost)return;
    auto* Rules=World->GetAuthGameMode<ATinyMode>();
    if(!Rules||!bFull)
    {
        if(TestStep>0)Fail(TEXT("player departed"));
        return;
    }
    auto Stage=[](ATinyCharacter* Hero,const FVector& Point,double Yaw)
    {
        auto* Move=Hero->GetCharacterMovement();
        Move->StopMovementImmediately();
        const FRotator Facing(0.,Yaw,0.);
        Hero->SetActorLocationAndRotation(Point,Facing,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        if(auto* PC=Hero->GetController())PC->SetControlRotation(Facing);
        Hero->ForceNetUpdate();
    };
    if(TestStep>0 && Elapsed>18.){Fail(TEXT("stage timeout"));return;}
    switch(TestStep)
    {
    case 0:
        if(!State->bLobby || Leader!=LocalHero){Fail(TEXT("expected listen room"));return;}
        Next();
        break;
    case 1:
        if(Elapsed<2.)return;
        LaunchRoom();
        State->ForceNetUpdate();
        Stage(Leader,FVector(-1047.6,-1710,126.4),0.);
        for(int32 Seat=1;Seat<=3;++Seat)Stage(Team[Seat],FVector(-1760,-1750+Seat*180,130),0.);
        Next();
        break;
    case 2:
        if(Elapsed<1.3 || !Leader->GetCharacterMovement()->IsMovingOnGround())return;
        Leader->Interact();
        if(!Leader->Climb || !Leader->Climb->IsClimbing()){Fail(TEXT("ladder rejected"));return;}
        Next();
        break;
    case 3:
        if(Leader->Climb->IsClimbing())return;
        if(!(Samples&OnTable)){Fail(TEXT("ladder blocked"));return;}
        Next();
        break;
    case 4:
        if(Elapsed<1.2)return;
        Stage(Leader,FVector(-5256,1200,96),90.);
        for(int32 Seat=1;Seat<=3;++Seat)Stage(Team[Seat],FVector(-3640,800+Seat*190,130),180.);
        Manager->StartWarning(1.f);
        Next();
        break;
    case 5:
        if(Manager->IsTrapped(Leader))Next();
        break;
    case 6:
    {
        if(Elapsed<1.4)return;
        const FVector Lip=Leader->GetActorLocation();
        const FVector Out=(Lip-Manager->GetActorLocation()).GetSafeNormal2D();
        Stage(Team[1],Lip+Out*270.,(-Out).Rotation().Yaw);
        if(!Manager->IsTrapped(Leader) || !Manager->CanRescue(Team[1]) ||
            !Manager->Intervene(Team[1]) || Manager->IsTrapped(Leader))
        {
            Fail(TEXT("helper rescue failed"));
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("TD net rescue helper=1 freedSeat=0"));
        Next();
        break;
    }
    case 7:
        if(Elapsed<1.1)return;
        if(!(Samples&Rescued)||Manager->IsTrapped(Leader)){Fail(TEXT("release failed"));return;}
        Manager->ReturnToDock();
        Stage(Leader,FVector(-2689,-5162,112),90.);
        for(int32 Seat=1;Seat<=3;++Seat)Stage(Team[Seat],FVector(-2102+130*(Seat-2),-5430,106),-90.);
        Next();
        break;
    case 8: case 10: case 12:
    {
        if(Elapsed<1.)return;
        const int32 Part=1+(TestStep-8)/2;
        auto* Courier=Team[Part];
        ATinyItem* Piece=nullptr;
        for(TActorIterator<ATinyItem> It(World);It;++It)
            if(It->MissionPart==Part){Piece=*It;break;}
        if(!Piece || Courier->Carry || !Piece->SetGrip(Courier)){Fail(TEXT("grip failed"));return;}
        Courier->Carry=Piece;
        Piece->ForceNetUpdate();
        Courier->ForceNetUpdate();
        Next();
        break;
    }
    case 9: case 11: case 13:
    {
        if(Elapsed<1.2)return;
        const int32 Part=1+(TestStep-9)/2;
        auto* Courier=Team[Part];
        if(!Rules->Deposit(Courier) || State->DeliveredMask!=(1<<Part)-1)
        {
            UE_LOG(LogTemp,Error,TEXT("TD net failed at part=%d pos=%s"),Part,*Courier->GetActorLocation().ToString());
            Fail(TEXT("deposit failed"));
            return;
        }
        Next();
        break;
    }
    }
#endif
}
