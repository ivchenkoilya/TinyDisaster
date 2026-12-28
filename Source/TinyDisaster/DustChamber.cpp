#include "DisasterManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "TinyCharacter.h"

// The pocket shares the apartment world and its networking. Static collision
// stays put so predicted character movement never rides a turning robot.
FVector ADisasterManager::BinOrigin(){return FVector(16000,0,1600);}
FVector ADisasterManager::BinSpawn(int Slot)
{
    return BinOrigin()+FVector(-536,115*(Slot*2-3),103);
}
void ADisasterManager::BuildChamber()
{
    const FVector Base=BinOrigin();
    UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Drum=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Part=[&](FVector Offset,FVector Size,const TCHAR* Finish,bool Solid=false,FRotator Rot=FRotator::ZeroRotator,UStaticMesh* Shape=nullptr)
    {
        auto* M=NewObject<UStaticMeshComponent>(this);
        M->SetStaticMesh(Shape?Shape:Cube);
        M->SetWorldLocationAndRotation(Base+Offset,Rot);
        M->SetWorldScale3D(Size/100.);
        M->SetCollisionProfileName(Solid?TEXT("BlockAllDynamic"):TEXT("NoCollision"));
        if(Finish)M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,
            *FString::Printf(TEXT("/Game/Surfaces/M_%s.M_%s"),Finish,Finish)));
        M->RegisterComponent();
        return M;
    };
    Part({0,0,-26},{2250,1260,52},TEXT("Rubber"),true);
    Part({0,0,600},{2250,1260,45},TEXT("Ink"),true);
    for(int I=-6;I<=6;++I)
    {
        Part({145.*I,0,563},{18,1160,38},TEXT("Rubber"));
        // Recessed strips lead down the centre of the exhaust channel.
        if(I%2==0)Part({145.*I,0,1},{6,448,2},TEXT("Steel"));
    }
    for(int S:{-1,1})
    {
        Part({0,615.*S,285},{2250,48,620},TEXT("Ink"),true);
        Part({1095.*S,0,285},{45,1210,620},TEXT("Obsidian"),true);
        for(int J=-4;J<=4;++J)
            Part({J*235.,568.*S,282},{139,74,598},TEXT("Steel"),true,FRotator(0,0,0),Drum);
        for(int J=-1;J<=1;++J)
            Part({0,522.*S,285.+J*202.},{2190,27,24},TEXT("Brass"));
        for(int J=0;J<14;++J)
            Part({-1010.+J*148,365.*S,1},{102,18,2},TEXT("P_Nickel"));
        Part({160,390.*S,138},{216,271,276},TEXT("Ink"),true,FRotator::ZeroRotator,Drum);
        Part({160,390.*S,275},{238,289,25},TEXT("Rubber"),false,FRotator::ZeroRotator,Drum);
        Part({160,390.*S,286},{206,259,22},TEXT("Brass"),false,FRotator::ZeroRotator,Drum);
    }
    for(int Side:{-1,1})
    {
        for(int I=0;I<8;++I)
            Part({160,390.*Side,24.+30*I},{226,281,8},I%3==0?TEXT("Brass"):TEXT("Steel"),false,FRotator::ZeroRotator,Drum);
        Part({970.,215.*Side,165.},{37,30,330},TEXT("Rubber"));
        for(int I=0;I<6;++I)
            Part({951.,215.*Side,41.+48*I},{6,29,23},TEXT("Brass"),false,FRotator(0,0,27));
    }
    // Pleated intake on the rear wall and illuminated clean-out hatch.
    Part({-1001,0,286},{16,1180,560},TEXT("Rubber"),true)->SetVisibility(false);
    for(int I=-16;I<=16;++I)
        Part({-1047,I*32.,282},{47,18,523},TEXT("Canvas"),false,FRotator(0,32,0));
    for(int I=-2;I<=2;++I)
        Part({-1016,0,287.+I*111},{27,1126,15},TEXT("Steel"));
    Part({1052,0,178},{63,486,361},TEXT("Steel"));
    Part({1010,0,169},{32,389,325},TEXT("Bulb"));
    for(int I=0;I<5;++I)
        Part({973,0,347.+I*41},{92,472,24},TEXT("Rubber"),false,FRotator(-32,0,0));
    for(int I=0;I<3;++I)
        for(int S:{-1,1}) Part({395.+I*155,S*48.,2},{24,125,3},TEXT("Bulb"),false,FRotator(0,S*32.,0));
    for(int I=1;I<=5;++I)
        Part({989,0,56.*I},{18,394,19},TEXT("Ink"),false,FRotator(27,0,0));
    if(GetNetMode()==NM_DedicatedServer)return;
    for(int I=0;I<3;++I)
    {
        auto* Light=NewObject<UPointLightComponent>(this);
        Light->SetWorldLocation(Base+FVector(-770.+I*815,0,398));
        Light->SetLightColor(I==2?FLinearColor(.34f,.62f,1):FLinearColor(1,.37f,.13f));
        Light->SetIntensity(147000.f);Light->SetAttenuationRadius(1250.f);
        Light->SetCastShadows(false);Light->RegisterComponent();
        ChamberLights.Add(Light);
        Light->SetVisibility(false);
    }
    const TCHAR* Props[]={TEXT("Button"),TEXT("Cork"),TEXT("Clip"),TEXT("Spool"),TEXT("Nut")};
    for(int I=0;I<24;++I)
    {
        auto* Prop=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Props/%s.%s"),Props[I%5],Props[I%5]));
        if(Prop)Dust.Add(Part({0,0,100},FVector(I<9?78:44),nullptr,false,FRotator::ZeroRotator,Prop));
    }
}
void ADisasterManager::AnimateChamber()
{
    const bool Busy=Passengers.Num()>0;
    for(auto* L:ChamberLights)if(L->IsVisible()!=Busy)L->SetVisibility(Busy);
    if(!Busy)return;
    const double T=Clock();
    for(int I=0;I<Dust.Num();++I)
    {
        double A=FMath::Fmod(.17*I+T*(.29+.039*(I%7)),1.);
        double V=I*23.+T*2.4;
        const FVector P(1025.-2040*A, (I%2?-1.:1.)*(256+174*FMath::Cos(V)), 252+173*FMath::Sin(V+I));
        Dust[I]->SetWorldLocationAndRotation(BinOrigin()+P,FRotator(V*86,A*370,213*T));
    }
}
