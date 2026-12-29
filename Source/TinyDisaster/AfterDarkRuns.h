#pragma once
#include "CoreMinimal.h"
#include "HideoutData.h"

struct FTDOffer;
struct FTDRunRules;
namespace TDContracts { struct FCrew; }

namespace AfterDark
{
    enum : uint8 { Jobs, Rescue, Rare, Blackout, Night, Difficult };
    FTDOffer Generate(int32 Seed,uint8 Card,const TDContracts::FCrew& Crew,const FTDRunRules& Draft);
    FString FindName(int Index,bool English);
    void RecordBoard(TArray<FBenchEntry>& List,const FExplorerRecord& Record,bool English);
    int32 Today();
    FHideoutCost Prize(int Index);
}
