#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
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
    static const bool bFoot=FParse::Param(FCommandLine::Get(),TEXT("TDFooting"));
    static const bool bFraming=FParse::Param(FCommandLine::Get(),TEXT("TDFrame"));
    if(!(bSmoke||bShots||bLan||bFoot||bFraming))return;
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    if(!Hero)return;
    // Start the pickup sequence only once the slowest client has loaded
    // the level and sent its identity. Use the replicated lobby transition
    // as a common start signal. Slow launches cannot miss the hold interval.
    if(bLan&&TestStep==0)
    {
        auto* State=GetWorld()->GetGameState<ATinyState>();
        if(!State)return;
        if(State->bLobby&&HasAuthority())
        {
            int Expected=4,Ready=0;
            FParse::Value(FCommandLine::Get(),TEXT("TDPlayers="),Expected);
            for(FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator();It;++It)
                if(auto* PC=Cast<ATinyController>(It->Get());PC&&PC->Visitor.IsValid()&&PC->GetPawn())++Ready;
            if(Ready==Expected)LaunchRoom();
        }
        if(State->bLobby||State->StartedAt<=0.)return;
    }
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
    auto FaceCell=[&]()
    {
        Hero->SetActorLocation(FVector(-5256,-3255,94),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-31,24,0));
        Hero->SetActorRotation(FRotator(0,24,0));
    };
    if(bFoot)
    {
        // Drop onto a stationary prop and measure the camera at rest.
        static const TCHAR* Cases[]={TEXT("Dice"),TEXT("BottleCap"),TEXT("Battery"),TEXT("Button"),TEXT("Cork")};
        static double Minimum=0,Maximum=0,LowZ=0,HighZ=0;
        static int Grounded=0;
        if(TimeInGame<1)return;
        const float Elapsed=TimeInGame-1.f-3.5f*(TestStep/2);
        const TCHAR* Case=Cases[TestStep/2];
        if(TestStep%2==0)
        {
            for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
            {
                if(It->Model!=Case)continue;
                Hero->GetCharacterMovement()->StopMovementImmediately();
                Hero->SetActorLocation(It->GetActorLocation()+FVector(0,0,185),false,nullptr,ETeleportType::TeleportPhysics);
                break;
            }
            Minimum=LowZ=1.e10; Maximum=HighZ=-1.e10;
            Samples=Grounded=0;TestStep++;
        }
        if(Elapsed>1.75f)
        {
            ++Samples;
            if(Hero->GetCharacterMovement()->IsMovingOnGround())++Grounded;
            const double Eye=Hero->Camera->GetComponentLocation().Z;
            const double H=Hero->GetActorLocation().Z;
            Minimum=FMath::Min(Eye,Minimum); Maximum=FMath::Max(Eye,Maximum);
            LowZ=FMath::Min(H,LowZ); HighZ=FMath::Max(H,HighZ);
        }
        if(Elapsed>3.5f)
        {
            UE_LOG(LogTemp,Display,TEXT("TD footing %s grounded=%d/%d eye_range=%.4f body_range=%.4f height=%.2f"),
                Case,Grounded,Samples,Maximum-Minimum,HighZ-LowZ,HighZ);
            if(++TestStep>=2*UE_ARRAY_COUNT(Cases)){Trace();TestStep=0;FPlatformMisc::RequestExit(false);}
        }
        return;
    }
    if(bLan)
    {
        if(TimeInGame>2+TestStep*2)
        {
            Trace();
            if(TestStep==4 && IsRoomHost())FaceCell();
            if(TestStep==5 && HasAuthority())Hero->Interact();
            if(TestStep==7 && HasAuthority())Hero->ServerRelease(true);
            if((TestStep==8 && !HasAuthority())||TestStep==11)FPlatformMisc::RequestExit(false);
            ++TestStep;
        }
        return;
    }
    if(bShots||bFraming)
    {
        auto Capture=[&](const TCHAR* Name)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
        };
        if(bFraming)
        {
            struct FSpot{double X,Y,Pitch,Yaw;};
            static const FSpot Spots[]={{-.96,-1.51,3,17},{-1.05,-1.225,3,18},{-1.03,-1.112,3,21},
                {-.95,-1.055,2.6,20},{-.87,-1.033,2.5,17},{-.925,-1.145,3.3,16}};
            if(TimeInGame>2.5+TestStep*.95)
            {
                if(TestStep>=2*UE_ARRAY_COUNT(Spots)){FPlatformMisc::RequestExit(false);return;}
                const auto& S=Spots[TestStep/2];
                if(TestStep%2)Capture(*FString::Printf(TEXT("Pose%d.png"),TestStep/2));
                else
                {
                    Hero->SetActorLocation(FVector(3600*S.Y,3600*S.X,96),false,nullptr,ETeleportType::TeleportPhysics);
                    SetControlRotation(FRotator(S.Pitch,S.Yaw,0));
                    Hero->SetActorRotation(FRotator(0,S.Yaw,0));
                }
                ++TestStep;
            }
            return;
        }
        if(TimeInGame>3 && TestStep==0){Trace();Capture(TEXT("Start.png"));TestStep++;}
        if(TimeInGame>5 && TestStep==1){Hero->ToggleView();FaceCell();TestStep++;}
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
        if(TimeInGame>21 && TestStep==9)
        {
            ShowScreen(0);FaceCell();Hero->Interact();TestStep++;
        }
        if(TimeInGame>22 && TestStep==10)
        {
            SetControlRotation(FRotator(-5,11,0));Hero->Crouch();
            auto* SideCamera=GetWorld()->SpawnActor<ACameraActor>(Hero->GetActorLocation()+FVector(230,308,28),FRotator(-9,-124,0));
            SideCamera->GetCameraComponent()->SetFieldOfView(62);
            SetViewTarget(SideCamera);TestStep++;
        }
        if(TimeInGame>23 && TestStep==11){Capture(TEXT("Carry.png"));Trace();Hero->UnCrouch();TestStep++;}
        if(TimeInGame>24 && TestStep==12)
        {
            Hero->ServerRelease(false);
            SetViewTarget(Hero);
            Hero->SetActorLocation(FVector(-2487,-4530,94),false,nullptr,ETeleportType::TeleportPhysics);
            SetControlRotation(FRotator(1,-35,0));TestStep++;
        }
        if(TestStep==13 && TimeInGame<24.43f)Hero->AddMovementInput(FVector(0,-1,0),1);
        if(TimeInGame>24.44f && TestStep==13){Capture(TEXT("Fringe.png"));Trace();TestStep++;}
        if(TimeInGame>26 && TestStep==14)FPlatformMisc::RequestExit(false);
        return;
    }
    if(TimeInGame>2 && TimeInGame<=12){Duration+=Dt;++Samples;}
    if(TimeInGame>2 && TestStep==0){Trace();FaceCell();Hero->Interact();++TestStep;}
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
