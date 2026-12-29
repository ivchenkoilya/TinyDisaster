#include "HouseLife.h"
#if !UE_BUILD_SHIPPING
#include "KitchenLife.h"
#include "DisasterManager.h"
#include "ResidentKitchen.h"
#include "ResidentVisual.h"
#include "TinyController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "UnrealClient.h"

// Development-only observer. No warps, compressed timings or direct device
// changes. -TDKitchenCook requests the itinerary from the kitchen director.
void UHouseLife::CheckMeal(double T)
{
    using namespace KitchenVisit;
    if(MealStarted== -2.)return;
    auto* Room=UKitchenLife::Find(GetWorld());
    if(!Room)return;
    const auto& V=OwnerTrip;
    const uint8 Pose=V.Pose;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD kitchen cook FAIL reason=%s pose=%u place=%u visited=%u at=%s"),
            Why,Pose,DishStop,MealVisited,*V.Point(T).ToString());
        MealStarted=-2.;
        FPlatformMisc::RequestExit(false);
    };
    if(MealStarted<0.)
    {
        MealStarted=T;
        if(MealBases.Num()!=2||Tableware.Num()!=5){Fail(TEXT("service components"));return;}
        for(const auto& C:Tableware)if(!C||!C->GetStaticMesh()){Fail(TEXT("missing asset"));return;}
        // Sample the actual collision scene including the threshold, with
        // the same half extents and heights as the two mobile hazards.
        const FVector West[]={FVector(-5256,7459,0),FVector(-5256,0,0),Landing,Entry,Tile,Aisle,FVector(-48000,-7230,0)};
        for(int I=1;I<int(UE_ARRAY_COUNT(West));++I)
        {
            const FVector Up(0,0,216);
            FCollisionQueryParams Query(SCENE_QUERY_STAT(KitchenLanes),false,I<4?GetOwner():nullptr);
            if(GetWorld()->SweepTestByObjectType(West[I-1]+Up,West[I]+Up,FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(670,670,163)),Query)||
                FurnitureInWay(West[I-1]+Up,West[I]+Up,670.))
            {
                UE_LOG(LogTemp,Display,TEXT("TD kitchen lane blocked leg=%d"),I);
                Fail(TEXT("vacuum lane"));return;
            }
            if(I>=2&&!CatPath(West[I-1],West[I])){Fail(TEXT("cat lane"));return;}
        }
    }
    if(T-MealStarted>152.){Fail(TEXT("timeout"));return;}
    const float A=V.Alpha(T);
    if(MealChecked!=V.Start)
    {
        if(MealError>.01)UE_LOG(LogTemp,Display,TEXT("TD kitchen contact previous_pose=%d max_error=%.1f"),MealPicture&127,MealError);
        MealPicture=Pose;MealError=0.;
        MealChecked=V.Start;
        if((Pose==1||Pose==Carry)&&(OnRoute(V.To)||OnRoute(V.From)))
        {
            const FVector Up(0,0,3155);
            if(GetWorld()->SweepTestByObjectType(V.From+Up,V.To+Up,FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeBox(FVector(480,480,3045))))
            {Fail(TEXT("resident lane"));return;}
        }
    }
    if(ResidentArt)MealError=FMath::Max(MealError,ResidentArt->ContactError);
    if(Pose==Carry&&DishStop!=Held){Fail(TEXT("missing load"));return;}
    if(FVector::Dist(Tableware[0]->GetComponentLocation()+FVector(0,0,118),MealBases[0]->GetComponentLocation())>1.)
    {Fail(TEXT("tray lost collision"));return;}
    if(Action(Pose)&&A>.76f)
    {
        using D=EKitchenDevice;
        if(((Pose==OpenFridge||Pose==CloseFridge)&&Room->On(D::Fridge)!=(Pose==OpenFridge))||
           ((Pose==OpenDrawer||Pose==CloseDrawer)&&Room->On(D::Drawer)!=(Pose==OpenDrawer))||
           ((Pose==OpenCabinet||Pose==CloseCabinet)&&Room->On(D::Cabinet)!=(Pose==OpenCabinet))||
           ((Pose==Heat||Pose==StopHeat)&&Room->On(D::Stove)!=(Pose==Heat))||
           ((Pose==Water||Pose==Wash||Pose==StopWater)&&Room->On(D::Tap)!=(Pose!=StopWater))||
           (Pose==Boil&&!Room->On(D::Kettle))||(Pose==Eat&&DishStop!=Table))
        {Fail(TEXT("device or serving mismatch"));return;}
        MealVisited|=1u<<(Pose-OpenFridge);
    }
    if(MealVisited&&!Present())
    {
        constexpr uint32 All=(1u<<(Watch-OpenFridge+1))-1;
        if(MealVisited!=All||!DishEmpty||DishStop!=Chilled||Room->IsCooking()||
           Room->On(EKitchenDevice::Stove)||Room->On(EKitchenDevice::Tap))
        {Fail(TEXT("unfinished itinerary"));return;}
        UE_LOG(LogTemp,Display,TEXT("TD kitchen cook PASS visits=%u empty=1 stowed=1 lanes=3 seconds=%.2f"),MealVisited,T-MealStarted);
        MealStarted=-2.;
        FPlatformMisc::RequestExit(false);
        return;
    }
    static const bool Render=FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    if(!Render)return;
    auto* PC=Cast<ATinyController>(GetWorld()->GetFirstPlayerController());
    if(!PC)return;
    PC->SkipIntro();
    const TCHAR* Frame=nullptr;
    FVector Eye,Focus;
    float Moment=.54f;
    switch(Pose)
    {
    case Fetch:Eye={-50730,-11870,4680};Focus={-49230,-9790,4360};Frame=TEXT("Breakfast");Moment=.34f;break;
    case OpenDrawer:Eye={-42500,-6630,3720};Focus={-47000,-8460,3170};Frame=TEXT("Drawer");break;
    case Heat:Eye={-37300,-9290,4130};Focus={-41100,-9710,3690};Frame=TEXT("Induction");Moment=.36f;break;
    case Eat:Eye={-46800,-1980,3660};Focus={-43600,-4110,3660};Frame=TEXT("Supper");Moment=.375f;break;
    case Wash:Eye={-47600,-8720,4540};Focus={-44300,-10300,3780};Frame=TEXT("Rinse");break;
    default:return;
    }
    if(!MealCamera.IsValid())
    {
        MealCamera=GetWorld()->SpawnActor<ACameraActor>();
        if(!MealCamera.IsValid())return;
        MealCamera->GetCameraComponent()->bConstrainAspectRatio=false;
        MealCamera->GetCameraComponent()->SetFieldOfView(65.f);
    }
    MealCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
    if(PC->GetViewTarget()!=MealCamera.Get())PC->SetViewTarget(MealCamera.Get());
    if(MealPicture==Pose&&A>=Moment)
    {
        const FString Name=FString::Printf(TEXT("Kitchen%s.png"),Frame);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots"),Name),false,false);
        MealPicture|=128;
    }
}

// Start a westbound patrol. The robot undocks once the cat reaches the
// work triangle. Both agents still choose and validate every normal step.
void UHouseLife::CheckTransit(double T)
{
    auto& C=Transit;
    if(C.Start== -2.)return;
    const FVector P=Cat.Point(T),R=Robot()->GetActorLocation();
    if(C.Start<0.)
    {
        C.Start=C.Last=T;
        C.CatAt=P;C.RobotAt=R;
        NextVisit=NextEvent=QuietUntil=T+250.;
        NextPatrol=T+250.;
        bKitchenBound=true;
        SetCat(0,P,.25f,Cat.Yaw);
        return;
    }
    const double Elapsed=T-C.Start;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("TD kitchen transit FAIL reason=%s mask=%d cat=%s vacuum=%s time=%.1f"),
               Why,C.Mask,*P.ToString(),*R.ToString(),Elapsed);
        C.Start=-2.;FPlatformMisc::RequestExit(false);
    };
    if(Elapsed>215.){Fail(TEXT("timeout"));return;}
    if(FVector::Dist2D(C.CatAt,P)>3100.*(T-C.Last)+5.||FVector::Dist2D(C.RobotAt,R)>1400.*(T-C.Last)+5.)
    {Fail(TEXT("position discontinuity"));return;}
    C.CatAt=P;C.RobotAt=R;C.Last=T;
    const uint8 Before=C.Mask;
    if(P.X< -45400.&&!(C.Mask&1))
    {
        C.Mask|=1;
        Robot()->StartWarning(5.f);
    }
    if((C.Mask&1)&&P.X> -31000.)C.Mask|=2;
    if(R.X< -45400.)C.Mask|=4;
    if((C.Mask&4)&&Robot()->Phase==EDisasterPhase::Docked&&R.X> -5500.)C.Mask|=8;
    if(Before!=C.Mask)
        UE_LOG(LogTemp,Display,TEXT("TD kitchen transit mask=%d cat=%s vacuum=%s time=%.1f"),
            C.Mask,*P.ToString(),*R.ToString(),Elapsed);
    if(C.Mask==15)
    {
        UE_LOG(LogTemp,Display,TEXT("TD kitchen transit PASS cat return=1 vacuum docked=1 seconds=%.2f"),Elapsed);
        C.Start=-2.;FPlatformMisc::RequestExit(false);
    }
}
#endif
