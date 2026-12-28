#include "DisasterManager.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TinyCharacter.h"
#include "TinyClimb.h"

// Fixed collision in a sealed pocket of the apartment. Only the contact
// latches replicate. Rotor, draft and dust animation use the server clock.
FVector ADisasterManager::BinOrigin(){return FVector(16000,0,1600);}
FVector ADisasterManager::BinSpawn(int Slot){return BinOrigin()+FVector(-960,114*(Slot*2-3),103);}
FVector ADisasterManager::ContactPoint(int Index){return BinOrigin()+FVector(400.,548.,0.)*(Index?1.:-1.)+FVector(0,0,14);}
FVector ADisasterManager::VentPoint(){return BinOrigin()+FVector(1260,0,125);}
float ADisasterManager::DraftPulse() const
{
    return FMath::Square(FMath::Max(0.f,float(FMath::Sin(Clock()*2.12))));
}

void ADisasterManager::OnRep_Contacts()
{
    if(BinGate)BinGate->SetCollisionEnabled(Contacts==3?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
    for(int I=0;I<Indicators.Num();++I)
        Indicators[I]->SetVisibility(I<2?!(Contacts&(1<<I)):Contacts==3);
}

void ADisasterManager::SimulateChamber(float Dt)
{
    bool Pressed[2]={false,false};
    const double Wave=DraftPulse();
    for(int I=Passengers.Num()-1;I>=0;--I)
    {
        const auto& Seat=Passengers[I];
        auto* Hero=Seat.Hero.Get();
        if(!IsValid(Hero)||!Hero->GetController()){Release(I);continue;}
        auto* Move=Hero->GetCharacterMovement();
        const FVector Position=Hero->GetActorLocation();
        const FVector Local=Position-BinOrigin();
        if(Contacts==3&&Local.X>1155.&&FMath::Abs(Local.Y)<188.&&Local.Z<302.)
        {
            UE_LOG(LogTemp,Display,TEXT("TD cyclone vent seat=%d"),int(Hero->Seat));
            Release(I);continue;
        }
        // Falling out of the shell or bypassing a closed gate cannot
        // advance the objective. Return to the intake, preserving latches.
        if(FMath::Abs(Local.X)>1450.||FMath::Abs(Local.Y)>920.||Local.Z<0.||Local.Z>1350.||
           (Contacts!=3&&Local.X>1120.&&FMath::Abs(Local.Y)<200.))
        {
            if(Hero->Climb->IsClimbing())Hero->Climb->Cancel();
            const FVector Spawn=BinSpawn(Seat.Position);
            Hero->SetActorLocation(Spawn,false,nullptr,ETeleportType::TeleportPhysics);
            Move->StopMovementImmediately();Move->SetMovementMode(MOVE_Falling);
            Hero->ClientVacuumSeat(Seat.Position,Spawn);continue;
        }
        bool Safe=false;
        for(int Pad=0;Pad<2;++Pad)
        {
            if(FVector::DistSquared2D(Position,ContactPoint(Pad))>FMath::Square(147.)||Local.Z>139.)continue;
            Safe=true;
            if(Move->IsMovingOnGround()&&Hero->CanAct()&&Move->Velocity.SizeSquared2D()<FMath::Square(150.))Pressed[Pad]=true;
        }
        if(Safe||!Hero->CanAct()||Local.X>890.)continue;
        // The two compressed jets fight movement into the outlet.
        // A low stance shelters behind the ribs. Send bounded impulses
        // per sub-step, never a transform correction for the draft.
        const double Jet=FMath::Clamp(1.-FMath::Abs(Local.Y)/465.,0.,1.);
        const double Force=(175.+Wave*(630.+Jet*1720.))*(Hero->bIsCrouched?.11:1.);
        const FVector Flow=FVector(-.74,.75*FMath::Sin(Clock()*3.4+Local.X*.003),0.).GetSafeNormal();
        if(FVector::DotProduct(Move->Velocity,Flow)<340.)Move->AddImpulse(Flow*(Force*Dt),true);
    }
    for(int Pad=0;Pad<2;++Pad)
    {
        if(Contacts&(1<<Pad))continue;
        Dwell[Pad]=Pressed[Pad]?Dwell[Pad]+Dt:0.f;
        if(Dwell[Pad]<.35f)continue;
        Contacts|=uint8(1<<Pad);
        OnRep_Contacts();ForceNetUpdate();
        UE_LOG(LogTemp,Display,TEXT("TD cyclone latched pad=%d mask=%d"),Pad,int(Contacts));
    }
}

// A tiny visibility graph in bin coordinates. Bots and unattended clients
// only get a movement direction. They still have to travel and press pads.
FVector ADisasterManager::ChamberDirection(const ATinyCharacter* Hero,bool VentOnly) const
{
    const FVector P=Hero->GetActorLocation()-BinOrigin();
    const bool Out=VentOnly||Contacts==3;
    const int Pad=Contacts==1||(Contacts==0&&Passengers.Num()>1&&Hero->Seat%2)?1:0;
    const FVector DestinationPoint=(Out?VentPoint():ContactPoint(Pad))-BinOrigin();
    if(!Out&&FVector::Dist2D(P,DestinationPoint)<68.)return FVector::ZeroVector;
    const FVector Nodes[]={{P.X,P.Y,0.},{-830,-465,0},{-830,465,0},{0,-431,0},{0,431,0},
        {830,-465,0},{830,465,0},{948,0,0},{DestinationPoint.X,DestinationPoint.Y,0.}};
    constexpr int Count=UE_ARRAY_COUNT(Nodes);
    double Cost[Count];
    bool Visited[Count]={};
    int Parent[Count]={};
    for(double& C:Cost)C=UE_BIG_NUMBER;
    Cost[Count-1]=0.;
    for(int K=0;K<Count;++K)
    {
        int A=INDEX_NONE;
        for(int I=0;I<Count;++I)if(!Visited[I]&&(A<0||Cost[I]<Cost[A]))A=I;
        if(A<=0||Cost[A]>=UE_BIG_NUMBER)break;
        Visited[A]=true;
        for(int B=0;B<Count;++B)
        {
            if(Visited[B])continue;
            const FVector D=Nodes[B]-Nodes[A];
            if(Cost[A]+D.Size()>=Cost[B])continue;
            bool Free=true;
            for(int Side:{-1,1})
            {
                const FVector C(Side*400.,0,0);
                const FVector Extent(263,305,50);
                if(FMath::LineBoxIntersection(FBox(C-Extent,C+Extent),Nodes[A],Nodes[B],D))Free=false;
            }
            if(A==Count-1&&Out&&FMath::Abs(Nodes[B].Y)>160.)Free=false;
            if(Free){Cost[B]=Cost[A]+D.Size();Parent[B]=A;}
        }
    }
    if(!Parent[0])
    {
        // Pushed against the guard: retreat out of its clearance margin.
        const double Side=P.X<0.?-1.:1.;
        const FVector C(Side*400.,0.,0.);
        return (Nodes[0]-C).GetSafeNormal2D();
    }
    return (Nodes[Parent[0]]-Nodes[0]).GetSafeNormal2D();
}

void ADisasterManager::BuildChamber()
{
    const FVector Base=BinOrigin();
    int32 ShapeIndex=0;
    auto Block=[&](FVector At,FVector Size)
    {
        // These supports are fixed in world space, even while the robot
        // moves. CharacterMovement needs identical base IDs on every peer.
        const FName ShapeName(*FString::Printf(TEXT("CycloneSupport_%d"),ShapeIndex++));
        auto* B=NewObject<UBoxComponent>(this,ShapeName);
        B->SetNetAddressable();
        B->SetMobility(EComponentMobility::Static);
        B->SetWorldLocation(Base+At);
        B->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        B->InitBoxExtent(Size*.5);
        B->SetCanEverAffectNavigation(false);
        B->SetGenerateOverlapEvents(false);
        B->RegisterComponent();
        return B;
    };
    Block({0,0,-30},{2940,1850,60});
    Block({0,0,1240},{2940,1850,80});
    Block({-1420,0,590},{80,1850,1290});
    Block({1420,0,590},{80,1850,1290});
    Block({1250,0,813},{290,1850,900});
    BinGate=Block({1100,0,180},{38,430,365});
    for(int S:{-1,1})
    {
        Block({0,880.*S,590},{2940,70,1290});
        Block({1250,561.*S,190},{290,696,390});
        Block({400.*S,0,253},{370,436,506});
        Block(ContactPoint(S>0)-Base-FVector(0,0,7),{273,273,14});
    }
    OnRep_Contacts();
    if(GetNetMode()==NM_DedicatedServer)return;
    UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Drum=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Batch=[&](UStaticMesh* Mesh,const TCHAR* Finish,FVector Pivot=FVector::ZeroVector)
    {
        auto* M=NewObject<UInstancedStaticMeshComponent>(this);
        M->SetWorldLocation(Base+Pivot);
        M->SetStaticMesh(Mesh);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCanEverAffectNavigation(false);
        M->SetGenerateOverlapEvents(false);
        M->SetCastShadow(false);
        if(Finish)M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,
            *FString::Printf(TEXT("/Game/Surfaces/M_%s.M_%s"),Finish,Finish)));
        M->RegisterComponent();
        return M;
    };
    auto Put=[](UInstancedStaticMeshComponent* M,FVector P,FVector Size,FRotator Rot=FRotator::ZeroRotator)
    {
        M->AddInstance(FTransform(Rot,P,Size*.01));
    };
    auto* Iron=Batch(Cube,TEXT("Steel"));
    auto* Dark=Batch(Cube,TEXT("Rubber"));
    auto* Copper=Batch(Cube,TEXT("Brass"));
    auto* Tube=Batch(Drum,TEXT("Steel"));
    auto* Rim=Batch(Drum,TEXT("Obsidian"));
    auto* Bolt=Batch(Drum,TEXT("Brass"));
    auto* Glow=Batch(Cube,TEXT("Bulb"));
    auto* Pleat=Batch(Cube,TEXT("Canvas"));
    Put(Dark,{0,0,-29},{2880,1800,58});
    Put(Dark,{0,0,1225},{2880,1800,50});
    for(int I=-15;I<=15;++I)
    {
        Put(Iron,{90.*I,0,-7},{86,1730,16});
        for(int S:{-1,1})Put(Dark,{90.*I,S*333.,1},{50,120,2});
    }
    for(int S:{-1,1})
    {
        Put(Dark,{0,S*885.,600},{2900,80,1230});
        Put(Dark,{S*1410.,0,600},{66,1800,1230});
        // Continuous octagonal duct facets above both service lanes.
        for(int I=0;I<8;++I)
        {
            const double A=(I+.5)*UE_DOUBLE_PI/16.;
            const FVector P(0.,S*842.*FMath::Cos(A),395.+805.*FMath::Sin(A));
            const FRotator R(0,0,S*A*180./UE_DOUBLE_PI);
            Put(I%2?Dark:Iron,P,{2800,33,173},R);
            for(int X=-4;X<=4;++X)
                Put(X%2?Copper:Dark,P+FVector(X*310.,0.,0.),{32,75,182},R);
            if(I==3)Put(Glow,P-FVector(0.,S*26.,18.),{2440,14,18},R);
        }
        for(int X=-12;X<=12;++X)
            Put(Pleat,{X*108.,S*831.,188},{107,54,375},FRotator(0,23,0));
        for(int I=0;I<3;++I)Put(Copper,{0.,S*782.,62.+I*120.},{2730,15,27});
        // Twin counter-rotating separator heads with shrouded helical vanes.
        const FVector Core(S*400.,0.,0.);
        Put(Rim,Core+FVector(0,0,220),{387,437,440});
        for(int K=0;K<12;++K)
            Put(K%4?Tube:Bolt,Core+FVector(0.,0.,24.+31.*K),{408,452,13});
        Put(Tube,Core+FVector(0,0,442),{420,450,62});
        Put(Rim,Core+FVector(0,0,504),{226,226,87});
        Put(Bolt,Core+FVector(0,0,550),{112,112,24});
        auto* Rotor=Batch(Cube,TEXT("P_Nickel"),Core+FVector(0,0,502));
        Rotors.Add(Rotor);
        for(int K=0;K<16;++K)
        {
            const FRotator R(0,22.5*K,0);
            Put(Rotor,R.RotateVector({155,0,0}),{148,43,13},FRotator(S*16.,22.5*K+17.,39));
            Put(Bolt,Core+R.RotateVector({184,0,478}),{20,20,23});
            Put(Glow,Core+R.RotateVector({213,0,440}),{8,42,18},R);
        }
        const FVector Pad=ContactPoint(S>0)-Base;
        Put(Rim,Pad-FVector(0,0,7),{328,328,14});
        Put(Bolt,Pad,{292,292,6});
        Put(Rim,Pad+FVector(0,0,3),{256,256,6});
        auto* PlateSignal=Batch(Cube,TEXT("Bulb"));
        Indicators.Add(PlateSignal);
        for(int K=0;K<24;++K)
        {
            const FRotator R(0,15.*K,0);
            Put(PlateSignal,Pad+R.RotateVector({137,0,7}),{22,32,9},R);
            Put(Tube,Pad+R.RotateVector({155,0,0}),{10,10,7});
        }
        // Recessed chevrons on the tread, lit only while contact is needed.
        for(int K=-1;K<=1;++K)
            for(int J:{-1,1})Put(PlateSignal,Pad+FVector(45.*J,50.*K,8.),{101,15,4},FRotator(0,22.*J,0));
        Put(Iron,{1236,S*566.,188},{266,714,390});
        Put(Copper,{1088,S*224.,197},{36,31,394});
    }
    Put(Dark,{1250,0,796},{290,1750,869});
    Put(Glow,{1360,0,185},{20,420,370});
    auto* Ready=Batch(Cube,TEXT("Bulb"));
    Indicators.Add(Ready);
    for(int S:{-1,1})
    {
        Put(Ready,{1063.,S*221.,185.},{15,25,370});
        for(int K=0;K<4;++K)Put(Ready,{710.+K*109.,S*47.,4.},{26,112,5},FRotator(0,S*30.,0));
    }
    // Sliding exhaust shutter, carried by the same instanced assembly.
    auto* Lid=Batch(Cube,TEXT("Steel"),{1099.,0,0});
    Rotors.Add(Lid);
    for(int I=0;I<9;++I)Put(Lid,{0,0,18.+I*41.},{42,420,51},FRotator(-21,0,0));
    Put(Lid,{20,0,184},{21,422,370});
    for(int S:{-1,1})
    {
        const FVector Hub(S>0?1084.:-1310.,0.,S>0?755.:577.);
        const FRotator Axis(90.,0.,0.);
        Put(Rim,Hub+FVector(34.*S,0,0),{762,762,48},Axis);
        Put(Tube,Hub,{235,235,143},Axis);
        Put(Bolt,Hub-FVector(80.*S,0,0),{115,115,28},Axis);
        auto* Fan=Batch(Cube,TEXT("Steel"),Hub);
        Rotors.Add(Fan);
        for(int I=0;I<48;++I)
        {
            const FRotator R(0,0,I*7.5);
            Put(Iron,Hub+R.RotateVector({0,372,0}),{104,25,57},R);
            Put(I%4?Copper:Glow,Hub+R.RotateVector({-55.*S,359,0}),{10,15,45},R);
            if(I%4==0)Put(Fan,R.RotateVector({0,222,0}),{24,251,87},FRotator(0,12.,I*7.5+16.));
        }
    }
    OnRep_Contacts();
    const TCHAR* Props[]={TEXT("Button"),TEXT("Cork"),TEXT("Clip"),TEXT("Spool"),TEXT("Nut"),TEXT("BottleCap")};
    for(const auto* Name:Props)
    {
        auto* Prop=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Props/%s.%s"),Name,Name));
        if(Prop)Streams.Add(Batch(Prop,nullptr));
    }
    Streams.Add(Batch(Cube,TEXT("Paper")));
    Streams.Add(Batch(Cube,TEXT("Bulb")));
    for(int I=0;I<6;++I)
    {
        auto* Light=NewObject<UPointLightComponent>(this);
        Light->SetCastShadows(false);
        Light->SetAttenuationRadius(I<2?628.f:1550.f);
        Light->SetVisibility(false);
        Light->RegisterComponent();
        ChamberLights.Add(Light);
    }
}

void ADisasterManager::AnimateChamber()
{
    const bool Busy=Passengers.ContainsByPredicate([](const FVacuumPassenger& P)
    {
        return IsValid(P.Hero)&&P.Hero->IsLocallyControlled()&&P.Hero->IsPlayerControlled();
    });
    for(const auto& L:ChamberLights)if(L->IsVisible()!=Busy)L->SetVisibility(Busy);
    if(!Busy){Shutter=0.f;return;}
    const FVector Base=BinOrigin();
    const double T=Clock();
    const float Pulse=DraftPulse();
    Shutter=FMath::FInterpConstantTo(Shutter,Contacts==3?1.f:0.f,GetWorld()->GetDeltaSeconds(),2.6f);
    Rotors[2]->SetWorldLocation(Base+FVector(1099.,0.,397.*Shutter));
    for(int I=0;I<2;++I)
    {
        const double Turn=T*(I?1.:-1.);
        Rotors[I]->SetWorldRotation(FRotator(0,Turn*266.,0));
        Rotors[I+3]->SetWorldRotation(FRotator(0,0,Turn*471.));
        auto* Light=ChamberLights[I].Get();
        Light->SetWorldLocation(ContactPoint(I)+FVector(0,0,238));
        const bool Live=Contacts&(1<<I);
        Light->SetLightColor(Live?FLinearColor(.09f,.39f,1.f):FLinearColor(1.f,.31f,.05f));
        Light->SetIntensity(Live?34000.f:147000.f+Pulse*50000.f);
        auto* VentBeacon=ChamberLights[I+2].Get();
        VentBeacon->SetWorldLocation(Base+FVector(400.*(I?1.:-1.),390.*FMath::Sin(Turn*2.1),718.));
        VentBeacon->SetLightColor(I?FLinearColor(.23f,.51f,1.f):FLinearColor(1.f,.51f,.21f));
        VentBeacon->SetIntensity(209000.f+Pulse*113000.f);
    }
    ChamberLights[4]->SetWorldLocation(Base+FVector(-975.,0.,375.));
    ChamberLights[4]->SetLightColor(FLinearColor(.38f,.68f,1.f));
    ChamberLights[4]->SetIntensity(158000.f);
    ChamberLights[5]->SetWorldLocation(Base+FVector(844.,0.,360.));
    ChamberLights[5]->SetLightColor(Contacts==3?FLinearColor(.35f,.71f,1.f):FLinearColor(1.f,.13f,.02f));
    ChamberLights[5]->SetIntensity(Contacts==3?224000.f:115000.f);
    TArray<FTransform> Moves;
    Moves.Reserve(132);
    for(int G=0;G<Streams.Num();++G)
    {
        auto* Cloud=Streams[G].Get();
        const bool Jet=G==Streams.Num()-1;
        const bool Paper=G==Streams.Num()-2;
        const int Count=Jet?72:(Paper?132:13);
        Moves.Reset();
        for(int K=0;K<Count;++K)
        {
            const int Seed=K*137+G*37;
            const double Side=Seed%2?1.:-1.;
            const double A=FMath::Fmod(.618033*Seed+T*(.19+.016*(Seed%13)),1.);
            const double Phi=Seed*1.83+Side*T*(3.2+.25*(Seed%9));
            const double Radius=265.+(Seed%31)*10.+47.*FMath::Cos(Phi*.52);
            const double Scale=(.19+.053*(Seed%15))*FMath::Clamp(FMath::Min(A,1.-A)*12.,0.,1.);
            FVector P(400.*Side+Radius*FMath::Cos(Phi),Radius*FMath::Sin(Phi),99.+A*964.);
            FVector Size=Paper?FVector(26.,15.,1.)*Scale:FVector(Scale);
            FRotator R(Phi*91.,Seed*78.+T*295.,Phi*63.);
            if(Jet)
            {
                const double Flow=FMath::Fmod(.381966*Seed+T*(1.16+.18*(Seed%4)),1.);
                const double Angle=Seed*.81+T*2.5+Flow*5.;
                const double Distance=178.+(Seed%11)*33.;
                P=FVector(1150.-2360.*Flow,Distance*FMath::Sin(Angle),605.+Distance*FMath::Cos(Angle));
                Size=FVector(26.+Pulse*97.,1.3,1.3);
                R=FVector(-2360.,5.*Distance*FMath::Cos(Angle),-5.*Distance*FMath::Sin(Angle)).Rotation();
            }
            Moves.Emplace(R,P,Size*(Jet||Paper?.01:1.));
        }
        if(!Cloud->GetInstanceCount())Cloud->AddInstances(Moves,false,false,false);
        else Cloud->BatchUpdateInstancesTransforms(0,Moves,false,true,false);
    }
}
