#include "HouseLife.h"
#include "KitchenLife.h"
#include "DisasterManager.h"
#include "ResidentKitchen.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace KitchenVisit
{
    const FVector Stops[]={
        {-49550,-10400,3700}, // middle shelf
        {-46400,-10500,3240}, // work surface
        {-41200,-10680,3320}, // inside the pan
        {-43700,-3100,2700},  // place setting
        {-44300,-10178,3256}  // front edge of sink
    };
    const FVector Towel(-42700,-10460,3240);

    // One point on the cycle, whether starting or finishing a transfer.
    int Mount(uint8 Pose,bool& Pick)
    {
        Pick=true;
        switch(Pose)
        {
        case Fetch:return Chilled;
        case PickCounter:return Counter;
        case PickPan:return Pan;
        case Collect:return Table;
        case PickSink:return Sink;
        default:break;
        }
        Pick=false;
        switch(Pose)
        {
        case SetCounter:return Counter;
        case SetPan:return Pan;
        case Serve:return Table;
        case SetSink:return Sink;
        case Stow:return Chilled;
        default:return INDEX_NONE;
        }
    }
}

bool UHouseLife::WantsMeal() const
{
    const auto* Room=Robot()->Kitchen.Get();
    return Room&&Room->IsCooking();
}

void UHouseLife::PlanMeal()
{
    using namespace KitchenVisit;
    FVector At(-40400,4500,0);
    auto Go=[&](FVector P,bool Laden=false,float Speed=3360.f)
    {
        const FVector D=P-At;
        if(D.Size2D()>1.)Visits.Add({P,float(D.Rotation().Yaw),uint8(Laden?Carry:1),
            float(D.Size2D()/(Laden?2210.f:Speed))});
        At=P;
    };
    auto Act=[&](uint8 Pose,float Seconds,float Bearing=-90.f)
    {
        Visits.Add({At,Bearing,Pose,Seconds});
    };
    const FVector Handle(-35500,4480,0),Threshold(-34130,4500,0),Lobby(-30900,3020,0);
    const FVector Freezer(-48920,-7350,0),ColdReach(-49550,-8360,0),Bench(-46400,-8570,0);
    const FVector Hob(-41200,-8620,0),Dial(-41380,-8360,0);
    const FVector SinkSide(-44300,-8580,0),SeatSide(-41850,-5110,0),Chair(-43600,-4970,0);
    // The same approach, handle and doorway are used by living-room errands.
    Go(Handle,false,2750);Act(14,1.65f,0);
    const bool NeedsLight=Night()>.46f&&!Robot()->Kitchen->On(EKitchenDevice::Lamp);
    auto Pendant=[&]()
    {
        if(!NeedsLight)return;
        Go({-36700,-4150,0});
        Act(10,1.65f,0);
        Go(Tile);
    };
    Go(Threshold,false,2220);Go(Lobby);Go(Landing);Go(Entry);Go(Tile);Pendant();Go(Aisle);
    Go(Freezer);Act(OpenFridge,2.54f,-145);
    Go(ColdReach);Act(Fetch,2.12f);
    Go(Bench,true);Act(SetCounter,2.28f);
    Go(Freezer);Act(CloseFridge,2.54f,-145);
    Go({-47160,-7750,0});Act(OpenDrawer,2.02f);Act(Watch,1.42f);Act(CloseDrawer,1.98f);
    Go({-46490,-7690,0});Act(OpenCabinet,2.56f,-145);
    Act(Watch,1.4f,-105);Act(CloseCabinet,2.56f,-145);
    Go(Bench);Act(PickCounter,1.87f);
    Go(Hob,true);Act(SetPan,2.36f);
    Go(Dial);Act(Heat,1.62f);
    Go({-39400,-8430,0});Act(Boil,1.81f);
    Act(Watch,3.28f);Go(Hob);Act(Watch,5.25f);
    Go(Dial);Act(StopHeat,1.6f);
    Go(Hob);Act(PickPan,2.17f);
    // Slide in from the open side of the chair, never through the back.
    Go(SeatSide,true);At=Chair;Act(Sit,1.54f,90);
    Act(Serve,1.79f,90);Act(Eat,12.37f,90);Act(Collect,1.99f,90);
    At=SeatSide;Act(Stand,1.52f,90);
    Go({-41850,-7450,0},true);Go(SinkSide,true);Act(SetSink,2.1f);
    Act(Water,1.73f);Act(Wash,4.82f);Act(StopWater,1.73f);
    Go({-43300,-8560,0});Act(Wipe,4.17f);
    Go(Freezer);Act(OpenFridge,2.54f,-145);
    Go(SinkSide);Act(PickSink,1.9f);
    Go(ColdReach,true);Act(Stow,2.17f);
    Go(Freezer);Act(CloseFridge,2.54f,-145);
    Go(Aisle);Go(Tile);Pendant();Go(Entry);Go(Landing);Go(Lobby);Go(Threshold);Go({-40400,4500,0});
    Act(0,1.28f,180);
    if(DishStop==Chilled)DishEmpty=false;
    UE_LOG(LogTemp,Display,TEXT("TD meal plan nodes=%d"),Visits.Num());
}

void UHouseLife::UseAppliance(uint8 Pose)
{
    using namespace KitchenVisit;
    if(!GetOwner()->HasAuthority())return;
    auto* Room=Robot()->Kitchen.Get();
    if(!Room)return;
    using Device=EKitchenDevice;
    switch(Pose)
    {
    case OpenFridge:case CloseFridge:Room->Set(Device::Fridge,Pose==OpenFridge);break;
    case OpenCabinet:case CloseCabinet:Room->Set(Device::Cabinet,Pose==OpenCabinet);break;
    case OpenDrawer:case CloseDrawer:Room->Set(Device::Drawer,Pose==OpenDrawer);break;
    case Water:case StopWater:Room->Set(Device::Tap,Pose==Water);break;
    case Heat:case StopHeat:Room->Set(Device::Stove,Pose==Heat);break;
    case Boil:Room->Set(Device::Kettle,true);break;
    case Wipe:Room->Cue(EKitchenSound::Rustle,Towel);break;
    case Wash:if(Room->On(Device::Tap))Room->Cue(EKitchenSound::Splash,Stops[Sink]);break;
    case Eat:Room->Cue(EKitchenSound::Dish,Stops[Table]);break;
    default:
        bool Pick;
        const int I=Mount(Pose,Pick);
        if(I!=INDEX_NONE)Room->Cue(EKitchenSound::Dish,Stops[I]);
        break;
    }
}

void UHouseLife::StopMeal()
{
    if(LastRoutine!=KitchenVisit::Routine||!GetOwner()->HasAuthority())return;
    if(auto* Room=Robot()->Kitchen.Get();Room&&Room->IsCooking())
    {
        Room->Set(EKitchenDevice::Tap,false);
        Room->Set(EKitchenDevice::Stove,false);
        Room->Set(EKitchenDevice::Kettle,false);
        Room->FinishCooking();
    }
}

void UHouseLife::FinishMealStep(uint8 Pose)
{
    using namespace KitchenVisit;
    if(!GetOwner()->HasAuthority())return;
    if(Pose==Eat)DishEmpty=true;
    // The kitchen can reverse an obstructed leaf. An open fridge is
    // required for the next tray movement, so give the explorer room.
    if(Pose==OpenFridge)
    {
        auto* Room=Robot()->Kitchen.Get();
        if(Room&&Room->Motion(EKitchenDevice::Fridge)<.94f)
        {
            Visits.Insert(FVisit{OwnerTrip.To,OwnerTrip.Yaw,OpenFridge,2.54f},0);
            Visits.Insert(FVisit{OwnerTrip.To,-122.f,Watch,3.4f},0);
        }
    }
    bool Pick;
    const int I=Mount(Pose,Pick);
    if(I==INDEX_NONE)return;
    DishStop=Pick?uint8(Held):uint8(I);
}

float UHouseLife::MealYaw(double T) const
{
    using namespace KitchenVisit;
    const FHomeTrip& V=OwnerTrip;
    const float A=V.Alpha(T);
    float End=V.Yaw;
    // Follow the arc with the torso to keep the handle near the right shoulder.
    if(V.Pose==OpenFridge||V.Pose==CloseFridge||V.Pose==OpenCabinet||V.Pose==CloseCabinet)
    {
        const bool Opening=V.Pose==OpenFridge||V.Pose==OpenCabinet;
        const float Turn=FMath::SmoothStep(.26f,.7f,A);
        End=FMath::Lerp(-108.f,-181.f,Opening?Turn:1.f-Turn);
    }
    const float Ease=FMath::SmoothStep(0.f,FMath::Min(.55f*V.Seconds,.49f),float(T-V.Start));
    return MealFacing+FMath::FindDeltaAngleDegrees(MealFacing,End)*Ease;
}

void UHouseLife::SetUpMeal()
{
    auto Attach=[this](USceneComponent* Comp,const FVector& Position)
    {
        Comp->SetupAttachment(GetOwner()->GetRootComponent());
        Comp->SetAbsolute(true,true,true);
        Comp->SetWorldLocation(Position);
        Comp->SetCanEverAffectNavigation(false);
        Comp->RegisterComponent();
    };
    const FVector Shelf=KitchenVisit::Stops[KitchenVisit::Chilled];
    // Stable names allow the same movement bases on the server and all peers.
    auto Base=[&](const TCHAR* Name,const FVector& P,const FVector& Half)
    {
        auto* C=NewObject<UBoxComponent>(GetOwner(),FName(Name));
        C->SetNetAddressable();
        C->SetBoxExtent(Half,false);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        C->SetGenerateOverlapEvents(false);
        C->CanCharacterStepUpOn=ECB_Yes;
        Attach(C,P+FVector(0,0,Half.Z));
        MealBases.Add(C);
    };
    Base(TEXT("ServicePorcelain"),Shelf,{245,245,118});
    Base(TEXT("ServiceLinen"),KitchenVisit::Towel,{291,201,34});
    if(GetNetMode()==NM_DedicatedServer)return;
    for(const TCHAR* Name:{TEXT("Ramekin"),TEXT("Pudding"),TEXT("Teaspoon"),TEXT("TeaCloth"),TEXT("Pudding")})
    {
        auto* C=NewObject<UStaticMeshComponent>(GetOwner());
        const FString Path=FString::Printf(TEXT("/Game/KitchenService/SM_%s.SM_%s"),Name,Name);
        C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Attach(C,Shelf);
        Tableware.Add(C);
    }
    // The title screen and isolated checks can suspend household ticks.
    FVector L=FVector::ZeroVector,R=FVector::ZeroVector,Gaze=FVector::ZeroVector;
    float Weight=0.f;
    FQuat Axis=FQuat::Identity;
    MealMotion(Now(),L,R,Weight,Axis,Gaze);
}


void UHouseLife::MealMotion(double T,FVector& Left,FVector& Right,float& Weight,FQuat& Axis,FVector& LookAt)
{
    using namespace KitchenVisit;
    if(MealBases.Num()!=2)return;
    const uint8 Pose=OwnerTrip.Pose;
    const float A=OwnerTrip.Alpha(T);
    const float Yaw=MealYaw(T);
    const FVector Body=OwnerTrip.Point(T);
    const FRotator Facing(0,Yaw,0);
    const FVector Ahead=Facing.Vector(),Across=Facing.RotateVector(FVector::RightVector);
    auto Ease=[A](float Start,float End){return FMath::SmoothStep(Start,End,A);};
    const float Envelope=Ease(.035f,.258f)*(1.f-Ease(.73f,.968f));
    // Wrist relative to the thumb/finger gap in the right-hand HoldRemote
    // shape, measured in the same centimetres as Art/Resident/hands.py.
    auto Grip=[&](const FVector& Spot,FVector Direction,FVector Normal)
    {
        const FQuat Frame=FRotationMatrix::MakeFromXZ(Direction,Normal).ToQuat();
        Right=Spot+Frame.RotateVector(FVector(-11.5,-3.4,2.35)*(6480./178.));
        Axis=Frame*FRotationMatrix::MakeFromXY(FVector(0,1,0),FVector(0,0,-1)).ToQuat();
    };
    auto SetPose=[](USceneComponent* C,const FVector& P,const FRotator& R)
    {
        if(!P.Equals(C->GetComponentLocation(),.01)||!R.Equals(C->GetComponentRotation(),.01))
            C->SetWorldLocationAndRotation(P,R);
    };
    bool Picking;
    const int MountPoint=Mount(Pose,Picking);
    const int Stop=MountPoint!=INDEX_NONE?MountPoint:(DishStop==Held?int(Chilled):int(DishStop));
    const FVector Rest=Stops[Stop];
    const float RestYaw=Stop==Table?180.f:0.f;
    const float SitBlend=Pose==Sit?Ease(.09f,.82f):Pose==Stand?1.f-Ease(.09f,.82f):Seated(Pose)?1.f:0.f;
    const FVector InHands=Body+Ahead*FMath::Lerp(1285.,1190.,double(SitBlend))+
        FVector(0,0,FMath::Lerp(3740.,3050.,double(SitBlend)));
    float LiftAmount=DishStop==Held?1.f:0.f;
    if(MountPoint!=INDEX_NONE)
    {
        // Set the base down before releasing the grip. The vessel clears
        // the pan rim vertically at both ends of the transfer.
        LiftAmount=Picking?Ease(.29f,.88f):1.f-Ease(.17f,.73f);
        Weight=Picking?Ease(.07f,.28f):1.f-Ease(.75f,.97f);
    }
    else if(DishStop==Held)Weight=1.f;
    const double Travel=FMath::SmoothStep(.24,1.,double(LiftAmount));
    FVector Bowl=FMath::Lerp(Rest,InHands,Travel);
    Bowl.Z+=FMath::Sin(LiftAmount*UE_PI)*(Stop==Pan?460.:210.);
    const FRotator Turn(0,RestYaw+FMath::FindDeltaAngleDegrees(RestYaw,Yaw+90.f)*Travel,0);
    FVector Linen=Towel;
    if(Pose==Wash)
    {
        // The front lip remains a safe place to leave the bowl while
        // switching the water on and off.
        if(auto* Room=Robot()->Kitchen.Get();Room&&Room->On(EKitchenDevice::Tap))
        {
            const float R=Ease(.28f,.43f)*(1.f-Ease(.62f,.745f));
            Bowl+=FVector(76.*FMath::Sin(A*37.)*R,-904.*R,166.*R+11.*R*FMath::Sin(A*25.));
            Weight=Envelope;
        }
    }
    if(Dish(Pose)&&Weight>0.f)
    {
        const FVector Side=Turn.Vector();
        Left=Bowl-Side*379.+FVector(0,0,113);
        Grip(Bowl+Side*375.+FVector(0,0,195),Ahead*.66-Across*.75,FVector::UpVector);
        LookAt=Bowl;
    }
    // The plated spoon belongs to the setting until a seated hand picks
    // it up. Sample all four bites from the room clock, including joins.
    double Portion=DishEmpty?0.:1.;
    double Bite=0.;
    FVector Spoon=Bowl+FVector(0,0,58.+111.*Portion);
    FRotator SpoonAngle(DishEmpty?38.:24.,Turn.Yaw+49.,0);
    if(Pose==Eat)
    {
        const double Cycle=FMath::Clamp((A-.12)*4./.76,0.,4.);
        const double Phase=Cycle-FMath::FloorToDouble(Cycle);
        const double Scoop=FMath::SmoothStep(.06,.28,Phase);
        const double Rise=FMath::SmoothStep(.07,.46,Phase)*(1.-FMath::SmoothStep(.57,.92,Phase));
        Bite=Scoop*(1.-FMath::SmoothStep(.45,.54,Phase));
        Portion=1.-.25*(FMath::FloorToDouble(Cycle)+Scoop);
        const FVector Food=Bowl+FVector(0,0,58.+111.*Portion);
        const FVector Lip=Body+Ahead*1192.+FVector(0,0,4166);
        Spoon=FMath::Lerp(Food,Lip,Rise)+FVector(0,0,276.*FMath::Sin(UE_DOUBLE_PI*Rise));
        SpoonAngle=FRotator(FMath::Lerp(38.-14.*Portion,2.,Rise),229.-68.*Rise,0.);
        Grip(Spoon+SpoonAngle.RotateVector(FVector(411,0,61)),Ahead*.52-Across*.85,FVector::UpVector);
        Weight=Ease(.015f,.10f)*(1.f-Ease(.90f,.987f));
        // The face stays registered to the spoon near contact.
        if(Rise<.52)LookAt=Food;
    }
    if(Pose==Wipe)
    {
        const double Push=Ease(.27f,.35f)*(1.f-Ease(.69f,.76f));
        Linen+=FVector(178.*FMath::Sin(A*37.),153.*FMath::Sin(A*23.),0.)*Push;
        Right=Linen+FVector(0,0,148);
        LookAt=Linen;
        Weight=Envelope;
    }
    SetPose(MealBases[0],Bowl+FVector(0,0,118),Turn);
    SetPose(MealBases[1],Linen+FVector(0,0,34),FRotator::ZeroRotator);
    if(Tableware.Num()!=5)return;
    SetPose(Tableware[0],Bowl,Turn);
    const bool FoodLeft=Portion>.01;
    if(Tableware[1]->IsVisible()!=FoodLeft)Tableware[1]->SetVisibility(FoodLeft);
    if(FoodLeft)
    {
        SetPose(Tableware[1],Bowl+FVector(0,0,53),Turn);
        Tableware[1]->SetWorldScale3D(FVector(1.,1.,Portion));
    }
    SetPose(Tableware[2],Spoon,SpoonAngle);
    SetPose(Tableware[3],Linen,FRotator::ZeroRotator);
    if(Tableware[4]->IsVisible()!=(Bite>.01))Tableware[4]->SetVisibility(Bite>.01);
    if(Bite>.01)
    {
        SetPose(Tableware[4],Spoon+SpoonAngle.RotateVector(FVector(0,0,15)),SpoonAngle);
        Tableware[4]->SetWorldScale3D(FVector(.31,.23,.32)*Bite);
    }
    if(Button(Pose)||Pull(Pose))
    {
        const auto* Room=Robot()->Kitchen.Get();
        if(!Room)return;
        using D=EKitchenDevice;
        const D Device=Pose<=CloseFridge?D::Fridge:Pose<=CloseDrawer?D::Drawer:
            Pose<=CloseCabinet?D::Cabinet:Pose==Boil?D::Kettle:Pose<=StopHeat?D::Stove:D::Tap;
        const FVector P=Room->Key(Device);
        LookAt=P;
        if(Button(Pose))
        {
            Right=P+FVector(0,32.-43.*Ease(.255f,.34f)*(1.f-Ease(.46f,.55f)),0);
            Weight=Ease(.06f,.27f)*(1.f-Ease(.45f,.74f));
        }
        else
        {
            Grip(P,(P-Body).GetSafeNormal2D(),Device==D::Fridge?-Across:FVector::UpVector);
            Weight=Envelope;
        }
    }
    if(Pose==Watch)LookAt=Body+Ahead*2200.+FVector(0,0,3100);
}
