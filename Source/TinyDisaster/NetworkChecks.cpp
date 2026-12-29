#include "TinyController.h"
#include "TinyCharacter.h"
#include "FieldPack.h"
#include "TinyClimb.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "DisasterManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"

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
    if(FParse::Param(FCommandLine::Get(),TEXT("TDGuest")))
    {
        // The server stages positions. The guest supplies all traversal and interaction input.
        if(TestStep==12){if(Elapsed>2.)FPlatformMisc::RequestExit(false);return;}
        auto* Guest=Team[1];
        if(!Leader || !Guest || !Guest->Climb || LocalHero!=(bHost?Leader:Guest))
        {
            if(TestStep>0)Fail(TEXT("guest roster changed"));
            return;
        }
        const FVector Lower(-1047.6,-1710,126.4), Approach(-4400,-1560,94);
        const FVector Point=Guest->GetActorLocation();
        auto* Move=Guest->GetCharacterMovement();
        auto Stage=[&](const FVector& Spot,FRotator View)
        {
            Move->StopMovementImmediately();
            Guest->SetActorLocationAndRotation(Spot,FRotator(0.,View.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
            Move->SetMovementMode(MOVE_Falling);
            auto* Ctrl=Guest->GetController();
            Ctrl->SetControlRotation(View);
            Ctrl->ClientSetLocation(Spot,View);
            Guest->ForceNetUpdate();
        };
        static int32 Calls=0;
        auto Press=[&](const TCHAR* Purpose)
        {
            if(bHost || Screen!=0 || !LocalHero->IsLocallyControlled() || LocalHero->HasAuthority())
            {Fail(TEXT("not an autonomous guest"));return;}
            ++Calls;
            UE_LOG(LogTemp,Display,TEXT("TD guest E #%d action=%s at=%s"),Calls,Purpose,*Point.ToString());
            LocalHero->Interact();
        };
        if(TestStep>0 && Elapsed>(TestStep==6?28.:19.))
        {
            UE_LOG(LogTemp,Error,TEXT("TD guest stalled position=%s movement=%d phase=%d"),*Point.ToString(),int(Move->MovementMode),int(Manager->Phase));
            Fail(TEXT("guest stage timeout"));return;
        }
        ATinyItem* Battery=nullptr;
        int32 Items=0,Held=0,Parts=0,Remaining=0;
        for(TActorIterator<ATinyItem> It(World);It;++It)
        {
            ++Items;
            if(It->Holder)++Held;
            if(It->MissionPart>0 && It->MissionPart<=3)
            {
                ++Parts;Remaining|=1<<(It->MissionPart-1);
                if(It->MissionPart==1)Battery=*It;
            }
        }
        switch(TestStep)
        {
        case 0:
            if(Items!=46 || Held || Parts!=3 || Remaining!=7 || !State->Round)return;
            if(bHost && !State->bLobby){Fail(TEXT("expected guest lobby"));return;}
            Next();break;
        case 1:
            if(bHost)
            {
                if(Elapsed<2.)return;
                LaunchRoom();
                State->ForceNetUpdate();
                Stage(Lower,FRotator(8,0,0));
            }
            else if(State->bLobby || Screen!=0 || FVector::Dist(Point,Lower)>45.)return;
            Next();break;
        case 2:
            if(!bHost && !Calls && Elapsed>.4 && Move->IsMovingOnGround() && Guest->Climb->CanClimb())
            {
                ++Calls;
                UE_LOG(LogTemp,Display,TEXT("TD guest W #%d action=ladder at=%s"),Calls,*Point.ToString());
                Guest->Climb->ServerDrive(1);
            }
            if(!Guest->Climb->IsClimbing())return;
            Next();break;
        case 3:
            if(Guest->Climb->IsClimbing() || !Move->IsMovingOnGround() ||
               FVector::Dist(Point,FVector(-561.6,-1710,1442.))>45.)return;
            UE_LOG(LogTemp,Display,TEXT("TD guest arrived on table at=%s"),*Point.ToString());
            Next();break;
        case 4:
            if(bHost)
            {
                if(Elapsed<1.2)return;
                Stage(FVector(-5256,1200,96),FRotator(0,90,0));
                Manager->StartWarning(1.8f);
            }
            if(Manager->Phase!=EDisasterPhase::Warning)return;
            Next();break;
        case 5:
            if(Manager->Phase!=EDisasterPhase::Cleaning || !Manager->IsTrapped(Guest))return;
            Next();break;
        case 6:
            if(Elapsed<.45)return;
            if(Manager->IsTrapped(Guest))
            {
                if(Manager->ContactMask()==1)Samples|=1;
                if(Manager->ContactMask()==3&&Manager->EscapeProgress(Guest)>.65f)Samples|=2;
                if(!bHost&&FVector::Dist2D(Point,Manager->BinOrigin())<1730.)
                    LocalHero->AddMovementInput(Manager->ChamberDirection(LocalHero));
                return;
            }
            if(Samples!=3 || (!bHost && Calls!=1) || Manager->Phase!=EDisasterPhase::Cleaning)
            {Fail(TEXT("unexpected release"));return;}
            if(Move->MovementMode==MOVE_None || !Move->IsMovingOnGround() || Point.Z<0.)return;
            UE_LOG(LogTemp,Display,TEXT("TD guest escaped at=%s"),*Point.ToString());
            Next();break;
        case 7:
            if(!Battery || Battery->Holder)return;
            if(bHost)
            {
                if(Elapsed<1.25)return;
                Manager->ReturnToDock();
                Battery->SetActorLocationAndRotation(FVector(-4240,-1560,33),FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
                Battery->Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
                Battery->Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
                Battery->Body->WakeAllRigidBodies();
                Battery->ForceNetUpdate();
                Stage(Approach,FRotator(-40,0,0));
            }
            else if(FVector::Dist(Point,Approach)>45.)return;
            Next();break;
        case 8:
            if(!Battery)return;
            if(!bHost && Calls==1)
            {
                SetControlRotation((Battery->GetActorLocation()-Guest->GetPawnViewLocation()).Rotation());
                if(Elapsed>.7 && Guest->Target()==Battery)Press(TEXT("pickup"));
            }
            if(Held!=1 || Guest->Carry!=Battery || Battery->Holder!=Guest)return;
            Next();break;
        case 9:
            if(bHost)
            {
                if(Elapsed<1.2)return;
                Stage(FVector(-2102,-5430,106),FRotator(-19,-90,0));
            }
            else if(!State->AtCrate(Point))return;
            Next();break;
        case 10:
            if(!bHost && Calls==2 && Elapsed>.5 && Guest->Carry && State->AtCrate(Point))
                Press(TEXT("deposit"));
            if(State->DeliveredMask!=1 || Guest->Carry || Held || Items!=45 || Remaining!=6 || Parts!=2)return;
            Next();break;
        case 11:
            // Give the host time to validate its state before the client's
            // normal disconnect removes the only remote player.
            if(Elapsed<(bHost?.55:1.4))return;
            if(Calls!=(bHost?0:3) || State->DeliveredMask!=1 || Guest->Carry || Held || Items!=45 || Remaining!=6 || Parts!=2)
            {Fail(TEXT("guest delivery invariant"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD guest PASS seat=%d calls=%d mask=1 items=45"),LocalSeat,Calls);
            if(bHost)Next();
            else {TestStep=-1;FPlatformMisc::RequestExit(false);}
            break;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("TDReconnect")))
    {
        // One process per participant. Keep identity across the leave/join
        // boundary to detect a replacement pickup masquerading as a drop.
        const bool Replacement=FParse::Param(FCommandLine::Get(),TEXT("TDReplacement"));
        static TWeakObjectPtr<ATinyItem> Original;
        static TWeakObjectPtr<ATinyCharacter> Departing;
        static double StartStamp=0.,ObservedAt=0.;
        static int32 RoundNumber=0;
        enum : int32 { SawRound=1, SawCarry=2, SawDrop=4, SawReplacement=8, SawRecovery=16 };
        int32 Heroes=0,Items=0,Held=0,Parts=0,PartMask=0;
        ATinyItem* Pieces[4]={};
        for(TActorIterator<ATinyCharacter> It(World);It;++It)++Heroes;
        for(TActorIterator<ATinyItem> It(World);It;++It)
        {
            ++Items;
            if(It->Holder)++Held;
            if(It->MissionPart>0 && It->MissionPart<=3)
            {
                ++Parts;
                PartMask|=1<<(It->MissionPart-1);
                Pieces[It->MissionPart]=*It;
            }
        }
        auto* Chip=Pieces[2];
        const bool Ready=Heroes==4 && bFull;
        const bool Vacant=Heroes==3 && Team[0] && Team[1] && Team[2] && !Team[3];
        const int32 Delivered=State->DeliveredMask;
        const bool Complete=Parts==(3-(Delivered&1)-((Delivered>>1)&1)-((Delivered>>2)&1))
            && PartMask==(7^Delivered) && Items==43+Parts;
        const bool Free=Chip && !Chip->Holder && !Held && Chip->GetActorLocation().Z>=-5.
            && (!Team[3] || !Team[3]->Carry);
        const bool InHands=Ready && Chip && Held==1 && Chip->Holder==Team[3] && Team[3]->Carry==Chip;
        if(!State->bLobby && State->Round && State->StartedAt>0. && (Replacement||TestStep>0||!bHost))
        {
            if(!RoundNumber){RoundNumber=State->Round;StartStamp=State->StartedAt;}
            if(RoundNumber!=State->Round || StartStamp!=State->StartedAt){Fail(TEXT("round changed during reconnect"));return;}
            if(Ready && Complete && Delivered==0 && !Replacement)Samples|=SawRound;
        }
        if((Samples&SawCarry) && (State->bLobby || Delivered==0)){Fail(TEXT("lost shared progress"));return;}
        if(Delivered==1 && Complete && RoundNumber)
        {
            if(!Replacement && (Samples&SawRound) && !(Samples&SawCarry) && InHands)
            {
                Original=Chip;
                Departing=Team[3];
                ObservedAt=Now;
                Samples|=SawCarry;
                UE_LOG(LogTemp,Display,TEXT("TD reconnect observed seat=%d carrying=2 mask=1"),LocalSeat);
            }
            if(!Replacement && LocalSeat==3 && (Samples&SawCarry) && InHands && Now-ObservedAt>1.25)
            {
                UE_LOG(LogTemp,Display,TEXT("TD reconnect depart seat=3 mask=1 held=2 items=%d"),Items);
                TestStep=-1;
                // Deliberately leave without issuing a drop or release RPC.
                FPlatformMisc::RequestExit(false);
                return;
            }
            if((Samples&SawCarry) && Original.Get()!=Chip){Fail(TEXT("chip replaced"));return;}
            if((Samples&SawCarry) && Vacant && Free && !Departing.IsValid() && !(Samples&SawDrop))
            {
                Samples|=SawDrop;
                UE_LOG(LogTemp,Display,TEXT("TD reconnect observed seat=%d dropped=2 mask=1"),LocalSeat);
            }
            if(Ready && Free && (Replacement || (Samples&SawDrop)))
            {
                if(Replacement && LocalSeat!=3)return; // Initial replicated seat may still be zero.
                if(!Original.IsValid())Original=Chip;
                Samples|=SawReplacement;
            }
            if((Samples&SawReplacement) && InHands && Original.Get()==Chip)Samples|=SawRecovery;
        }
        if(Delivered==3)
        {
            if(TestStep!=20){TestStep=20;Duration=float(Now);return;}
            // Validate the final roster before any peer exits, then keep peers
            // connected for another second so slower clients see the same roster.
            if(Elapsed<.7)return;
            static bool Confirmed=false;
            if(!Confirmed && Ready && Complete && !Held && !State->bLobby)Confirmed=true;
            if(Elapsed<(bHost?4.:1.9))return;
            const int32 Expected=Replacement?(SawReplacement|SawRecovery):31;
            if(Samples!=Expected || !Complete || Held || !RoundNumber || State->bLobby || !Confirmed)
            {Fail(TEXT("reconnect invariant"));return;}
            UE_LOG(LogTemp,Display,TEXT("TD reconnect PASS seat=%d replacement=%d mask=3 items=%d round=%d"),LocalSeat,int(Replacement),Items,RoundNumber);
            TestStep=-1;
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(!bHost)return;
        auto* Rules=World->GetAuthGameMode<ATinyMode>();
        if(!Rules)return;
        if(TestStep>0 && (Heroes>4 || (Heroes==4&&!bFull) || !Complete))
        {Fail(TEXT("duplicate seat or missing item"));return;}
        auto Give=[&](int32 Part,int32 Seat,const FVector& At)
        {
            auto* Courier=Team[Seat];
            auto* Piece=Pieces[Part];
            if(!Courier || !Piece || Courier->Carry || Piece->Holder)return false;
            Courier->GetCharacterMovement()->StopMovementImmediately();
            Courier->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
            if(!Piece->SetGrip(Courier))return false;
            Courier->Carry=Piece;
            Piece->ForceNetUpdate();Courier->ForceNetUpdate();
            return true;
        };
        const FVector Depot(-2102,-5430,106);
        switch(TestStep)
        {
        case 0:
            if(!Ready || !Complete || !State->bLobby)return;
            LaunchRoom();State->ForceNetUpdate();Next();break;
        case 1:
            if(Elapsed<2.5)return;
            if(!Give(1,1,Depot)){Fail(TEXT("first grip"));return;}
            Next();break;
        case 2:
            if(Elapsed<1.)return;
            if(!Ready || !Rules->Deposit(Team[1])){Fail(TEXT("first deposit"));return;}
            Team[1]->SetActorLocation(FVector(-2740,-5162,112),false,nullptr,ETeleportType::TeleportPhysics);
            Next();break;
        case 3:
            if(Elapsed<1.)return;
            // Leave with one resource after consuming the kit. Rejoining must
            // neither mint a new kit nor retain a copy of the dropped resource.
            if(!Ready||!Team[3]->Pack->Has(4)){Fail(TEXT("missing starting kit"));return;}
            {
                auto* Bag=Team[3]->Pack.Get();
                if(Bag->Spares!=2||Bag->WorkingSlot(2)<0){Fail(TEXT("starter lamp missing"));return;}
                Bag->Wear(2,77);
                Bag->ServerBattery(false,2,Bag->WorkingSlot(2),false);
                if(Bag->Spares!=1||Bag->LampCharge()!=100){Fail(TEXT("cell not spent"));return;}
                Bag->Wear(2,41);
            }
            Team[3]->Pack->Cells[Team[3]->Pack->Cells.Find(4)]=7;
            Team[3]->Pack->Commit();
            if(!Give(2,3,FVector(-5256,1200,96))){Fail(TEXT("disconnect grip"));return;}
            Next();break;
        case 4:
            if(!(Samples&SawDrop))return;
            UE_LOG(LogTemp,Display,TEXT("TD reconnect vacant seat=3 mask=1 items=%d"),Items);
            Next();break;
        case 5:
            if(!Ready || !(Samples&SawReplacement))return;
            Next();break;
        case 6:
            if(Elapsed<3.)return;
            {
                int32 Returned=0;
                for(TActorIterator<AFieldDrop> It(World);It;++It)if(It->Kind==7)++Returned;
                if(!Ready||Team[3]->Pack->Has(4)||Team[3]->Pack->Has(7)||Returned!=1)
                {Fail(TEXT("reconnect duplicated or lost gear"));return;}
                const auto* Bag=Team[3]->Pack.Get();
                if(Bag->Spares!=1||Bag->LampCharge()!=59||Bag->Cells.FilterByPredicate([](uint8 Id){return Id==2;}).Num()!=1)
                {Fail(TEXT("reconnect duplicated lamp or power"));return;}
                UE_LOG(LogTemp,Display,TEXT("TD reconnect lamp=1 charge=%d spares=%d"),Bag->LampCharge(),Bag->Spares);
                UE_LOG(LogTemp,Display,TEXT("TD reconnect kit=0 nuts=0 droppedNuts=%d"),Returned);
            }
            if(!Ready || !Free || !Give(2,3,Depot)){Fail(TEXT("replacement grip"));return;}
            Next();break;
        case 7:
            if(Elapsed<1.6)return;
            if(!Ready || !(Samples&SawRecovery) || !Rules->Deposit(Team[3])){Fail(TEXT("replacement deposit"));return;}
            Next();break;
        }
        return;
    }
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
        Leader->Climb->ServerDrive(1);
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
        const FVector Lip=Manager->PassengerPosition(0);
        const FVector Out=(Lip-Manager->GetActorLocation()).GetSafeNormal2D();
        Stage(Team[1],Lip+Out*550.,(-Out).Rotation().Yaw);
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
        if(!(Samples&Rescued)||Manager->IsTrapped(Leader)||
           Leader->GetCharacterMovement()->MovementMode==MOVE_None || Leader->GetActorLocation().Z<0.)
        {Fail(TEXT("release failed"));return;}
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
