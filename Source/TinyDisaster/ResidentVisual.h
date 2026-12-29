#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UPoseableMeshComponent;

/** A render-only skin for a server-authored resident trip. The parent owns collision and movement. */
class FResidentVisual
{
public:
    void Setup(AActor* Owner,USceneComponent* Root);
    // Speed is in UE units/s. Walking phases 0 and .5 are right and left heel strikes.
    void Animate(float Delta,float Time,float Speed,int32 Pose,float Phase);
    void SetHands(FVector Left,FVector Right,float Weight,const FQuat& Axis,bool bStool)
    {
        Targets[0]=Left;Targets[1]=Right;Grip=Weight;GripAxis=Axis;MovingStool=bStool;
    }
    void LookAt(FVector Point){Focus=Point;}
    void LiftPlayer(float Height){Lift=Height;}
#if !UE_BUILD_SHIPPING
    double ContactError=0.;
#endif
private:
    FVector Targets[2]={FVector::ZeroVector,FVector::ZeroVector},Anchors[24];
    int32 Parents[24];
    float Grip=0.f,Lift=0.f;
    FQuat GripAxis=FQuat::Identity;
    int32 RemoteMorph=INDEX_NONE,BookMorph=INDEX_NONE,ServiceMorph=INDEX_NONE;
    bool MovingStool=false;
    FVector Focus=FVector::ZeroVector;
    FRotator Attention=FRotator::ZeroRotator;
    TWeakObjectPtr<UPoseableMeshComponent> Body;
    TArray<FTransform> Rest;
    TArray<int32> Joints;
    TArray<FQuat> Current, Previous;
    FVector Pelvis=FVector::ZeroVector, PreviousPelvis=FVector::ZeroVector;
    FVector Origin=FVector::ZeroVector;
    FQuat Basis=FQuat::Identity;
    double Scale=1.;
    int32 LastPose=INDEX_NONE;
    float Transition=1.f, Duration=.25f, HemSwing=0.f;
    struct FLeg
    {
        FVector Hip, Thigh, Calf;
        double AnkleHeight=0.;
    };
    FLeg Legs[2];
    double SoleHeight(const FVector& Position,const TArray<FQuat>& Rotation) const;
};
