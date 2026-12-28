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
    void Animate(float Delta,float Time,float Speed,int32 Pose,float Phase);

private:
    struct FLimb
    {
        int32 Upper=INDEX_NONE,Lower=INDEX_NONE,Hock=INDEX_NONE,Wrist=INDEX_NONE,Foot=INDEX_NONE;
        int32 Lid=INDEX_NONE,Ear=INDEX_NONE;
    };
    TWeakObjectPtr<UPoseableMeshComponent> Skin;
    TArray<FTransform> Bind,Posed;
    TArray<int32> Parents;
    FLimb Legs[4];
    int32 Spine=INDEX_NONE,Croup=INDEX_NONE,Chest=INDEX_NONE,Neck=INDEX_NONE,Face=INDEX_NONE;
    int32 Tail[8]={};
    float Cycle=0.f,Stride=0.f,Gallop=0.f,Rest=0.f,Sleep=0.f,Watch=0.f,Swat=0.f;
    float Hold=0.f,Sniff=0.f,Turn=0.f,Reach=0.f;
    FVector Target=FVector(860.,0.,98.);
    bool bStarted=false;
};
