#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Development-only standalone traversal and delivery regression. Warp only
// between locations. Targeting, carrying, climbing and deposits use gameplay.
void ATinyController::CheckChaos(float Dt)
{
#if !UE_BUILD_SHIPPING
    if(GetNetMode()!=NM_Standalone || !IsLocalController())return;
    TimeInGame+=Dt;
    if(TimeInGame>14.f)
    {
        UE_LOG(LogTemp,Error,TEXT("TD chaos timeout step=%d"),TestStep);
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto* Hero=Cast<ATinyCharacter>(GetPawn());
    auto* Match=GetWorld()->GetGameState<ATinyState>();
    if(!Hero||!Match||!Hero->Climb)return;
    auto* Move=Hero->GetCharacterMovement();
    const auto Advance=[&](){++TestStep;TimeInGame=0;};
    const auto Capture=[&](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),true,false);
        UE_LOG(LogTemp,Display,TEXT("TD chaos shot=%s hero=%s first=%d mask=%u"),Name,
            *Hero->GetActorLocation().ToString(),int(Hero->bFirstPerson),unsigned(Match->DeliveredMask));
    };
    const auto Warp=[&](FVector Point,double Pitch,double Yaw,bool First)
    {
        if(First!=Hero->bFirstPerson)Hero->ToggleView();
        Move->StopMovementImmediately();
        Hero->SetActorLocationAndRotation(Point,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        SetControlRotation(FRotator(Pitch,Yaw,0));
    };
    if(TestStep==0)
    {
        if(TimeInGame<3.f)return;
        Capture(TEXT("Hideout.png"));
        Samples=0;
        Advance();
        return;
    }
    // Grounded views. All screenshots use the player's actual camera.
    struct FViewSpot { FVector P; double Pitch,Yaw; bool First; const TCHAR* File; };
    static const FViewSpot Spots[]={
        {{-3924,-3780,96},2.5,20,false,TEXT("Start.png")},
        {{-6012,-1944,94},11.,166.,true,TEXT("Wide.png")},
        {{-9378,1332,94},16.,93.,true,TEXT("Library.png")},
        {{-15181,-2016,94},17.,115.,true,TEXT("Study.png")},
        {{-15480,2016,94},12.,-112.,true,TEXT("Reading.png")},
        {{-14868,2286,94},19.,110.,true,TEXT("DeskLadder.png")}
    };
    constexpr int32 RouteStep=1+2*int32(UE_ARRAY_COUNT(Spots));
    if(TestStep<RouteStep)
    {
        const auto& Spot=Spots[(TestStep-1)/2];
        if(TestStep%2)Warp(Spot.P,Spot.Pitch,Spot.Yaw,Spot.First);
        else
        {
            if(TimeInGame<1.65f)return;
            Capture(Spot.File);
        }
        Advance();
        return;
    }

    struct FCheckRoute
    {
        const TCHAR* Label;
        FVector Base;
        double Yaw,Floor,Midpoint;
        bool Mantle;
    };
    static const FCheckRoute Routes[]={
        {TEXT("table"),{-1047.6,-1710,126.4},0,1350,1.84,false},
        {TEXT("tv"),{-1105,6267,94},90,1976.4,2.75,false},
        {TEXT("desk"),{-15804,3694,94},90,2835,3.67,false},
        {TEXT("book"),{-8640,3153,94},90,201.6,.24,true},
        {TEXT("shelf"),{-8640,5841,1302},90,1410.76,.24,true},
        {TEXT("sofa"),{-212,-4630,1558},-90,1610,.24,true},
        {TEXT("armchair"),{-18025,-3498,1345},-90,1412,.24,true}
    };
    constexpr int32 ItemStep=RouteStep+4*int32(UE_ARRAY_COUNT(Routes));
    if(TestStep<ItemStep)
    {
        const auto& Route=Routes[(TestStep-RouteStep)/4];
        switch((TestStep-RouteStep)%4)
        {
        case 0:
            Warp(Route.Base,Route.Mantle?0.:13.,Route.Yaw,false);
            break;
        case 1:
            if(TimeInGame<.44f)return;
            if(Route.Mantle)Hero->Climb->TryMantle();
            else Hero->Climb->ServerDrive(1);
            UE_LOG(LogTemp,Display,TEXT("TD chaos route=%s start_z=%.2f active=%d"),
                Route.Label,Hero->GetActorLocation().Z,int(Hero->Climb->IsClimbing()));
            if(Hero->Climb->IsClimbing())Samples|=1<<((TestStep-RouteStep)/4+8);
            break;
        case 2:
            if(Hero->Climb->IsClimbing() && TimeInGame<Route.Midpoint)return;
            if(!Route.Mantle && Hero->Climb->IsClimbing())
                Capture(*FString::Printf(TEXT("Climb_%s.png"),Route.Label));
            break;
        case 3:
            if(Hero->Climb->IsClimbing())
            {
                if(TimeInGame<9)return;
                Hero->Climb->Cancel();
            }
            if(TimeInGame<.35f || (!Move->IsMovingOnGround() && TimeInGame<6))return;
            {
                const double EndZ=Hero->GetActorLocation().Z;
                const bool Passed=FMath::Abs(EndZ-Route.Floor-92.)<23. && Move->IsMovingOnGround();
                if(Passed)Samples|=1<<((TestStep-RouteStep)/4);
                UE_LOG(LogTemp,Display,TEXT("TD chaos route=%s end_z=%.2f active=%d pass=%d pos=%s"),
                    Route.Label,EndZ,int(Hero->Climb->IsClimbing()),int(Passed),*Hero->GetActorLocation().ToString());
                if(Passed && !Route.Mantle)Capture(*FString::Printf(TEXT("Top_%s.png"),Route.Label));
            }
            break;
        }
        Advance();
        return;
    }
    if(TestStep<ItemStep+15)
    {
        const int32 Part=(TestStep-ItemStep)/5+1;
        const int32 LiftBit=1<<(Part-1);
        ATinyItem* Piece=nullptr;
        for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
        {
            if(It->MissionPart==Part){Piece=*It;break;}
        }
        switch((TestStep-ItemStep)%5)
        {
        case 0:
        {
            if(!Piece)
            {
                UE_LOG(LogTemp,Error,TEXT("TD chaos missing part=%d"),Part);
                TestStep+=4;
                break;
            }
            // Select a standing spot on a real supporting surface. Reject positions
            // behind furniture or within the rigid body of any other prop.
            const FVector P=Piece->GetActorLocation();
            const auto* Capsule=Hero->GetCapsuleComponent();
            const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
            FCollisionQueryParams IgnoreSelf(SCENE_QUERY_STAT(TDApproach),true,Hero);
            const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
            bool Found=false;
            for(double Radius:{147.,178.,110.})
            {
                for(int32 I=0;I<16;++I)
                {
                    const FVector Probe=P+FRotator(0,I*22.5,0).Vector()*Radius;
                    FHitResult Floor;
                    if(!GetWorld()->LineTraceSingleByObjectType(Floor,Probe+FVector(0,0,67),Probe-FVector(0,0,105),Solid,IgnoreSelf))continue;
                    if(!Move->IsWalkable(Floor))continue;
                    const FVector Stand=Floor.ImpactPoint+FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+4.);
                    if(GetWorld()->OverlapBlockingTestByChannel(Stand,FQuat::Identity,ECC_Pawn,Shape,IgnoreSelf))continue;
                    const FVector Eyes=Stand+FVector(0,0,68);
                    FHitResult Sight;
                    if(GetWorld()->LineTraceSingleByChannel(Sight,Eyes,P,ECC_Visibility,IgnoreSelf) && Sight.GetActor()!=Piece)continue;
                    const FRotator Aim=(P-Eyes).Rotation();
                    Warp(Stand,Aim.Pitch,Aim.Yaw,true);
                    Found=true;
                    break;
                }
                if(Found)break;
            }
            UE_LOG(LogTemp,Display,TEXT("TD chaos part=%d approach=%d pos=%s"),Part,int(Found),*P.ToString());
            if(!Found)TestStep+=4;
            break;
        }
        case 1:
            if(TimeInGame<.62f || (!Move->IsMovingOnGround()&&TimeInGame<1.2f))return;
            if(Piece)SetControlRotation((Piece->GetActorLocation()-Hero->GetPawnViewLocation()).Rotation());
            if(Piece && Hero->Target()==Piece && Move->IsMovingOnGround() && !Hero->Carry)
            {
                Capture(*FString::Printf(TEXT("Component%d.png"),Part));
                Hero->Interact();
            }
            UE_LOG(LogTemp,Display,TEXT("TD chaos part=%d pickup=%d hero=%s"),Part,int(Piece && Hero->Carry==Piece),*Hero->GetActorLocation().ToString());
            break;
        case 2:
            if(TimeInGame<.93f)return;
            if(!Hero->Carry || Hero->Carry->MissionPart!=Part)
            {
                UE_LOG(LogTemp,Error,TEXT("TD chaos failed to grasp part=%d"),Part);
                TestStep+=2;
                break;
            }
            Warp(FVector(-2102,-5430,106),-19.,-90.,true);
            break;
        case 3:
            if(TimeInGame<.75f)return;
            if(Hero->Carry)Hero->Interact();
            break;
        case 4:
            if(TimeInGame<.5f)return;
            UE_LOG(LogTemp,Display,TEXT("TD chaos part=%d delivered=%d mask=%u carry=%d"),Part,
                int((Match->DeliveredMask&LiftBit)!=0),unsigned(Match->DeliveredMask),int(Hero->Carry!=nullptr));
            if(Match->DeliveredMask==7)Samples|=65536;
            break;
        }
        Advance();
        return;
    }
    if(TestStep==ItemStep+15)
    {
        if(TimeInGame<1.3f)return;
        Capture(TEXT("Expedition.png"));
        Advance();
        return;
    }
    if(TestStep==ItemStep+16)
    {
        if(TimeInGame<.8f)return;
        if(Match->DeliveredMask==7)Hero->ServerReplay();
        Advance();
        return;
    }
    if(TimeInGame<1.4f)return;
    int32 Fresh=0,Count=0;
    for(TActorIterator<ATinyItem> It(GetWorld());It;++It)
    {
        if(It->MissionPart>=1 && It->MissionPart<=3 && !It->Holder)
        {
            Fresh|=1<<(It->MissionPart-1);
            ++Count;
        }
    }
    constexpr int32 RoutesMask=(1<<UE_ARRAY_COUNT(Routes))-1;
    const bool Reset=(Samples&65536)!=0 && Match->DeliveredMask==0 && Fresh==7 && Count==3 && !Hero->Carry;
    UE_LOG(LogTemp,Display,TEXT("TD chaos summary starts=%d exits=%d victory=%d mask=%u fresh=%d count=%d replay=%d pass=%d"),
        (Samples>>8)&255,Samples&255,int((Samples&65536)!=0),unsigned(Match->DeliveredMask),Fresh,Count,int(Reset),
        int(Reset && (Samples&65535)==(RoutesMask|(RoutesMask<<8))));
    FPlatformMisc::RequestExit(false);
#endif
}
