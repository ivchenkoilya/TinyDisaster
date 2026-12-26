#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMemory.h"
#include "Misc/Paths.h"

void ATinyController::CheckPlay(float Dt)
{
#if !UE_BUILD_SHIPPING
    static const bool bSmoke=FParse::Param(FCommandLine::Get(),TEXT("TDSmoke"));
    static const bool bShots=FParse::Param(FCommandLine::Get(),TEXT("TDShots"));
    static const bool bLan=FParse::Param(FCommandLine::Get(),TEXT("TDLan"));
    if(!(bSmoke||bShots||bLan))return;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero)return;
    TimeInGame+=Dt;
    const auto Trace=[&]()
    {
        int People=0,Count=0,Gripped=0,Under=0;
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)++People;
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            ++Count;
            if(It->Holder)++Gripped;
            if(It->GetActorLocation().Z< -50)++Under;
        }
        UE_LOG(LogTemp,Display,TEXT("TD check %d mode=%d seat=%d players=%d items=%d held=%d lost=%d hero=%s view=%d"),
            TestStep,int32(GetNetMode()),Hero->Seat,People,Count,Gripped,Under,*Hero->GetActorLocation().ToString(),Hero->bFirstPerson);
    };
    if(bLan)
    {
        if(TimeInGame>2+TestStep*2)
        {
            Trace();
            if(TestStep==4 && IsRoomHost())LaunchRoom();
            if(TestStep==5 && HasAuthority()){SetControlRotation(FRotator(-28,15,0));Hero->Interact();}
            if(TestStep==7 && HasAuthority())Hero->ServerRelease(true);
            if((TestStep==8 && !HasAuthority())||TestStep==11)FPlatformMisc::RequestExit(false);
            ++TestStep;
        }
        return;
    }
    if(bShots)
    {
        auto Capture=[&](const TCHAR* Name)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
        };
        if(TimeInGame>3 && TestStep==0){Trace();Capture(TEXT("Start.png"));TestStep++;}
        if(TimeInGame>5 && TestStep==1){Hero->ToggleView();SetControlRotation(FRotator(-22,19,0));TestStep++;}
        if(TimeInGame>7 && TestStep==2){Capture(TEXT("Cell.png")); TestStep++;}
        if(TimeInGame>9 && TestStep==3)
        {
            Hero->SetActorLocation(FVector(-3115,-5000,112),false,nullptr,ETeleportType::TeleportPhysics);
            SetControlRotation(FRotator(-3,-52,0));TestStep++;
        }
        if(TimeInGame>11 && TestStep==4){Capture(TEXT("Workshop.png"));Trace();TestStep++;}
        if(TimeInGame>13 && TestStep==5)
        {
            Hero->SetActorLocation(FVector(-3640,-2850,100),false,nullptr,ETeleportType::TeleportPhysics);
            Hero->ToggleView(); SetControlRotation(FRotator(8,31,0));Hero->SetActorRotation(FRotator(0,31,0));TestStep++;
        }
        if(TimeInGame>16 && TestStep==6){Capture(TEXT("Room.png"));TestStep++;}
        if(TimeInGame>18 && TestStep==7){ShowScreen(1);TestStep++;}
        if(TimeInGame>20 && TestStep==8){Capture(TEXT("Title.png"));TestStep++;}
        if(TimeInGame>22 && TestStep==9)FPlatformMisc::RequestExit(false);
        return;
    }
    if(TimeInGame>2 && TimeInGame<=12){Duration+=Dt;++Samples;}
    if(TimeInGame>2 && TestStep==0){Trace();SetControlRotation(FRotator(-28,15,0));Hero->Interact();++TestStep;}
    if(TimeInGame>3 && TestStep==1){Trace();Hero->ServerRelease(true);Hero->ToggleView();++TestStep;}
    if(TimeInGame>4 && TestStep==2){Trace();Hero->Jump();++TestStep;}
    if(TimeInGame>4.35f && TestStep==3){Trace();Hero->StopJumping();++TestStep;}
    if(TimeInGame>5.5f && TestStep==4){Hero->Crouch();++TestStep;}
    if(TimeInGame>6 && TestStep==5){Trace();Hero->UnCrouch();Hero->ToggleView();++TestStep;}
    if(TimeInGame>7 && TimeInGame<=10)Hero->AddMovementInput(FVector::ForwardVector,1);
    if(TimeInGame>12 && TestStep==6)
    {
        Trace();
        UE_LOG(LogTemp,Display,TEXT("TD benchmark %d frames %.2f s average %.2f FPS peak_process_mib=%lld"),Samples,Duration,
            Samples/FMath::Max(.01f,Duration),static_cast<long long>(FPlatformMemory::GetStats().PeakUsedPhysical/1048576));
        ++TestStep;
        FPlatformMisc::RequestExit(false);
    }
#endif
}
