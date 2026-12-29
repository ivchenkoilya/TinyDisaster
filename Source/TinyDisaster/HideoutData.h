#pragma once
#include "CoreMinimal.h"
#include "HideoutData.generated.h"

USTRUCT()
struct FExplorerRecord
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Revision=0;
    UPROPERTY(SaveGame) int32 Crumbs=0;
    UPROPERTY(SaveGame) int32 Scrap=0;
    UPROPERTY(SaveGame) int32 Core=0;
    UPROPERTY(SaveGame) int32 XP=0;
    UPROPERTY(SaveGame) int32 Runs=0;
    UPROPERTY(SaveGame) int32 Best=0;
    UPROPERTY(SaveGame) int32 Crafted=0;
    UPROPERTY(SaveGame) int32 Repairs=0;
    UPROPERTY(SaveGame) uint8 Spares=2;
    UPROPERTY(SaveGame) int32 Medals=0;
    UPROPERTY(SaveGame) int32 Finds=0;
    UPROPERTY(SaveGame) int32 Pending=0;
    UPROPERTY(SaveGame) int32 Paint=0;
    UPROPERTY(SaveGame) int32 Routes=0;
    UPROPERTY(SaveGame) int32 Collection=0;
    UPROPERTY(SaveGame) int32 LastFinds=0;
    UPROPERTY(SaveGame) int32 EndlessRuns=0;
    UPROPERTY(SaveGame) int32 FailedRuns=0;
    UPROPERTY(SaveGame) int32 DailyStamp=0;
    UPROPERTY(SaveGame) int32 WeeklyStamp=0;
    UPROPERTY(SaveGame) TArray<uint8> Challenges;
    UPROPERTY(SaveGame) int32 Claims=0;
    bool Calendar(int32 Today);
    void Tally(int Goal,int Count=1);
    UPROPERTY(SaveGame) TArray<uint8> Tiers;
    UPROPERTY(SaveGame) TArray<uint8> Dress;
    UPROPERTY(SaveGame) TArray<uint8> Materials;
    UPROPERTY(SaveGame) TArray<uint8> Kit;
    UPROPERTY(SaveGame) TArray<uint8> Condition;
    UPROPERTY(SaveGame) TArray<uint8> SharedKit;
    UPROPERTY(SaveGame) TArray<uint8> SharedCondition;
    void Normalize();
    int32 Level() const;
};

struct FHideoutCost
{
    int32 Crumbs=0,Scrap=0,Core=0,XP=0;
    FString Label() const;
};

enum class EBench : uint8 { Read, Buy, Build, Mend, Treat, Dress, Improve, Mission, Analyze, Parts, Salvage, Collect, Order, Configure, Card, Claim, Service };
struct FBenchEntry
{
    int32 Id;
    EBench Action;
    int32 Value;
    FString Name,Group,Description,Stat;
    FHideoutCost Cost;
    FString Lock;
    int32 Mesh;
    bool Enabled() const {return Action!=EBench::Read&&Lock.IsEmpty();}
};

namespace Hideout
{
    FHideoutCost Payout(int Route,bool Bonus);
    FString StationName(int Station,bool English);
    FString Story(int Step,bool English);
    FVector Landmark(int Index);
}
