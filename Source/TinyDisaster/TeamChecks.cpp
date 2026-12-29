#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"

// Tools/TestLan.ps1 -Survivors. The listen host stages the actors. The guest
// must send the inventory and assist commands via its ordinary owned pawn.
void ATinyController::CheckTeamGear(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(!IsLocalController()||TestStep<0)return;
    auto* World=GetWorld();
    const bool bListenHost=World->GetNetMode()==NM_ListenServer;
    if(!bListenHost&&World->GetNetMode()!=NM_Client)return;
    auto* State=World->GetGameState<ATinyState>();
    auto* Local=Cast<ATinyCharacter>(GetPawn());
    int32 Count=4;
    FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Count);
    TimeInGame+=Dt;
    Duration+=Dt;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD team FAIL seat=%d step=%d seen=%d time=%.1f reason=%s"),
            Local?int32(Local->Seat):-1,TestStep,Samples,TimeInGame,Why);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    auto Next=[&]()
    {
        ++TestStep;
        Duration=0.f;
        UE_LOG(LogTemp,Display,TEXT("TD team seat=%d step=%d seen=%d"),Local->Seat,TestStep,Samples);
    };
    if(Count<2||Count>4||TimeInGame>85.f||(TestStep>0&&Duration>18.f))
    {Fail(TEXT("invalid team size or timeout"));return;}
    if(!State||!Local||!State->Round)return;
    ATinyCharacter* Team[4]={};
    for(TActorIterator<ATinyCharacter> It(World);It;++It)
        if(It->Seat<Count)Team[It->Seat]=*It;
    for(int32 I=0;I<Count;++I)if(!Team[I])return;
    ATinyCharacter* Leader=Team[0];
    ATinyCharacter* Guest=Team[1];
    if(Local->Seat>=Count||Team[Local->Seat]!=Local)return;
    ATinyItem* Battery=nullptr;
    int32 Batteries=0,Held=0,Paired=0;
    for(TActorIterator<ATinyItem> It(World);It;++It)
    {
        if(It->MissionPart==1){++Batteries; Battery=*It;}
        if(It->Holder)++Held;
        if(It->Assistant)++Paired;
    }
    if(!Battery)return;
    if(Batteries!=1||Held>1||Paired>1){Fail(TEXT("duplicate cargo or grip"));return;}
    const FVector Start(-4400,-1120,96),Side(-4400,-1320,96);
    const auto Grounded=[](ATinyCharacter* P){return P->GetCharacterMovement()->IsMovingOnGround();};
    const TArray<uint8> Standard={1,2,3,4,5,0};
    const TArray<uint8> Gave={1,2,3,0,5,0};
    const TArray<uint8> Received={1,2,3,4,5,4};
    const TArray<uint8> RiverKit={1,2,3,4,5,8};
    auto* A=Leader->Pack.Get();
    auto* B=Guest->Pack.Get();

    // Only the owners receive their stock. All peers must independently see
    // the guest's lamp, shared load, release, unconscious state and rescue.
    enum : int32 { Light=1, Together=2, Released=4, Down=8, Lifted=16, Moved=32, Revived=64, CargoMoved=128,
        GuestRaft=256,HostRaft=512,All=1023 };
    const bool Joint=Battery->IsHeavy()&&Battery->Holder==Leader&&Battery->Assistant==Guest&&
        Leader->Carry==Battery&&Guest->Carry==Battery;
    if(B->bLight)Samples|=Light;
    if(Joint&&Paired==1&&Held==1)Samples|=Together;
    if(Joint&&Leader->GetActorLocation().X>Start.X+35.&&Guest->GetActorLocation().X>Side.X+35.&&
        FVector::Dist2D(Battery->GetActorLocation(),(Leader->GetActorLocation()+Guest->GetActorLocation())*.5)<30.)
        Samples|=CargoMoved;
    if((Samples&Together)&&!Guest->Carry&&!Battery->Assistant&&Leader->Carry==Battery&&Battery->Holder==Leader)
        Samples|=Released;
    if(Guest->IsDown()&&Guest->Health<=0.f&&!Guest->Carry&&!Leader->Carry)Samples|=Down;
    if(Guest->IsDown()&&Leader->Casualty==Guest&&Guest->Carrier==Leader)
    {
        Samples|=Lifted;
        if(Guest->GetActorLocation().X>Start.X+170.&&FVector::Dist2D(Guest->GetActorLocation(),Leader->GetActorLocation())<35.)
            Samples|=Moved;
    }
    if((Samples&Lifted)&&!Guest->IsDown()&&!Guest->Carrier&&!Leader->Casualty&&FMath::IsNearlyEqual(Guest->Health,45.f))
        Samples|=Revived;
    // The authority samples a controlled current, while a guest performs
    // real RPC use / handoff. Observers only know which hull is deployed.
    if((Samples&Revived)&&B->Afloat())Samples|=GuestRaft;
    if((Samples&GuestRaft)&&A->Afloat()&&!B->Afloat())Samples|=HostRaft;
    if(Samples==All)
    {
        if(Local->Pack->Cells!=(Leader==Local?RiverKit:Standard)||Held||Paired||State->DeliveredMask||
           (Leader==Local&&A->HealthAt(5)!=96))
        {Fail(TEXT("unexpected final inventory or ownership"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD team PASS seat=%d players=%d events=%d battery=%d held=%d kits=1 foam=96"),
            Local->Seat,Count,Samples,Batteries,Held);
        TestStep=-1;
        // Keep the host connected until each client has received the revive.
        FTimerHandle ExitTimer;
        World->GetTimerManager().SetTimer(ExitTimer,[](){FPlatformMisc::RequestExit(false);},bListenHost?4.f:1.5f,false);
        return;
    }
    if(!bListenHost)
    {
        if(Local!=Guest||State->bLobby||Screen!=0||Local->HasAuthority())return;
        switch(TestStep)
        {
        case 0:
            if(FVector::Dist(Guest->GetActorLocation(),Side)>30.||!Grounded(Guest)||B->Neighbor()!=Leader)return;
            Next();break;
        case 1:
            if(Duration<.8f)return;
            if(B->Cells!=Standard){Fail(TEXT("fresh kit layout"));return;}
            B->ServerBattery(true,2,0,false);
            B->ServerBattery(true,2,0,false); // stale request must not transfer a second cell
            B->ServerDrop(3,4,true);
            B->ServerDrop(3,4,true); // stale duplicate
            B->ServerDrop(4,5,true); // no room in recipient's pack
            Next();break;
        case 2:
            if(B->Cells==Gave&&B->Spares==1)Next();
            break;
        case 3:
            if(B->Cells!=Standard)return;
            B->ServerUse(1,2); // acknowledge the returned kit via a public effect
            Next();break;
        case 4:
            if(!(Samples&Light)||!Battery->IsHeavy()||Battery->Holder!=Leader||B->Freight()!=Battery)return;
            Local->Interact();
            Next();break;
        case 5:
            if(Joint)Next();
            break;
        case 6:
            if(Joint&&Guest->GetActorLocation().X<Side.X+65.)Guest->AddMovementInput(FVector::ForwardVector);
            if(Duration<1.6f||!(Samples&CargoMoved))return;
            Local->Interact();
            Next();break;
        case 7:
            if(!(Samples&Revived)||B->Cells!=RiverKit)return;
            B->ServerUse(5,8);
            Next();break;
        case 8:
            if(Duration<1.f||!(Samples&GuestRaft)||!B->Afloat()||B->HealthAt(5)!=96||B->Neighbor()!=Leader)return;
            B->ServerDrop(5,8,true);
            B->ServerDrop(5,8,true);
            Next();break;
        }
        return;
    }

    auto Place=[](ATinyCharacter* StagedHero,FVector Point,float Yaw)
    {
        const FRotator View(0,Yaw,0);
        auto* Move=StagedHero->GetCharacterMovement();
        Move->StopMovementImmediately();
        StagedHero->SetActorLocationAndRotation(Point,View,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        auto* PC=StagedHero->GetController();
        PC->SetControlRotation(View);
        if(!StagedHero->IsLocallyControlled())PC->ClientSetLocation(Point,View);
        StagedHero->ForceNetUpdate();
    };
    auto Capture=[&](const TCHAR* Name)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
    };
    switch(TestStep)
    {
    case 0:
        if(!State->bLobby||Leader!=Local){Fail(TEXT("listen lobby required"));return;}
        for(int32 I=0;I<Count;++I)if(!Team[I]->GetController())return;
        Next();break;
    case 1:
        if(Duration<2.f)return;
        LaunchRoom();
        State->ForceNetUpdate();
        Place(Leader,Start,-90);
        Place(Guest,Side,90);
        for(int32 I=2;I<Count;++I)Place(Team[I],Start+FVector(-510,170*(I-2),0),0);
        Next();break;
    case 2:
        if(B->Cells!=Gave)return;
        if(A->Cells!=Received||A->Fits(5)){Fail(TEXT("kit stock changed"));return;}
        Next();break;
    case 3:
        if(Duration<1.f)return;
        if(A->Cells!=Received||B->Cells!=Gave||A->Spares!=3||B->Spares!=1){Fail(TEXT("duplicate or excess transfer"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD spare transfer PASS host=%d guest=%d"),A->Spares,B->Spares);
        A->ServerDrop(5,4,true);
        if(A->Cells!=Standard||B->Cells!=Standard){Fail(TEXT("kit return rejected"));return;}
        Next();break;
    case 4:
        if(!(Samples&Light)||!Grounded(Guest)||!Grounded(Leader))return;
        Battery->bFreight=true;
        if(!Battery->SetGrip(Leader)){Fail(TEXT("load pickup"));return;}
        Leader->Carry=Battery;
        Leader->ForceNetUpdate();
        Battery->ForceNetUpdate();
        Next();break;
    case 5:
        if(!Joint)return;
        if(Battery->Pair(Leader)||Battery->Pair(Guest)||(Count>2&&Battery->Pair(Team[2])))
        {Fail(TEXT("second assistant accepted"));return;}
        Next();break;
    case 6:
        SetControlRotation(FRotator(-10,-17,0));
        if(Joint&&Duration>.7f&&Duration-Dt<=.7f)Capture(TEXT("TeamLift.png"));
        if(Joint&&Leader->GetActorLocation().X<Start.X+65.)Leader->AddMovementInput(FVector::ForwardVector);
        if(!(Samples&Released))return;
        Next();break;
    case 7:
        if(Duration<.85f)return;
        Leader->Drop(false);
        if(Held!=1||Leader->Carry||Battery->Holder||Battery->Assistant){Fail(TEXT("release"));return;}
        Guest->Harm(120.f);
        Next();break;
    case 8:
        SetControlRotation((Guest->GetActorLocation()-Leader->GetActorLocation()).Rotation());
        if(Duration<1.f||!Grounded(Guest)||!Grounded(Leader))return;
        Leader->ServerShoulder();
        if(Guest->Carrier!=Leader){Fail(TEXT("shoulder rejected"));return;}
        Next();break;
    case 9:
        if(Duration<.65f)return;
        if(Leader->GetActorLocation().X<Start.X+240.)
        {
            Leader->AddMovementInput(FVector::ForwardVector);
            return;
        }
        Next();break;
    case 10:
        SetControlRotation(FRotator(-8.,59.,0.));
        if(Duration>.6f&&Duration-Dt<=.6f)Capture(TEXT("TeamRescue.png"));
        if(Duration<1.f)return;
        Leader->ServerShoulder();
        if(Guest->Carrier||Leader->Casualty){Fail(TEXT("set down rejected"));return;}
        Next();break;
    case 11:
        SetControlRotation((Guest->GetActorLocation()-Leader->GetActorLocation()).Rotation());
        if(Duration<.9f||!Grounded(Guest))return;
        if(Leader->RescueTarget()!=Guest)
        {
            UE_LOG(LogTemp,Error,TEXT("TD team rescue target leader=%s guest=%s aim=%s grounded=%d"),
                *Leader->GetActorLocation().ToString(),*Guest->GetActorLocation().ToString(),
                *Leader->GetBaseAimRotation().ToString(),int(Grounded(Leader)));
            Fail(TEXT("aiming at casualty"));return;
        }
        Leader->Interact();
        if(Guest->IsDown()){Fail(TEXT("revive rejected"));return;}
        Next();break;
    case 12:
        if(!(Samples&Revived)||Duration<.55f)return;
        if(A->Cells!=Standard||B->Cells!=Standard||!B->Supply(8)){Fail(TEXT("pre-handoff inventory"));return;}
        Next();break;
    case 13:
        if(!B->IsFitted(5))return;
        if(!FMath::IsNearlyEqual(B->ApplyWater(50.f,FVector(100,0,0),5.f).X,60.,.01)||B->HealthAt(5)!=96)
        {Fail(TEXT("guest current or wear"));return;}
        Next();break;
    case 14:
        if(B->Has(8))
        {
            B->ApplyWater(50.f,FVector(100,0,0),Dt);
            return;
        }
        if(A->Cells!=RiverKit||B->Cells!=Standard||B->Afloat()||A->HealthAt(5)!=96)
        {Fail(TEXT("raft transfer or stale request"));return;}
        A->ServerUse(5,8);
        A->ApplyWater(50.f,FVector(100,0,0),Dt);
        if(!A->Afloat()){Fail(TEXT("second owner launch"));return;}
        Next();break;
    }
#endif
}
