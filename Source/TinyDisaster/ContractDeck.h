#pragma once
#include "CoreMinimal.h"

namespace TDContracts
{
    // Runtime inputs read on the server. Rebuilding the deck requires neither
    // traversing the level nor mutating any inventory, which keeps it testable.
    struct FCrew
    {
        int32 Count=1;
        bool bCanClimb=false;
        bool bHasLamp=false;
        bool bAdvanced=false;
        bool bSling=false;
        bool bCold=false;
        bool bRaft=false;
        bool bPockets=false;
        int32 Signature() const
        {
            return Count|(bCanClimb<<3)|(bHasLamp<<4)|(bAdvanced<<5)|(bSling<<6)|(bCold<<7)|(bRaft<<8)|(bPockets<<9);
        }
    };

    FCrew ReadCrew(UWorld* World);

    struct FLengths
    {
        int32 Circuit=8;
        int32 Expert=11;
        int32 ExtraPerGuest=2;
        static FLengths Load();
    };
    TArray<uint8> Draw(uint8 Route,const FCrew& Crew,const FLengths& Lengths,FRandomStream& Random);
    const TCHAR* KitchenBrief(int32 Route,bool English);
}
