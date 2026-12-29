#include "TinyMode.h"
#include "KitchenLife.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "TinyItem.h"
#include "FieldPack.h"
#include "Engine/World.h"

namespace TDContracts
{
    bool ClearPatch(UWorld* World,const FVector& Foot,FVector& Found);
}

namespace TDKitchenContracts
{
    // Floor points, in the same UE units as the authored kitchen. Probe
    // nearby variations on that surface only, never a shelf above or below.
    const FVector Cabinet(-47000,-10500,1480);
    const FVector Cell(-38900,-3900,0);
    const FVector Shelf(-40000,-11300,5220);
    const FVector Table(-43000,-2500,2700);
    const FVector Counter(-47100,-10300,3240);
    const FVector Fridge(-49900,-10400,810);

    FVector Surface(UWorld* World,const FVector& Anchor,const FVector& Previous,bool RequireAccess=false)
    {
        const int32 First=FMath::RandHelper(4);
        const double Span=Anchor==Cell?805.:Anchor==Cabinet?665.:Anchor==Shelf?480.:235.;
        const FVector Offsets[]={{-Span,0,0},{Span,0,0},{0,-185,0},{0,185,0}};
        FVector Best=RequireAccess?FVector::ZeroVector:Anchor;
        for(int32 I=0;I<=4;++I)
        {
            const FVector Trial=I==4?Anchor:Anchor+Offsets[(First+I)%4];
            if(RequireAccess)
            {
                if(TDContracts::ClearPatch(World,Trial,Best)&&FVector::Dist2D(Best,Previous)>150.)break;
                continue;
            }
            FHitResult Hit;
            if(!World->LineTraceSingleByObjectType(Hit,Trial+FVector(0,0,124),Trial-FVector(0,0,96),
                FCollisionObjectQueryParams(ECC_WorldStatic))||Hit.bStartPenetrating||Hit.ImpactNormal.Z<.95)continue;
            const FVector P=Hit.ImpactPoint;
            if(World->OverlapBlockingTestByChannel(P+FVector(0,0,108),FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeBox(FVector(100,100,102))))continue;
            Best=P;
            if(FVector::Dist2D(P,Previous)>150.)break;
        }
        if(RequireAccess&&Best.IsZero())
        {
            // Search the same accessible surface first. A delivery may
            // move to the service aisle if a large appliance covers it.
            for(const auto& Offset:Offsets)
                if(TDContracts::ClearPatch(World,Anchor+Offset*.47,Best))return Best;
            for(int I=0;I<20;++I)
                if(TDContracts::ClearPatch(World,FVector(-37700.-390.*I,-5400.,0),Best))break;
        }
        return Best;
    }
}

bool ATinyState::SurveyOpen() const
{
    if(Mission!=MealWatch)return true;
    const auto* Manager=ADisasterManager::Find(GetWorld());
    if(!Manager||!Manager->Kitchen||!Manager->Kitchen->IsCooking())return false;
    const auto* Life=Manager->Life.Get();
    return Life&&Life->Present()&&UKitchenLife::Inside(Life->OwnerTrip.Point(Life->Now()));
}

const TCHAR* ATinyState::CargoName(int32 Index,bool English) const
{
    if(Mission==KitchenChip&&RunPlan.Card==4)
        return English?TEXT("Pulse counter"):TEXT("Счётчик импульсов");
    if(Mission==KitchenChip||(Mission==EnergyModule&&Index==1))
        return English?TEXT("Voltage regulator"):TEXT("Регулятор напряжения");
    if(Mission==HighSalvage||(Mission==EnergyModule&&Index==2))
        return English?TEXT("Protection IC"):TEXT("Контроллер защиты");
    if(Mission==PowerHaul||Mission==EnergyModule)
        return English?TEXT("Power cell"):TEXT("Аккумулятор");
    return TEXT("");
}

void ATinyMode::SetUpKitchenMission()
{
    using namespace TDKitchenContracts;
    using S=ATinyState;
    auto* State=GetGameState<S>();
    const uint8 Op=State->Mission;
    if(State->KitchenSurvey())
    {
        const bool Dining=Op==S::ReadMeter||(Op==S::AmbientProbe&&State->Route==S::MealWatch);
        const FVector& Anchor=Op==S::ColdSurvey?Fridge:Dining?Table:Counter;
        State->Survey=(Op==S::ReadMeter?Table:Surface(GetWorld(),Anchor,State->Survey))+FVector(0,0,92);
        return;
    }
    if(Op==S::MaterialRun)
    {
        // Spares let the team choose between a crawl and a high route.
        // Once issued, the quota is stable even if the carrier disconnects.
        State->CargoCount=PlannedCrew>1?3:2;
        const FVector Anchors[]={{-38000,-10600,0},{-40500,-10600,0},{-41900,-10600,0},
            Table,Counter,Cell,{-39750,-10600,0}};
        int32 Placed=0;
        constexpr int32 N=UE_ARRAY_COUNT(Anchors);
        const int32 Offset=FMath::RandHelper(N);
        for(int32 I=0;I<N&&Placed<State->CargoCount+2-State->RunPlan.Scarcity;++I)
        {
            const auto Floor=Surface(GetWorld(),Anchors[(Offset+I)%N],FVector::ZeroVector,State->RunPlan.Card!=0);
            if(Floor.IsZero())continue;
            if(AFieldDrop::Place(GetWorld(),7,Floor+FVector(0,0,150),State->Round))++Placed;
        }
        if(Placed<State->CargoCount)
        {
            // Reuse the existing salvage route if an edited set has blocked
            // the marked surfaces. Do not issue an impossible quota.
            UE_LOG(LogTemp,Warning,TEXT("TD kitchen salvage fallback: %d secure caches"),Placed);
            SetUpMission(3);
        }
        return;
    }
    check(Op==S::EnergyModule||Op==S::KitchenChip||Op==S::HighSalvage||Op==S::PowerHaul);
    State->CargoCount=Op==S::EnergyModule?(PlannedCrew>=3?3:2):1;
    for(int32 I=0;I<State->CargoCount;++I)
    {
        const bool Battery=Op==S::PowerHaul||(Op==S::EnergyModule&&I==0);
        const FVector Anchor=Battery?Cell:(Op==S::HighSalvage||I==2)?Shelf:Cabinet;
        FLooseItem Spec;
        const auto Support=Surface(GetWorld(),Anchor,Homes[I].GetLocation(),State->RunPlan.Card!=0);
        if(Support.IsZero())
        {
            UE_LOG(LogTemp,Warning,TEXT("TD no accessible kitchen cargo patch, use alternate delivery"));
            ClearObjectives();
            SetUpMission(1);
            return;
        }
        Spec.Center=Support+FVector(0,0,Battery?34.:22.);
        Spec.Model=Battery?TEXT("Battery"):TEXT("Chip");
        Spec.Label=State->CargoName(I,false);
        Spec.Mass=Battery?32.f:2.f;
        Homes[I]=FTransform(FRotator(0,FMath::RandRange(30.f,150.f),0),Spec.Center);
        auto* Part=GetWorld()->SpawnActor<ATinyItem>(ATinyItem::StaticClass(),Homes[I]);
        if(!Part)continue;
        Part->MissionPart=I+1;
        Part->bFreight=Battery;
        Part->Setup(Spec);
        Parts[I]=Part;
        UE_LOG(LogTemp,Display,TEXT("TD kitchen cargo %d/%d %s at %s"),I+1,State->CargoCount,*Part->Model,*Spec.Center.ToString());
    }
}
