#include "NightFauna.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "KitchenLife.h"
#include "TinyCharacter.h"
#include "TinyController.h"
#include "TinyItem.h"
#include "TinyMode.h"
#include "FieldPack.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"

namespace Fauna
{
    constexpr double Interval=.125;
    using Action=EFaunaMotion;
    static bool Pursuit(Action A){return A==Action::Hunt||A==Action::Rear||A==Action::Pounce;}
    static FVector Heading(double Degrees){return FRotator(0,Degrees,0).Vector();}
    static bool Safe(FVector P)
    {
        // Protect the side exit as well as the workshop. An attack approaching
        // from outside must not hit a player just inside the return threshold.
        return P.X>-3820.&&P.X< -1520.&&P.Y< -4430.&&P.Y> -6300.&&P.Z<440.;
    }
}

FVector FFaunaTrack::At(double Now) const
{
    return FMath::Lerp(FVector(From),FVector(To),FMath::Clamp((Now-Start)/Fauna::Interval,0.,1.));
}

ANightFauna::ANightFauna()
{
    bReplicates=true;
    bAlwaysRelevant=true;
    SetReplicateMovement(false);
    SetNetUpdateFrequency(10.f);
    SetMinNetUpdateFrequency(4.f);
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Colony"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ANightFauna::BeginPlay()
{
    Super::BeginPlay();
#if !UE_BUILD_SHIPPING
    bCheck=HasAuthority()&&GetNetMode()==NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("TDFauna"));
#endif
    if(GetNetMode()!=NM_DedicatedServer)
    {
        MakeVisuals();
        Falloff=NewObject<USoundAttenuation>(this);
        auto& Sound=Falloff->Attenuation;
        Sound.bSpatialize=true;
        Sound.AttenuationShapeExtents=FVector(210,0,0);
        Sound.FalloffDistance=3390.f;
        Sound.bEnableOcclusion=true;
        Sound.OcclusionLowPassFilterFrequency=1200.f;
        Sound.OcclusionVolumeAttenuation=.28f;
        Sound.OcclusionInterpolationTime=.12f;
    }
}

void ANightFauna::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ANightFauna,Tracks);
}

// Compare the replicated floor layout, not moving segments that can be a
// network frame apart. Include missing nests and their indices in the digest.
uint32 ANightFauna::NestSignature() const
{
    if(Tracks.Num()!=Count)return 0;
    uint32 Hash=GetTypeHash(Count);
    bool Any=false;
    for(const auto& Track:Tracks)
    {
        const FVector P=Track.Nest;
        Any|=!P.IsNearlyZero();
        for(double Axis:{P.X,P.Y,P.Z})
            Hash=HashCombineFast(Hash,GetTypeHash(FMath::RoundToInt(Axis*10.)));
    }
    return Any?Hash:0;
}

bool ANightFauna::Hunting() const
{
    for(const auto& Track:Tracks)if(Fauna::Pursuit(Track.Motion))return true;
    return false;
}

void ANightFauna::Rustle_Implementation(FVector_NetQuantize Point,uint8 Clip)
{
    if(!Falloff||GetNetMode()==NM_DedicatedServer)return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||!PC->GetPawn()||FVector::DistSquared(PC->GetPawn()->GetActorLocation(),Point)>4200.*4200.)return;
    const TCHAR* Key=Clip==0?TEXT("NightSilk"):Clip==1?TEXT("NightHiss"):TEXT("NightSkitter");
    if(auto* Sound=TinyAudio::Find(Key))
        UGameplayStatics::PlaySoundAtLocation(this,Sound,Point,Clip==1?.72f:.39f,FMath::FRandRange(.87f,1.16f),0.f,Falloff);
}

bool ANightFauna::Ground(FVector P,FVector& Grounded) const
{
    FHitResult Hit;
    if(Fauna::Safe(P)||!GetWorld()->LineTraceSingleByObjectType(Hit,P+FVector(0,0,92),P-FVector(0,0,66),
        FCollisionObjectQueryParams(ECC_WorldStatic))||Hit.bStartPenetrating||Hit.ImpactNormal.Z<.93||
        Hit.ImpactPoint.Z< -5.||Hit.ImpactPoint.Z>65.)return false;
    Grounded=Hit.ImpactPoint+FVector(0,0,.60);
    return true;
}

bool ANightFauna::Step(FVector From,FVector& To,double Radius) const
{
    FVector End;
    if(!Ground(To,End)||FMath::Abs(End.Z-From.Z)>26.)return false;
    const FVector Lift(0,0,Radius+7.);
    // Sweep the complete step. Limbs may brush a skirting board, but the
    // thorax cannot cross closed doors, loose props or the far side of a wall.
    if(GetWorld()->SweepTestByChannel(From+Lift,End+Lift,FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeSphere(float(Radius)),WalkQuery))return false;
    To=End;
    return true;
}

void ANightFauna::ResetFauna(int32 Round)
{
    LastRound=Round;
    // Sofa and low tables, kitchen toe-kicks, perimeter walls and chair rails.
    // Give each animal a separate patch, selecting shelter with a little jitter.
    static const FVector Sites[Count][3]={
        {{-4550,-2740,0},{-3870,-3920,0},{-5350,-3600,0}},
        {{-15780,-3490,0},{-17540,-4180,0},{-13940,-4700,0}},
        {{-26880,-4840,0},{-27800,-5440,0},{-29420,-3480,0}},
        {{-41320,-10600,0},{-38900,-10600,0},{-44620,-10340,0}},
        {{-1720,5510,0},{-5440,6530,0},{-6640,6110,0}},
        {{-30150,-6560,0},{-32000,-6650,0},{-32210,-5800,0}},
        {{-43600,-2460,0},{-46680,-2630,0},{-44390,510,0}},
        {{-49290,-5340,0},{-47250,-11045,0},{-45320,-11840,0}}
    };
    Tracks.Reset(Count);
    auto* Life=House->Life.Get();
    int32 Active=0;
    for(int32 I=0;I<Count;++I)
    {
        auto& Track=Tracks.AddDefaulted_GetRef();
        auto& M=Minds[I]=FMind{};
        float Best=MAX_flt;
        for(int32 J=0;J<9;++J)
        {
            FVector Probe=Sites[I][J%3];
            if(J>2)Probe+=Fauna::Heading(FMath::RandRange(0,359))*FMath::FRandRange(150.f,740.f);
            FVector P;
            if(!Ground(Probe,P)||!Step(P,P,I<4?62.:40.))continue;
            const float Score=Life->Illumination(P+FVector(0,0,45))+
                (Life->Sheltered(P+FVector(0,0,90))?0.f:.36f)+FMath::FRandRange(0.f,.23f);
            if(Score>=Best)continue;
            Best=Score;
            P=P.GridSnap(.1);
            Track.Nest=Track.From=Track.To=P;
            Track.Facing=uint8(FMath::RandHelper(256));
            M.Goal=P;
        }
        if(Best<MAX_flt)++Active;
    }
    UE_LOG(LogTemp,Display,TEXT("TD fauna nests=%d round=%d"),Active,Round);
    ForceNetUpdate();
}

void ANightFauna::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State||State->bLobby||!State->Round)return;
    const double T=State->GetServerWorldTimeSeconds();
    if(HasAuthority()&&T>=NextThink)
    {
        NextThink=T+Fauna::Interval;
        if(!House.IsValid())House=ADisasterManager::Find(GetWorld());
        if(!House.IsValid()||!House->Life||!House->Kitchen)return;
        TArray<ATinyCharacter*> Players;
        WalkQuery.ClearIgnoredSourceObjects();
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
        {
            WalkQuery.AddIgnoredActor(*It);
            if(It->Seat>=4||!It->GetController()||It->IsDown()||It->IsDead()||It->Carrier||
                House->IsTrapped(*It)||House->Life->Pinned==*It)continue;
            if(const auto* PC=Cast<ATinyController>(It->GetController());PC&&PC->InIntro())continue;
            Players.Add(*It);
        }
        if(State->Round!=LastRound)ResetFauna(State->Round);
#if !UE_BUILD_SHIPPING
        if(bCheck)Check(T);
#endif
        const bool Dark=bCheck||House->Life->Night()>.65f||House->Life->Active(EHouseEvent::Blackout);
        for(int32 I=0;I<Tracks.Num();++I)
        {
            auto& Track=Tracks[I];
            if(!Dark||State->DeliveredMask==7)
            {
                if(Track.Motion!=EFaunaMotion::Hidden)
                {
                    Track.Motion=EFaunaMotion::Hidden;
                    Track.From=Track.To=Track.Nest;
                    Minds[I]=FMind{};
                }
                continue;
            }
            if(!Track.Nest.IsNearlyZero())Think(I,State,T,Players);
        }
    }
    if(GetNetMode()!=NM_DedicatedServer)Animate(T,Dt);
}

void ANightFauna::Think(int32 I,ATinyState* State,double T,const TArray<ATinyCharacter*>& Players)
{
    using Action=EFaunaMotion;
    auto& B=Tracks[I];
    auto& M=Minds[I];
    auto* Life=House->Life.Get();
    const bool Spider=I<4;
    const int Risk=State->RunPlan.Risk;
    const FVector Here=B.To;
    const FVector Eye=Here+FVector(0,0,Spider?27:13);
    const bool BreakTime=Life->InRecovery()&&!bCheck;
    const auto Old=B.Motion;
    auto Sound=[&](uint8 Clip)
    {
        if(T<M.NextRustle&&Clip!=1)return;
        M.NextRustle=T+FMath::FRandRange(.65f,1.54f);
        Rustle(Eye,Clip);
    };
    // Both aggro and actual contact need a clear line to the player.
    // Vibration travels further across a hard floor but never bypasses cover.
    ATinyCharacter* Seen=nullptr;
    float Best=0.f;
    double Near=MAX_dbl;
    FVector Scare=FVector::ZeroVector;
    bool Lit=false;
    const bool Active=Fauna::Pursuit(Old);
    for(auto* H:Players)
    {
        const FVector P=H->GetActorLocation();
        double D=FVector::Dist2D(P,Here);
        Near=FMath::Min(Near,D);
        if(Fauna::Safe(P)||D>FMath::Max(2900,H->Pack->BeamRange())||P.Z>1500.||!Life->ClearSight(Eye,P,H))continue;
        if(H->Pack->bLight&&H->Pack->BeamPower()>.12f)
        {
            const FVector Ray=Eye-H->GetPawnViewLocation();
            if(Ray.Size()<=H->Pack->BeamRange()&&
                FVector::DotProduct(Ray.GetSafeNormal(),H->GetBaseAimRotation().Vector())>.87&&
                Life->ClearSight(H->GetPawnViewLocation(),Eye,H))
            {Lit=true;Scare=P;}
        }
        const double Foot=P.Z-H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        if(FMath::Abs(Foot-Here.Z)>65.)continue;
        const bool Walking=H->GetCharacterMovement()->IsMovingOnGround();
        const float Noise=Walking?Life->FootNoise(H):0.f;
        const bool Silk=Spider&&Walking&&FVector::Dist2D(P,B.Nest)<199.&&
            Life->ClearSight(B.Nest+FVector(0,0,23),P,H);
        if(Silk&&H->GetVelocity().Size2D()>68.&&!H->bIsCrouched&&!BreakTime)
        {
            H->WindEffort(3.f);
            H->GetCharacterMovement()->AddImpulse(-H->GetVelocity().GetSafeNormal2D()*76.,true);
            Sound(0);
        }
        const double Range=Spider?(Silk?2650.:(142.+Noise*(2030.+240.*Risk))):
            (H->bIsCrouched?245.:585.)+Noise*580.;
        const bool Following=Spider&&Active&&H==M.Victim.Get()&&!H->bIsCrouched&&D<970.;
        if(D>Range&&!Following)continue;
        const float Score=float((Silk?3.:1.)/(D+40.))+(Following?.004f:0.f);
        if(Score>Best){Best=Score;Seen=H;}
    }
    if(Near>6100.)
    {
        if(Old!=Action::Hidden)
        {
            B.Motion=Action::Hidden;
            B.From=B.To=B.Nest;
            M=FMind{};
        }
        return;
    }
    if(Old==Action::Hidden)
    {
        B.Motion=Action::Rest;
        M.NextTurn=T+FMath::FRandRange(.7f,3.4f);
    }
    FVector Current;
    const bool Wet=House->Kitchen->Water(Here,Current)>18.f;
    const float Level=Life->Illumination(Eye);
    const bool Dazzled=Lit||UFieldPack::AreaLight(GetWorld(),Eye)>.38f||
        (Level>(Spider?.72f:.53f)&&!bCheck)||Wet;
    FVector Decoy=FVector::ZeroVector;
    const bool Lured=Spider&&UFieldPack::Decoy(GetWorld(),Eye,Decoy);
    if(Dazzled||BreakTime)
    {
        M.Victim.Reset();
        if(Dazzled&&(Old!=Action::Bolt||T>M.NextTurn))
        {
            const FVector Escape=Lit?(Here-Scare).GetSafeNormal2D():(B.Nest-Here).GetSafeNormal2D();
            M.Goal=Here+(Escape.IsNearlyZero()?Fauna::Heading(FMath::RandRange(0,359)):Escape)*900.;
            M.NextTurn=T+.62;
            M.Until=T+1.22;
            M.Safe=T+(Spider?3.2:1.8);
            B.Motion=Action::Bolt;
            Sound(Spider?0:2);
        }
        else if(BreakTime&&!Dazzled)
        {
            M.Goal=B.Nest;
            B.Motion=FVector::Dist2D(Here,B.Nest)>90.?Action::Retreat:Action::Rest;
        }
    }
    else if(Old==Action::Bolt&&T<M.Until)
    {
        // Finish the dash even if the torch goes dark halfway through.
        B.Motion=Action::Bolt;
    }
    else if(Lured)
    {
        M.Victim.Reset();
        M.Goal=Decoy;
        M.Safe=T+.55;
        B.Motion=Action::Probe;
    }
    else if(Spider&&Old==Action::Rear)
    {
        if(T>=M.Until)
        {
            B.Motion=Action::Pounce;
            M.Until=T+.22;
        }
    }
    else if(Spider&&Old==Action::Pounce)
    {
        if(T>=M.Until)
        {
            // Strike the telegraphed location once. Sidesteps and jumps count.
            for(auto* H:Players)
            {
                const FVector P=H->GetActorLocation();
                if(Fauna::Safe(P)||FVector::Dist2D(Here,P)>165.||FVector::Dist2D(P,M.Goal)>134.||
                    FMath::Abs(P.Z-Here.Z-H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())>54.||
                    !Life->ClearSight(Eye,P,H))continue;
                H->Harm(21.f+Risk*3.f,(P-Here).GetSafeNormal2D()*240.+FVector(0,0,110));
                H->WindEffort(18.f);
                break;
            }
            M.Victim.Reset();
            M.Safe=T+5.6-Risk*.65;
            B.Motion=Action::Retreat;
            M.Goal=B.Nest;
        }
    }
    else if(Spider&&T>=M.Safe&&Seen&&FVector::Dist2D(Here,B.Nest)<3150.)
    {
        if(!Active)
        {
            M.Until=T+5.8+Risk*1.1;
            Sound(0);
        }
        M.Victim=Seen;
        M.LastSense=T;
        M.Goal=Seen->GetActorLocation();
        B.Motion=Action::Hunt;
        if(T>=M.Until)
        {
            M.Safe=T+4.;
            B.Motion=Action::Retreat;
            M.Goal=B.Nest;
        }
        else if(FVector::Dist2D(Here,M.Goal)<215.)
        {
            B.Motion=Action::Rear;
            M.Until=T+.67-Risk*.08;
            Sound(1);
        }
    }
    else if(Spider&&Old==Action::Hunt&&T-M.LastSense<.92&&T<M.Until)
    {
        // Follow only the last perceived point. No updates from a hidden pawn.
    }
    else if(!Spider&&Seen&&T>=M.Safe)
    {
        const FVector P=Seen->GetActorLocation();
        // A startled roach cuts across the path to cover, never pursues.
        FVector Away=(Here-P).GetSafeNormal2D();
        M.Goal=Here+Away.RotateAngleAxis(FMath::RandRange(-79.f,79.f),FVector::UpVector)*1190.;
        M.Until=T+FMath::FRandRange(.6f,1.25f);
        M.Safe=M.Until+.7;
        B.Motion=Action::Bolt;
        Sound(2);
    }
    else
    {
        if(Active||Old==Action::Bolt||FVector::Dist2D(Here,B.Nest)>(Spider?1030.:2450.))
        {
            B.Motion=Action::Retreat;
            M.Goal=B.Nest;
            M.NextTurn=T+3.5;
        }
        else if(T>=M.NextTurn)
        {
            B.Motion=Action::Probe;
            M.NextTurn=T+FMath::FRandRange(.9f,2.85f);
            FVector Axis=Fauna::Heading(FMath::RandRange(0,359));
            if(!Spider)
            {
                // Feel for a wall on either side and follow its tangent.
                FHitResult Wall;
                for(FVector Dir:{FVector::RightVector,-FVector::RightVector,FVector::ForwardVector,-FVector::ForwardVector})
                    if(GetWorld()->LineTraceSingleByObjectType(Wall,Eye,Eye+Dir*810.,FCollisionObjectQueryParams(ECC_WorldStatic)))
                    {
                        Axis=FVector::CrossProduct(Wall.ImpactNormal,FVector::UpVector).GetSafeNormal2D();
                        if(FMath::RandBool())Axis*=-1.;
                        Axis+=Dir*FMath::Clamp((Wall.Distance-125.)/630.,-.5,.4);
                        break;
                    }
            }
            M.Goal=Here+Axis*FMath::FRandRange(180.f,Spider?510.f:1230.f);
            Sound(Spider?0:2);
        }
        else if(FVector::Dist2D(Here,M.Goal)<46.)
        {
            if(B.Motion!=Action::Rest)M.NextTurn=T+FMath::FRandRange(1.2f,Spider?9.f:4.f);
            B.Motion=Action::Rest;
        }
    }

    const double Speed=B.Motion==Action::Hunt?489.+Risk*58.:
        B.Motion==Action::Pounce?940.:B.Motion==Action::Bolt?(Spider?496.:765.):
        B.Motion==Action::Probe?(Spider?151.:378.):B.Motion==Action::Retreat?325.:0.;
    const double Dist=FMath::Min(Speed*Fauna::Interval,FVector::Dist2D(M.Goal,Here));
    if(Dist>.1)
    {
        const FVector Axis=(M.Goal-Here).GetSafeNormal2D();
        const double Bias=(I%2==0)?1.:-1.;
        bool Clear=false;
        for(double Angle:{0.,36.,-36.,74.,-74.,112.,-112.})
        {
            if(B.Motion==Action::Pounce&&Angle!=0.)break;
            const FVector Move=Axis.RotateAngleAxis(Angle*Bias,FVector::UpVector);
            FVector Next=Here+Move*Dist;
            if(!Step(Here,Next,Spider?38.:22.))continue;
            B.From=Here;
            B.To=Next;
            B.Facing=FRotator::CompressAxisToByte(Move.Rotation().Yaw);
            B.Start=float(T);
            Clear=true;
            if(!Spider&&Angle!=0.)M.Goal=Next+Move*410.;
            break;
        }
        if(!Clear&&B.Motion!=Action::Pounce)
        {
            M.NextTurn=T+.3;
            M.Goal=Here;
            B.Motion=Action::Rest;
        }
    }
    if(!Spider&&!Lit&&!BreakTime&&B.Motion==Action::Bolt&&T>=M.NextBite)
    {
        for(auto* H:Players)
        {
            FVector P=H->GetActorLocation();
            if(Fauna::Safe(P)||FMath::Abs(P.Z-Here.Z-H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())>32.||
                FMath::PointDistToSegment(FVector(P.X,P.Y,Here.Z),Here,B.To)>89.||
                !Life->ClearSight(Eye,P,H))continue;
            H->WindEffort(27.f);
            H->Harm(7.f,(P-Here).GetSafeNormal2D()*201.+FVector(0,0,100));
            M.NextBite=T+4.;
            break;
        }
    }
    if(B.Motion!=Old)ForceNetUpdate();
}
