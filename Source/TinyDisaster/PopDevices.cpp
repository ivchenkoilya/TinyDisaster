#include "PopDevices.h"
#include "HouseLife.h"
#include "KitchenLife.h"
#include "DisasterManager.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"

namespace Studio
{
    const FVector Board(-18355,5370,2835);
    const FVector Panel(-18355,6270,2975);
    const FVector Remote(-1870,-5220,1695);
    const FVector RemoteGrip(-2300,-4440,2860);
    const FVector Power(0,247,77);
    const TCHAR Rows[]=TEXT("1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM. /");
    const TCHAR Note[]=TEXT("FIELD NOTES / PRESSURE DATA / SAMPLE 05 / ");
    constexpr int Count=UE_ARRAY_COUNT(Rows)-1;
    static_assert(Count==40);
    int Index(TCHAR Ch)
    {
        for(int I=0;I<Count;++I)if(Rows[I]==Ch)return I;
        return INDEX_NONE;
    }
    FVector Position(int I)
    {
        return Board+FVector((4.5-I%10)*120.,(1.5-I/10)*119.,59.);
    }
    int Stroke(double T){return FMath::Max(0,FMath::FloorToInt((T-.72)*3.2));}
    int At(int I){return Index(Note[I%(UE_ARRAY_COUNT(Note)-1)]);}
    // Handcrafted 5x7 face for physical key legends and the desk display.
    const TCHAR* Alphabet=TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./");
    constexpr uint8 Glyphs[][7]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,21,21,19,17,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14},{0,0,0,31,0,0,0},{0,0,0,0,0,12,12},{1,1,2,4,8,16,16}
    };
    struct FInk
    {
        FVector Origin, Right, Down, Front;
        TArray<FVector> V;
        TArray<int32> F;
        TArray<FColor> C;
        FInk(FVector Base,FVector U,FVector W,FVector N):Origin(Base),Right(U),Down(W),Front(N){}
        void Box(double X,double Y,double W,double H,FColor Ink,double Layer=0.)
        {
            const int I=V.Num();
            const FVector P=Origin+Right*X+Down*Y+Front*Layer;
            V.Add(P);V.Add(P+Right*W);V.Add(P+Right*W+Down*H);V.Add(P+Down*H);
            F.Append({I,I+1,I+2,I,I+2,I+3});
            C.Add(Ink);C.Add(Ink);C.Add(Ink);C.Add(Ink);
        }
        void Text(const FString& Value,double X,double Y,double S,FColor Ink)
        {
            for(int N=0;N<Value.Len();++N)
            {
                const TCHAR* Ch=FCString::Strchr(Alphabet,Value[N]);
                if(!Ch)continue;
                const uint8* RowsOfInk=Glyphs[Ch-Alphabet];
                for(int J=0;J<7;++J)
                    for(int K=0;K<5;)
                    {
                        if(!(RowsOfInk[J]&(16>>K))){++K;continue;}
                        const int Begin=K;
                        do{++K;}while(K<5&&(RowsOfInk[J]&(16>>K)));
                        Box(X+(N*6+Begin)*S,Y+J*S,(K-Begin)*S,S,Ink,2.);
                    }
            }
        }
        void Submit(UProceduralMeshComponent* Sheet)
        {
            Sheet->CreateMeshSection(0,V,F,TArray<FVector>(),TArray<FVector2D>(),C,TArray<FProcMeshTangent>(),false);
        }
    };
}

APopDevices::APopDevices()
{
    bReplicates=true;
    bAlwaysRelevant=true;
    SetReplicateMovement(false);
    SetNetUpdateFrequency(16.f);
    SetMinNetUpdateFrequency(2.f);
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Devices")));
}
APopDevices* APopDevices::Find(const UWorld* World)
{
    if(World)for(TActorIterator<APopDevices> It(World);It;++It)return *It;
    return nullptr;
}
FVector APopDevices::KeyPoint(TCHAR Ch)
{
    const int I=Studio::Index(FChar::ToUpper(Ch));
    return I==INDEX_NONE?Studio::Board:Studio::Position(I);
}
// A second rocker above the floor control on the kitchen side of the jamb.
static const FVector PendantPoint(-34695,-3510,5260);
FVector APopDevices::SwitchPoint(){return {-34138,2270,5260};}
FVector APopDevices::BookPoint(int Index){return {-10640.+168.*Index,6300,3815};}
void APopDevices::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APopDevices,Code);
    DOREPLIFETIME(APopDevices,Document);
    DOREPLIFETIME(APopDevices,KeyMask);
    DOREPLIFETIME(APopDevices,LightOn);
    DOREPLIFETIME(APopDevices,TVOn);
    DOREPLIFETIME(APopDevices,DisplayUntil);
    DOREPLIFETIME(APopDevices,ButtonUntil);
}
void APopDevices::BeginPlay()
{
    Super::BeginPlay();
    auto Attach=[&](USceneComponent* C,FVector P,FRotator R=FRotator::ZeroRotator)
    {
        C->SetupAttachment(GetRootComponent());
        C->SetRelativeLocationAndRotation(P,R);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    TMap<FString,UStaticMesh*> Loaded;
    auto Mesh=[&](const TCHAR* Label,FVector P,FRotator R=FRotator::ZeroRotator)
    {
        auto*& Asset=Loaded.FindOrAdd(Label);
        if(!Asset)Asset=LoadObject<UStaticMesh>(nullptr,FCString::Strcmp(Label,TEXT("OpenPlan"))==0?TEXT("/Game/Kitchen/SM_OpenPlan.SM_OpenPlan"):*FString::Printf(TEXT("/Game/Devices/SM_%s.SM_%s"),Label,Label));
        auto* C=NewObject<UStaticMeshComponent>(this);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetStaticMesh(Asset);
        Attach(C,P,R);return C;
    };
    int32 Serial=0;
    auto Solid=[&](FVector P,FVector Size)
    {
        auto* C=NewObject<UBoxComponent>(this,FName(*FString::Printf(TEXT("Surface_%d"),Serial++)));
        C->SetNetAddressable();C->SetBoxExtent(Size*.5,false);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        C->SetGenerateOverlapEvents(false);C->CanCharacterStepUpOn=ECB_Yes;
        Attach(C,P);return C;
    };
    // A grounded player's movement base is the matching key body, not the chassis.
    Solid(Studio::Board+FVector(0,0,17),{1332,559,34});
    Solid(Studio::Panel+FVector(0,50,560),{1980,130,1110});
    Solid(Studio::Panel+FVector(0,436,546),{1760,742,1070});
    Solid(Studio::Panel+FVector(0,160,-61),{1840,1360,158});
    for(int I=0;I<Studio::Count;++I)
        KeyBodies.Add(Solid(Studio::Position(I)-FVector(0,0,11),{109,105,22}));
    HandsetBody=Solid(Studio::Remote+FVector(0,0,43),{184,635,86});
    for(int I=0;I<3;++I)BookBodies.Add(Solid(BookPoint(I),{128,567,714}));
    if(GetNetMode()==NM_DedicatedServer)return;
    // Place fitted dials immediately in front of the fixed hands in the
    // source room. The local +Z heading is twelve, +X is three o'clock.
    auto Clock=[&](FVector Centre,double Yaw,double Size)
    {
        auto* Basis=NewObject<USceneComponent>(this);
        Attach(Basis,Centre,FRotator(0,Yaw,0));
        Basis->SetRelativeScale3D(FVector(Size));
        for(const TCHAR* Part:{TEXT("Dial"),TEXT("Hour"),TEXT("Minute")})
        {
            auto* Component=NewObject<UStaticMeshComponent>(this);
            const FString Asset=FString::Printf(TEXT("/Game/Pop/SM_%s.SM_%s"),Part,Part);
            Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Asset));
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(false);
            Component->SetupAttachment(Basis);
            Component->RegisterComponent();
            if(FCString::Strcmp(Part,TEXT("Dial"))!=0)ClockHands.Add(Component);
        }
    };
    Clock({6703,-6649.2,7426.8},90,1.);
    Clock({-14868,8133,6948},180,1.018);
    Clock({2945,6981,2213.26},156.58,.362);
    Clock({-18519,7391,3395.86},177.66,.362);
    Clock({-10220.4,-7253,4429.78},0,.362);
    Clock({-27043.2,7267,4429.78},180,.362);
    Portal=Mesh(TEXT("OpenPlan"),FVector::ZeroVector,FRotator(0,90,0));
    if(Portal->GetStaticMesh())
        for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
        {
            auto* C=It->GetStaticMeshComponent();
            if(C->GetStaticMesh()&&C->GetStaticMesh()->GetFName()==TEXT("LivingShell"))
            {
                Wall=C;
                C->SetVisibility(false);
                break;
            }
        }
    Mesh(TEXT("Hall"),{-34200,4500,0});
    auto* HallLamp=NewObject<UPointLightComponent>(this);
    HallLamp->SetLightColor(FLinearColor(1.f,.65f,.37f));
    HallLamp->SetIntensityUnits(ELightUnits::Candelas);
    HallLamp->SetIntensity(2280.f);HallLamp->SetAttenuationRadius(9520.f);HallLamp->SetCastShadows(false);
    Attach(HallLamp,{-39000,4500,5910});
    Mesh(TEXT("SwitchFrame"),SwitchPoint()-FVector(62,0,0));
    Rocker=Mesh(TEXT("Rocker"),SwitchPoint());
    Mesh(TEXT("SwitchFrame"),PendantPoint+FVector(62,0,0),FRotator(0,180,0));
    PendantSwitch=Mesh(TEXT("Rocker"),PendantPoint,FRotator(0,180,0));
    Handset=Mesh(TEXT("Remote"),Studio::Remote);
    Button=Mesh(TEXT("Button"),Studio::Remote+Studio::Power);
    for(int I=0;I<3;++I)
    {
        auto* Volume=Mesh(TEXT("Volume"),BookPoint(I));
        Volume->SetMaterial(1,LoadObject<UMaterialInterface>(nullptr,I==0?TEXT("/Game/Gear/M_Gear_Cloth.M_Gear_Cloth"):
            (I==1?TEXT("/Game/Gear/M_Gear_Hide.M_Gear_Hide"):TEXT("/Game/Gear/M_Gear_Oxide.M_Gear_Oxide"))));
        Volumes.Add(Volume);
    }
    Mesh(TEXT("Board"),Studio::Board);
    // Enclose the legacy laptop built into Study in a desktop chassis.
    // The moulded faceplate has inset trim and two countersunk screws.
    auto* Polymer=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Gear/M_Gear_Tape.M_Gear_Tape"));
    auto* Case=Mesh(TEXT("SwitchFrame"),{-18355,6430,2835},FRotator(90,0,0));
    Case->SetRelativeScale3D(FVector(4.2,4.30,5.40));
    Case->SetMaterial(0,Polymer);
    auto* Back=Mesh(TEXT("SwitchFrame"),{-18355,6330,3525},FRotator(0,90,0));
    Back->SetRelativeScale3D(FVector(19.65,5.62,3.14));
    Back->SetMaterial(0,Polymer);
    Mesh(TEXT("Monitor"),Studio::Panel);
    for(int I=0;I<Studio::Count;++I)
    {
        auto* Cap=Mesh(TEXT("Key"),Studio::Position(I));
        Cap->SetCastShadow(false);
        Keys.Add(Cap);
    }
    auto* Ink=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Devices/M_Display.M_Display"));
    auto Canvas=[&](FVector P)
    {
        auto* C=NewObject<UProceduralMeshComponent>(this);
        C->SetGenerateOverlapEvents(false);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);C->SetMaterial(0,Ink);
        Attach(C,P);return C;
    };
    Display=Canvas(Studio::Panel);
    Legends=Canvas(Studio::Board);
    RefreshLegends();
    RefreshDisplay(false);
    UE_LOG(LogTemp,Display,TEXT("TD devices keys=%d portal=%d ink=%d"),Keys.Num(),Wall.IsValid(),Ink!=nullptr);
}
void APopDevices::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Wall.IsValid())Wall->SetVisibility(true);
    Super::EndPlay(Reason);
}

void APopDevices::RefreshLegends()
{
    Studio::FInk Sheet(FVector::ZeroVector,{-1,0,0},{0,-1,0},{0,0,1});
    for(int I=0;I<Studio::Count;++I)
    {
        Sheet.Origin=Keys[I]->GetRelativeLocation()-Studio::Board;
        const bool Down=(KeyMask&(1ull<<I))!=0;
        const FColor Col=Down?FColor(255,130,25):FColor(156,164,159);
        if(Studio::Rows[I]==' ')Sheet.Box(-23,0,46,5,Col,2.);
        else Sheet.Text(FString::Chr(Studio::Rows[I]),-16,-22,6.5,Col);
    }
    Sheet.Submit(Legends);
}
void APopDevices::RefreshDisplay(bool Awake)
{
    Studio::FInk D({935,-12,1088},{-1,0,0},{0,0,-1},{0,-1,0});
    if(Awake)
    {
        const FColor Paper(183,225,227),Accent(132,157,249),Gold(255,147,55),Dim(48,99,112);
        D.Box(0,0,1870,1015,FColor(4,10,17));
        D.Box(0,0,1870,132,FColor(10,29,42),.4);
        for(int I=0;I<3;++I)D.Box(69+I*31,60,17,17,I==0?Gold:Accent,.75);
        D.Text(TEXT("PARALLAX   /   LAB 05"),229,42,8.,Paper);
        D.Text(TEXT("ONLINE"),1490,43,8.,Accent);
        D.Box(66,230,236,15,Accent,.5);
        D.Text(TEXT("WORK LOG"),68,285,9.,Dim);
        D.Text(Document.IsEmpty()?FString(TEXT("IDLE")):Document.Right(24),68,397,11.,Paper);
        D.Box(68,551,1728,4,Dim,.5);
        D.Text(TEXT("INPUT"),68,630,9.,Accent);
        D.Text(Code.IsEmpty()?FString(TEXT("-")):Code.Right(8),68,765,21.,Gold);
        D.Box(1120,654,669,249,FColor(4,20,29),.5);
        for(int I=0;I<20;++I)
        {
            const int H=22+(I*61+(I+1)*(Document.Len()+Code.Len()*53))%148;
            D.Box(1147+31*I,870-H,19,H,I==19?Gold:Accent,1.);
        }
    }
    else D.Box(0,0,1870,1015,FColor(1,2,3));
    // Power indicator and grille on the recessed front of the desktop.
    D.Origin=FVector(830,-523,-18);
    for(int I=0;I<19;++I)D.Box(37*I,0,13,71,FColor(0,1,1));
    D.Box(1480,24,90,16,Awake?FColor(55,198,130):FColor(13,19,15));
    D.Submit(Display);
    LastCode=Code;
    LastDocument=Document;
    bAwake=Awake;
}
void APopDevices::Push(int Key,bool ByResident,double Time)
{
    if(!HasAuthority()||Key<0||Key>=Studio::Count)return;
    const TCHAR Letter=Studio::Rows[Key];
    if(ByResident)
    {
        Document.AppendChar(Letter);
        Document=Document.Right(24);
    }
    else
    {
        Code.AppendChar(Letter);
        Code=Code.Right(8);
        UE_LOG(LogTemp,Display,TEXT("TD key contact %c code=%s"),Letter,*Code);
    }
    DisplayUntil=FMath::Max(DisplayUntil,Time+(ByResident?13.:50.));
    ForceNetUpdate();
}
void APopDevices::Sense(UHouseLife* Life,double Time)
{
    if(Time<NextPoll)return;
    NextPoll=Time+.03;
    auto* State=GetWorld()->GetGameState<ATinyState>();
    if(!State)return;
    if(LastRound!=State->Round)
    {
        LastRound=State->Round;
        Code.Reset();Document.Reset();
        KeyMask=Contact=0;DisplayUntil=ButtonUntil=0.;
        LastPose=255;LightOn=Life->Night()<.5f;TVOn=false;
        bTouched=bSwitch=false;
        ForceNetUpdate();
    }
    const auto& V=Life->OwnerTrip;
    const float Phase=V.Alpha(Time);
    const bool Power=!Life->Active(EHouseEvent::Blackout);
    const bool Desk=V.Pose==4&&V.To.Y>3600;
    if(LastPose!=V.Pose)
    {
        if(LastPose==3&&TVOn)
        {
            TVOn=false;ButtonUntil=Time+.3;Life->Cue(8,Studio::RemoteGrip);
        }
        LastPose=V.Pose;
        Stroke=-1;
        bSwitch=false;
        ForceNetUpdate();
    }
    if(Phase>.4f&&V.Pose==10&&!bSwitch)
    {
        if(V.To.X<-34500.)
        {
            if(auto* Galley=UKitchenLife::Find(GetWorld()))
            {
                Galley->Set(EKitchenDevice::Lamp,!Galley->On(EKitchenDevice::Lamp));
                Life->Cue(8,PendantPoint);
            }
        }
        else
        {
            LightOn=!LightOn;
            Life->Cue(8,SwitchPoint());
        }
        bSwitch=true;
        ForceNetUpdate();
    }
    if(V.Pose==3&&Time-V.Start>1.45&&V.Seconds>.8f&&!bSwitch&&Power)
    {
        TVOn=true;
        ButtonUntil=Time+.42;
        Life->Cue(8,Studio::RemoteGrip);
        bSwitch=true;
        ForceNetUpdate();
    }
    uint64 Touch=0;
    bool RemotePress=false,SwitchPress=false;
    if(!State->bLobby&&State->Round>0&&State->DeliveredMask!=7)
    {
        for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
        {
            if(!It->CanAct())continue;
            const FVector P=It->GetActorLocation();
            if(FVector::DistSquared(P,SwitchPoint())<155.*155.)SwitchPress=true;
            if(!It->GetCharacterMovement()->IsMovingOnGround())continue;
            const FVector Feet=P-FVector(0,0,It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            if(V.Pose!=3&&FVector::DistSquared(Feet,Studio::Remote+Studio::Power)<57.*57.)RemotePress=true;
            const FVector Rel=Feet-Studio::Board;
            if(!Power||FMath::Abs(Rel.X)>601.||FMath::Abs(Rel.Y)>236.||Rel.Z<42.||Rel.Z>78.)continue;
            const int X=FMath::RoundToInt(4.5-Rel.X/120.);
            const int Y=FMath::RoundToInt(1.5-Rel.Y/119.);
            const int I=X+10*Y;
            if(X<0||X>9||Y<0||Y>3||FVector::DistSquared2D(Feet,Studio::Position(I))>50.*50.)continue;
            const uint64 Bit=(1ull<<I);
            Touch|=Bit;
            if(!(Contact&Bit))
            {
                Contact|=Bit;
                Push(I,false,Time);
            }
        }
    }
    Contact=Touch;
    if((RemotePress||SwitchPress)&&!bTouched&&Time>=NextSwitch)
    {
        NextSwitch=Time+.5;
        if(RemotePress&&Power)
        {
            TVOn=!TVOn;ButtonUntil=Time+.4;
            Life->Cue(8,Studio::Remote);
        }
        if(SwitchPress){LightOn=!LightOn;Life->Cue(8,SwitchPoint());}
        ForceNetUpdate();
    }
    bTouched=RemotePress||SwitchPress;
    if(Desk&&Power&&V.Seconds>.8f)
    {
        const double Age=Time-V.Start;
        const int K=Studio::Stroke(Age);
        const double Sub=(Age-.72)*3.2-K;
        if(Sub>.35&&Sub<.81)
        {
            const int I=Studio::At(K);
            if(Stroke!=K)
            {
                Stroke=K;
                Push(I,true,Time);
            }
            if(I>=0)Touch|=1ull<<I;
        }
        if(!Monitor(Time)){DisplayUntil=Time+13.;ForceNetUpdate();}
    }
    if(Touch!=KeyMask){KeyMask=Touch;ForceNetUpdate();}
}
void APopDevices::Render(UHouseLife* Life,double Time,float Delta)
{
    const auto& V=Life->OwnerTrip;
    const int Pose=V.Pose;
    const double A=V.Alpha(Time);
    const bool Power=!Life->Active(EHouseEvent::Blackout);
    if(KeyMask!=LastMask)
    {
        const uint64 Change=KeyMask^LastMask;
        for(int I=0;I<Studio::Count;++I)
        {
            const uint64 Bit=1ull<<I;
            if(!(Change&Bit))continue;
            const bool Held=(KeyMask&Bit)!=0;
            auto P=Studio::Position(I)-FVector(0,0,Held?9.:0.);
            KeyBodies[I]->SetRelativeLocation(P-FVector(0,0,11));
            if(Keys.IsValidIndex(I))Keys[I]->SetRelativeLocation(P);
            if(Held&&Time>=NextSound&&GetNetMode()!=NM_DedicatedServer)
            {
                NextSound=Time+.08;
                if(auto* Sound=TinyAudio::Find(TEXT("SwitchOn")))
                {
                    static TWeakObjectPtr<USoundAttenuation> Tap;
                    if(!Tap.IsValid())
                    {
                        auto* Source=NewObject<USoundAttenuation>();
                        Source->Attenuation.bSpatialize=true;
                        Source->Attenuation.AttenuationShapeExtents=FVector(620.,0.,0.);
                        Source->Attenuation.FalloffDistance=4950.f;
                        Tap=Source;
                    }
                    UGameplayStatics::PlaySoundAtLocation(this,Sound,P,FRotator::ZeroRotator,.18f,1.26f+(I%5)*.064f,0.f,Tap.Get());
                }
            }
        }
        LastMask=KeyMask;
        if(Legends)RefreshLegends();
    }
    // Reach the handset at rest before lifting it. The same server clock
    // specifies the contact frames for a guest joining during a pickup.
    const bool Held=Pose==3;
    const double AgeInPose=Time-V.Start,Remaining=V.End()-Time;
    const double Lift=Held?FMath::SmoothStep(.57,1.45,AgeInPose)*FMath::SmoothStep(.46,1.29,Remaining):0.;
    if((Lift>.001)!=bDown)
    {
        bDown=Lift>.001;
        HandsetBody->SetCollisionEnabled(bDown?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
    }
    const bool Reading=Pose>=11&&Pose<=13;
    const double Slide=Reading?FMath::SmoothStep(.19,.44,A)*(1.-FMath::SmoothStep(.62,.85,A)):0.;
    const double Clear=FMath::SmoothStep(.45,.97,Slide);
    for(int I=0;I<BookBodies.Num();++I)
    {
        if(!Reading||I!=Pose-11)
        {
            if(BookBodies[I]->GetRelativeLocation().Equals(BookPoint(I),.001))continue;
            BookBodies[I]->SetRelativeLocationAndRotation(BookPoint(I),FRotator::ZeroRotator);
            if(Volumes.IsValidIndex(I))Volumes[I]->SetRelativeLocationAndRotation(BookPoint(I),FRotator::ZeroRotator);
            continue;
        }
        const FVector P=BookPoint(I)+FVector((-10075.-BookPoint(I).X)*Clear,-910.*Slide+196.*Clear,493.*Clear);
        const FRotator Tilt(-9.*Clear,39.*Clear,-12.*Clear);
        BookBodies[I]->SetRelativeLocationAndRotation(P,Tilt);
        if(Volumes.IsValidIndex(I))Volumes[I]->SetRelativeLocationAndRotation(P,Tilt);
    }
    if(!Display)return;
    const int32 Minutes=Life->MinutesOfDay();
    if(LastMinute!=Minutes)
    {
        LastMinute=Minutes;
        const FRotator Hour(-.5*(Minutes%720),0,0);
        const FRotator Minute(-6.*(Minutes%60),0,0);
        for(int32 I=0;I<ClockHands.Num();++I)
            ClockHands[I]->SetRelativeRotation((I%2)?Minute:Hour);
    }
    const bool Awake=Monitor(Time)&&Power;
    if(Awake!=bAwake||LastDocument!=Document||LastCode!=Code)RefreshDisplay(Awake);

    const auto* Galley=UKitchenLife::Find(GetWorld());
    const bool PendantOn=Galley&&Galley->On(EKitchenDevice::Lamp);
    PendantSwitch->SetRelativeRotation(FRotator(FMath::FInterpTo(float(PendantSwitch->GetRelativeRotation().Pitch),PendantOn?8.f:-8.f,Delta,18.f),180,0));
    Rocker->SetRelativeRotation(FRotator(FMath::FInterpTo(float(Rocker->GetRelativeRotation().Pitch),LightOn?8.f:-8.f,Delta,18.f),0,0));
    const FVector Pos=FMath::Lerp(Studio::Remote,Studio::RemoteGrip,Lift)+FVector(0,0,145.*FMath::Sin(Lift*UE_PI));
    const FRotator R(-5.*Lift,-16.*Lift,-9.*Lift);
    Handset->SetRelativeLocationAndRotation(Pos,R);
    Button->SetRelativeLocationAndRotation(Pos+R.RotateVector(Studio::Power-FVector(0,0,Time<ButtonUntil?10.:0.)),R);
    Influence=0;LH=RH=FVector::ZeroVector;
    if(Pose==4&&V.To.Y>3600.)
    {
        const double Age=Time-V.Start;
        const int K=Studio::Stroke(Age);
        const double Sub=FMath::Clamp((Age-.72)*3.2-K,0.,1.);
        const int Curr=Studio::At(K);
        const bool IsLeft=Curr%10<5;
        const FVector RestLeft=KeyPoint('D')+FVector(0,0,142);
        const FVector RestRight=KeyPoint('K')+FVector(0,0,142);
        const FVector Base=IsLeft?RestLeft:RestRight;
        const double P=FMath::SmoothStep(0.,.37,Sub)*(1.-FMath::SmoothStep(.75,1.,Sub));
        const FVector Tip=FMath::Lerp(Base,Studio::Position(Curr)-FVector(0,0,(KeyMask&(1ull<<Curr))?8:0),P);
        LH=IsLeft?Tip:RestLeft;
        RH=IsLeft?RestRight:Tip;
        Influence=1.f;
    }
    else if(Held)
    {
        // SK_ResidentHands uses wrist-relative, centimetre-space grip frames.
        constexpr double Scale=6480./178.;
        RH=Pos+R.RotateVector(FVector(-11.5,-3.4,3.5)*Scale);
        GripAxis=R.Quaternion()*FRotationMatrix::MakeFromXY(FVector(0,1,0),FVector(0,0,-1)).ToQuat();
        Influence=float(FMath::SmoothStep(.0,.5,AgeInPose)*FMath::SmoothStep(0.,.42,Remaining));
    }
    else if(Pose==10)
    {
        const bool InKitchen=V.To.X<-34500.;
        const float Travel=FMath::SmoothStep(.24,.43,A)*(1.-FMath::SmoothStep(.54,.72,A));
        const float Offset=FMath::Lerp(155.f,36.f,Travel);
        RH=InKitchen?PendantPoint+FVector(-Offset,0,PendantOn?-55:55):
            SwitchPoint()+FVector(Offset,0,LightOn?-55:55);
        Influence=1.f;
    }
    else if(Reading)
    {
        const auto& Book=Volumes[Pose-11]->GetRelativeTransform();
        RH=Book.TransformPosition(FVector(3.5,-19.55,1.4)*(6480./178.));
        GripAxis=Book.GetRotation()*FRotationMatrix::MakeFromXY(FVector(0,0,1),FVector(-1,0,0)).ToQuat();
        Influence=1.f;
    }
}
void APopDevices::Goals(FVector& Left,FVector& Right,float& Weight,int Pose,double Time,FQuat& HandRotation) const
{
    if(!Room.IsValid()||Room->OwnerTrip.Pose!=Pose)return;
    Left=LH;Right=RH;Weight=Influence;HandRotation=GripAxis;
    if(Pose>=10&&Pose<=13)
    {
        const float A=Room->OwnerTrip.Alpha(Time);
        Weight*=FMath::SmoothStep(0.f,.19f,A)*(1.f-FMath::SmoothStep(.84f,1.f,A));
    }
}
void APopDevices::Tick(float Delta)
{
    Super::Tick(Delta);
    if(!Room.IsValid())
    {
        if(auto* Robot=ADisasterManager::Find(GetWorld()))Room=Robot->Life.Get();
        if(!Room.IsValid())return;
    }
    auto* Life=Room.Get();
    const double Time=Life->Now();
    if(HasAuthority())Sense(Life,Time);
    Render(Life,Time,Delta);
}
