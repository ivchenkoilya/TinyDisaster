#pragma once
#include "CoreMinimal.h"

// Pose 9 remains the resident's original carry walk. New pose IDs stay
// outside the living-room set (including pursuit and hand capture).
namespace KitchenVisit
{
    enum EAction : uint8
    {
        Carry=9,
        OpenFridge=17,CloseFridge,OpenDrawer,CloseDrawer,OpenCabinet,CloseCabinet,
        Boil,Heat,StopHeat,Water,StopWater,Fetch,SetCounter,PickCounter,SetPan,
        PickPan,Sit,Serve,Eat,Collect,Stand,SetSink,Wash,Wipe,PickSink,Stow,Watch
    };
    enum EPlace : uint8 { Chilled,Counter,Pan,Table,Sink,Held };
    inline bool Action(uint8 Pose){return Pose>=OpenFridge&&Pose<=Watch;}
    inline bool Serving(uint8 Pose){return Pose==Carry||Action(Pose);}
    inline bool Button(uint8 Pose){return Pose>=Boil&&Pose<=StopWater;}
    inline bool Pull(uint8 Pose){return Pose>=OpenFridge&&Pose<=CloseCabinet;}
    inline bool Seated(uint8 Pose){return Pose>=Sit&&Pose<=Collect;}
    inline bool Dish(uint8 Pose){return Pose==Carry||(Pose>=Fetch&&Pose<=Stow&&Pose!=Wipe&&Pose!=Eat);}
    // The apartment entrance and kitchen door are on opposite sides
    // of the same wall. Stay clear of the doorstep during an entry.
    inline bool Hallway(const FVector& P){return P.X< -30000.&&P.Y>1000.;}
    inline bool InRoom(const FVector& P)
    {
        return P.X< -34300.&&P.X> -51600.&&P.Y> -12400.&&P.Y<1200.;
    }
    inline bool OnRoute(const FVector& P)
    {
        return InRoom(P)||(P.X<=-30000.&&P.X>=-34300.&&P.Y<1000.&&P.Y> -6860.);
    }
    inline constexpr uint8 Routine=6;
    inline const FVector Landing(-32340,0,0);
    inline const FVector Entry(-32340,-5508,0);
    inline const FVector Tile(-37000,-5508,0);
    inline const FVector Aisle(-37400,-7230,0);
}
