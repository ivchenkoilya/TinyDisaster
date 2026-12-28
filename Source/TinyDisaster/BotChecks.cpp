#include "TinyBot.h"
#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

void ATinyController::CheckBot(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(GetNetMode()!=NM_Standalone||!IsLocalController()||TestStep<0)return;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(!H||!Mode||!Match)return;
    TimeInGame+=Dt;
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TD bot FAIL step=%d reason=%s"),TestStep,Reason);
        TestStep=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(TimeInGame>15.f){Fail(TEXT("timeout"));return;}
    auto Next=[&](){TestStep++;TimeInGame=0.f;};
    auto Place=[](ATinyCharacter* Member,FVector P)
    {
        auto* Motion=Member->GetCharacterMovement();
        Motion->StopMovementImmediately();
        Member->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
        Motion->SetMovementMode(MOVE_Falling);
    };
    if(TestStep==0)
    {
        if(TimeInGame<2.f)return;
        Match->bLobby=true;
        for(int I=0;I<4;++I)Mode->AdjustBots(true);
        Mode->AdjustBots(false);
        Mode->AdjustBots(true);
        TestStep=6;TimeInGame=0.f;return;
    }
    if(TestStep==6)
    {
        if(TimeInGame<1.1f)return;
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),TEXT("PartyLobby.png")),true,false);
        Next();return;
    }
    if(TestStep==7)
    {
        if(TimeInGame<.35f)return;
        LaunchRoom();
        TestStep=1;TimeInGame=0.f;return;
    }
    ATinyCharacter* Party[4]={H,nullptr,nullptr,nullptr};
    for(TActorIterator<ATinyBot> It(GetWorld());It;++It)
    {
        auto* Member=Cast<ATinyCharacter>(It->GetPawn());
        if(!Member||Member->Seat<1||Member->Seat>3||Party[Member->Seat]||
            !Member->GetPlayerState()||!Member->GetPlayerState()->IsABot()){Fail(TEXT("seat"));return;}
        Party[Member->Seat]=Member;
    }
    if(!Party[1]||!Party[2]||!Party[3]||Match->bLobby){Fail(TEXT("roster"));return;}
    if(TimeInGame>1.f&&FMath::FloorToInt(TimeInGame)!=FMath::FloorToInt(TimeInGame-Dt))
    {
        for(auto* PawnCheck:Party)
        {
            const auto* PC=PawnCheck->GetController();
            UE_LOG(LogTemp,Display,TEXT("TD bot sample step=%d seat=%d player=%d tick=%d active=%d pos=%s speed=%.1f"),
                TestStep,PawnCheck->Seat,int(PawnCheck->IsPlayerControlled()),int(PC&&PC->IsActorTickEnabled()),
                int(PawnCheck->CanAct()),*PawnCheck->GetActorLocation().ToString(),PawnCheck->GetVelocity().Size2D());
        }
    }
    if(TestStep==1)
    {
        Place(H,{-5256,1200,96});
        SetControlRotation(FRotator(-11,180,0));
        for(int I=1;I<=3;++I)Place(Party[I],{-6720,660.+240.*I,96});
        Next();return;
    }
    if(TestStep==2)
    {
        for(int I=1;I<=3;++I)
            if(FVector::Dist2D(Party[I]->GetActorLocation(),H->GetActorLocation())>660.)return;
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),TEXT("Party.png")),true,false);
        TestStep=8;TimeInGame=0.f;return;
    }
    if(TestStep==8)
    {
        if(TimeInGame<.3f)return;
        H->Harm(110.f);
        if(!H->IsDown()){Fail(TEXT("injury"));return;}
        TestStep=3;TimeInGame=0.f;return;
    }
    if(TestStep==3)
    {
        if(H->IsDown())return;
        if(H->Health==100.f){Fail(TEXT("respawn instead of rescue"));return;}
        Match->Mission=10;
        Match->Order=TEXT("123");
        Match->Fitted=7;
        Match->Tuned=3;
        Place(H,{-2102,-5430,106});
        for(int I=1;I<=3;++I)Place(Party[I],{-2750.,-5100.+100.*I,106});
        Next();return;
    }
    if(TestStep==4)
    {
        if(TimeInGame<1.2f)return;
        if(Match->ReadyBits||Match->DeliveredMask==7){Fail(TEXT("pulse before host"));return;}
        if(!Mode->Deposit(H)){Fail(TEXT("host pulse"));return;}
        Next();return;
    }
    if(Match->DeliveredMask!=7)return;
    UE_LOG(LogTemp,Display,TEXT("TD bot PASS party=4 lobby limits follow revive pulse"));
    TestStep=-1;
    FPlatformMisc::RequestExit(false);
#endif
}
