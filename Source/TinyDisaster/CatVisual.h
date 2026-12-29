#pragma once

#include "CoreMinimal.h"

class UPoseableMeshComponent;
class USceneComponent;
class AActor;

// Owner owns the registered component. The simulation and collisions live
// outside this cosmetic rig, so dedicated servers need no cat mesh.
class FCatVisual
{
public:
    void Setup(AActor* Owner,USceneComponent* Root);
    void Contact(FVector At){Target=At;}
    void LookAt(const FVector& At){Focus=At;}
    void Animate(float Delta,float Time,float Speed,int32 Pose,float Phase);

private:
    struct FLimb
    {
        int32 Upper=INDEX_NONE,Lower=INDEX_NONE,Hock=INDEX_NONE,Wrist=INDEX_NONE,Foot=INDEX_NONE;
        int32 Lid=INDEX_NONE,Ear=INDEX_NONE,Eye=INDEX_NONE,Cover=INDEX_NONE,Whisker=INDEX_NONE;
        FVector Plant=FVector::ZeroVector;
        FVector PlantCorrection=FVector::ZeroVector;
        bool bOnGround=false;
    };
    TWeakObjectPtr<UPoseableMeshComponent> Skin;
    TArray<FTransform> Bind,Posed;
    TArray<int32> Parents;
    FLimb Legs[4];
    int32 Spine=INDEX_NONE,Croup=INDEX_NONE,Chest=INDEX_NONE,Neck=INDEX_NONE,Face=INDEX_NONE;
    int32 Tail[8]={};
    int32 Jaw=INDEX_NONE;
    FVector Focus=FVector::ZeroVector;
    float FocusYaw=0.f,FocusPitch=0.f,EyeY=0.f,EyeZ=0.f,Mouth=0.f;
    float EarAim[2]={};
    float Cycle=0.f,Stride=0.f,Gallop=0.f,Rest=0.f,Sleep=0.f,Watch=0.f;
    float Sniff=0.f,Turn=0.f,StrikePhase=0.f,Recovery=1.f;
    FVector PreviousRoot=FVector::ZeroVector;
    double PreviousYaw=0.;
    float Bank=0.f,Trail=0.f,PivotStep=0.f,Load=0.f;
    float TailPhase=0.f,LandingAge=1.f;
    bool bLeaping=false;
    FVector Target=FVector(860.,0.,98.);
    FVector StrikeAt=FVector::ZeroVector;
    bool bStarted=false;
};
