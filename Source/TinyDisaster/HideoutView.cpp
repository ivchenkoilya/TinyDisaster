#include "TinyController.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "FieldPack.h"
#include "HideoutScene.h"
#include "ExplorerVisual.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"

int ATinyController::ClosestStation() const
{
    const APawn* H=GetPawn();
    if(!H)return 5;
    int Index=5;
    double Max=-DBL_MAX;
    for(int I=0;I<8;++I)
    {
        const auto Offset=AHideoutScene::Station(I)-H->GetActorLocation()-FVector(0,0,56);
        double Score=Offset.GetSafeNormal().Dot(GetControlRotation().Vector())*500.-Offset.Size()*.44;
        if(Score>Max){Index=I;Max=Score;}
    }
    return Index;
}
void ATinyController::HideoutTick()
{
    auto* S=GetWorld()->GetGameState<ATinyState>();
    if(!ShelterScene)ShelterScene=GetWorld()->SpawnActor<AHideoutScene>();
    int Medals=FMath::CountBits(uint32(Profile->Personal.Medals)&7);
    int Code=S->BaseLevel*1000+S->StoryStep*10+Medals+10000*(Profile->Personal.Collection&63);
    if(ShelterScene&&LastShelter!=Code)
    {
        LastShelter=Code;
        ShelterScene->Present(S->BaseLevel,S->StoryStep,Medals);
    }
    if(PinnedSite>=0&&(Profile->Personal.Finds&(1<<PinnedSite)))PinnedSite=INDEX_NONE;
    if(Screen==5&&!S->AtBase(GetPawn()->GetActorLocation()))ResumePlay();
    if(Screen==5)
    {
        TArray<FBenchEntry> Entries;
        Catalog(Page,Entries);
        if(!Entries.IsEmpty())
        {
            Row=FMath::Clamp(Row,0,Entries.Num()-1);
            UpdatePreview(Entries[Row]);
        }
    }
}
void ATinyController::BaseMenu()
{
    if(InIntro())return;
    if(Screen==4){PassSelection();return;}
    if(Screen==5){ResumePlay();return;}
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* S=GetWorld()->GetGameState<ATinyState>();
    if(Screen||!S||!H||!H->CanAct()||S->bLobby||S->DeliveredMask==7||!S->AtBase(H->GetActorLocation()))return;
    Page=ClosestStation(); Row=0; Click();
    HoverAction=-1;Receipt=0;
    ShowScreen(5);
}
void ATinyController::MouseDown(){if(Screen==5)Pick(HoverAction);else CursorDown();}
void ATinyController::Previous(){if(Screen==5)Pick(102);}
void ATinyController::Next(){if(Screen==5)Pick(103);}
void ATinyController::Approve(){if(Screen==5)Pick(100);else UseSelection();}
void ATinyController::Pick(int32 Code)
{
    if(Screen!=5||Code<0)return;
    if(Code==101){ResumePlay();return;}
    TArray<FBenchEntry> Entries;
    Catalog(Page,Entries);
    if(Entries.IsEmpty())return;
    if(Code<8){Page=Code;Row=0;}
    else if(Code==102||Code==103)Row=FMath::Clamp(Row+(Code==102?-1:1),0,Entries.Num()-1);
    else if(Code>=10&&Code<100&&Entries.IsValidIndex(Code-10))Row=Code-10;
    else if(Code==100&&Entries.IsValidIndex(Row))
    {
        const auto& Option=Entries[Row];
        if(!Option.Enabled())return;
        if(Option.Action==EBench::Collect){PinnedSite=Option.Value;ResumePlay();return;}
        const auto* S=GetWorld()->GetGameState<ATinyState>();
        ServerTrade(Page,Option.Id,Profile->Personal.Revision,S->StoryStep+10*S->BaseLevel);
        if(Option.Action==EBench::Mission||Option.Action==EBench::Card)ResumePlay();
        return;
    }
    else return;
    Receipt=0;HoverAction=-1;Click();
}
void ATinyController::UpdatePreview(const FBenchEntry& Entry)
{
    if(!FApp::CanEverRender()||!ShelterScene||(Entry.Action==EBench::Card&&Entry.Value<4))return;
    const FVector Center(0,0,-6500);
    const double Now=FPlatformTime::Seconds();
    if(!Display)
    {
        // A single isolated turntable for the local viewport. No world capture
        // or continuous redraw after the panel closes.
        Preview=NewObject<UTextureRenderTarget2D>(this);
        Preview->ClearColor=FLinearColor(.024f,.036f,.043f,1);
        Preview->RenderTargetFormat=RTF_RGBA8;
        Preview->InitAutoFormat(512,512);
        Preview->UpdateResourceImmediate(true);
        auto Attach=[&](UPrimitiveComponent* Comp)
        {
            Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Comp->SetCastShadow(false);
            Comp->SetWorldLocation(Center);
            Comp->RegisterComponent();
        };
        Sample=NewObject<UStaticMeshComponent>(ShelterScene);
        Mannequin=NewObject<USkeletalMeshComponent>(ShelterScene);
        Attach(Sample);Attach(Mannequin);
        Display=NewObject<USceneCaptureComponent2D>(ShelterScene);
        Display->SetWorldLocation(Center+FVector(25,420,106));
        Display->SetWorldRotation((Center-Display->GetComponentLocation()).Rotation());
        Display->TextureTarget=Preview;
        Display->FOVAngle=30;
        Display->bCaptureEveryFrame=false;
        Display->bCaptureOnMovement=false;
        Display->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Display->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        Display->ShowFlags.SetAtmosphere(false);
        Display->ShowFlags.SetFog(false);
        Display->ShowFlags.SetMotionBlur(false);
        Display->ShowFlags.SetDynamicShadows(false);
        Display->PostProcessSettings.bOverride_AutoExposureMethod=true;
        Display->PostProcessSettings.AutoExposureMethod=AEM_Manual;
        Display->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Display->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure=false;
        Display->PostProcessSettings.bOverride_AutoExposureBias=true;
        Display->PostProcessSettings.AutoExposureBias=0.f;
        Display->ShowOnlyComponent(Sample);Display->ShowOnlyComponent(Mannequin);
        Display->RegisterComponent();
        auto Lamp=[&](FVector Offset,FLinearColor Tint,float Power)
        {
            auto* Light=NewObject<UPointLightComponent>(ShelterScene);
            Light->SetWorldLocation(Center+Offset);
            Light->SetIntensity(Power);
            Light->SetLightColor(Tint);
            Light->SetAttenuationRadius(620.f);
            Light->SetCastShadows(false);
            Light->RegisterComponent();
        };
        Lamp({146,182,185},{1,.84f,.62f},11200.f);
        Lamp({-190,74,43},{.63f,.85f,1},7250.f);
        Lamp({0,-148,116},{1,.59f,.24f},5800.f);
        Lamp({0,204,0},{.93f,.97f,1},6900.f);
    }
    int I=Entry.Mesh;
    if(I!=LastSample)
    {
        LastSample=I;NextCapture=0;
        Sample->SetVisibility(I<40);Mannequin->SetVisibility(I>=40);
        if(I>=40)
        {
            if(!Mannequin->GetSkeletalMeshAsset())
                Mannequin->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Explorer/SK_Explorer.SK_Explorer")));
            auto Dress=Profile->Personal.Dress;
            Dress[(I-40)/3]=(I-40)%3;
            UExplorerVisual::Dress(Mannequin,CastChecked<ATinyCharacter>(GetPawn())->Seat,Dress[0],Dress[1],Dress[2],Dress[3]);
        }
        else
        {
            UStaticMesh* Mesh=nullptr;
            if(I>=27&&I<=39)
            {
                const TCHAR* Name=UFieldPack::Spec(I==27?int(UFieldPack::DryCell):I-20).Asset;
                Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Gear/SM_%s.SM_%s"),Name,Name));
            }
            else if(I>=23&&I<=25)
            {
                const TCHAR* Items[]={TEXT("Chip"),TEXT("Button"),TEXT("Marble")};
                Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Props/%s.%s"),Items[I-23],Items[I-23]));
            }
            else if(I>=10&&I<18)Mesh=AHideoutScene::StationMesh(I-10);
            else
            {
                const TCHAR* Extra[]={TEXT("Analyzer"),TEXT("Loupe"),TEXT("Switchgear"),TEXT("Badge"),TEXT("Energy")};
                const TCHAR* Name=I>=18?Extra[I-18]:UFieldPack::Spec(I).Asset;
                Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/%s/SM_%s.SM_%s"),I>=18?TEXT("Hideout"):TEXT("Gear"),Name,Name));
            }
            Sample->SetStaticMesh(Mesh);
        }
    }
    if(Now<NextCapture)return;
    NextCapture=Now+1./24.;
    UPrimitiveComponent* Object=I>=40?static_cast<UPrimitiveComponent*>(Mannequin.Get()):Sample.Get();
    const FBoxSphereBounds Bounds=Object->CalcBounds(FTransform::Identity);
    const double Scale=(I>=40?109.:93.)/FMath::Max(1.,double(Bounds.SphereRadius));
    // Keep instrument faces and the one-sided map in view.
    const double Yaw=I>=10&&I<=21 ? 18.*FMath::Sin((Now-OpenedAt)*.85) : FMath::Fmod((Now-OpenedAt)*21.,360.)-23.;
    const FRotator Rot(0,Yaw,0);
    Object->SetWorldTransform(FTransform(Rot,Center-Rot.RotateVector(Bounds.Origin*Scale),FVector(Scale)));
    Display->CaptureScene();
}
