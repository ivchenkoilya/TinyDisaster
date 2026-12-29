#include "TinyController.h"
#include "IntroStudio.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "HouseLife.h"
#include "FieldPack.h"
#include "DisasterManager.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

bool ATinyController::SkipIntro()
{
    if(!InIntro())return false;
    IntroLeft=0;
    return true;
}
void ATinyController::GuideToggle()
{
    if(Screen==5){Pick(4);return;}
    if(Screen==0&&!InIntro())bGuideOpen=!bGuideOpen;
}
void ATinyController::Torch()
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(!H||(Screen&&Screen!=4)||InIntro())return;
    const int Slot=Screen==4&&H->Pack->Flashlight(H->Pack->At(Selection))?Selection:H->Pack->LampSlot();
    if(Slot==INDEX_NONE)return;
    if(Screen==4)H->Pack->ServerBattery(false,H->Pack->Spares,Slot,false);
    else if(!H->Pack->HealthAt(Slot))H->Pack->ServerBattery(false,H->Pack->Spares,Slot,true);
    else H->Pack->ServerUse(Slot,H->Pack->At(Slot));
}
bool ATinyController::TryPulse(int Index)
{
    if(InIntro())return true;
    auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(Screen||!State||!State->Calibrating()||State->Armed()||Index<0||Index>2||!H||H->Carry||
       !State->AtCrate(H->GetActorLocation()))return false;
    Click();ServerPulse(Index+1);return true;
}
void ATinyController::ServerPulse_Implementation(uint8 Key)
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>())Mode->InputPulse(Cast<ATinyCharacter>(GetPawn()),Key);
}
void ATinyController::StruggleLeft()
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* D=ADisasterManager::Find(GetWorld());
    if(!Screen&&H&&D&&D->Life->Pinned==H)ServerStruggle(-1);
}
void ATinyController::StruggleRight()
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* D=ADisasterManager::Find(GetWorld());
    if(!Screen&&H&&D&&D->Life->Pinned==H)ServerStruggle(1);
}
void ATinyController::ServerStruggle_Implementation(int32 Key)
{
    if(Key>=-1&&Key<=1)
        if(auto* D=ADisasterManager::Find(GetWorld()))D->Struggle(Cast<ATinyCharacter>(GetPawn()),Key);
}

void ATinyController::UpdatePresentation(float Dt)
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(!State||!H)return;
    const auto* D=ADisasterManager::Find(GetWorld());
    const auto* Lf=D?D->Life.Get():nullptr;
    const bool Title=Screen==1;
    const bool Inside=D&&D->IsTrapped(H);
    const bool Pinned=Lf&&Lf->Pinned==H;
    const double T=GetWorld()->GetTimeSeconds();
    if(!bHasPlayedIntro&&!Screen&&!State->bLobby&&State->Round>0)
    {
        bHasPlayedIntro=true;
        bool Story=State->Mission==10&&State->Round==1&&State->GetServerWorldTimeSeconds()-State->StartedAt<12.;
#if !UE_BUILD_SHIPPING
        Story=Story&&!FParse::Param(FCommandLine::Get(),TEXT("TDPlay"))&&!FParse::Param(FCommandLine::Get(),TEXT("TDNetTest"));
#endif
        if(Story)IntroLeft=32.f;
    }
    if(InIntro()&&!Screen)IntroLeft=FMath::Max(0.f,IntroLeft-Dt);
    if(Studio&&(!InIntro()||IntroLeft<=13.f)){Studio->Destroy();Studio=nullptr;}
    if(Title||InIntro()||Pinned)
    {
        if(!FilmCamera)FilmCamera=GetWorld()->SpawnActor<ACameraActor>();
        if(!FilmCamera)return;
        FVector Eye,Focus;
        float Lens=67.f;
        if(Pinned)
        {
            const FVector Paw=H->GetActorLocation();
            const bool Held=Lf->InHand();
            auto Out=(Paw-(Held?Lf->OwnerTrip:Lf->Cat).Point(Lf->Now())).GetSafeNormal2D();
            if(Out.IsNearlyZero())Out=FVector::ForwardVector;
            Focus=Paw+FVector(0,0,105);
            Eye=Paw+Out*(Held?1090.:760.)+FVector(-Out.Y,Out.X,0)*(Held?875.:640.)+FVector(0,0,Held?495.:275.);
        }
        else if(Title)
        {
            // Independent dolly moves down the rug, along the desktops, over the
            // reading corner and through the shelter. Cuts land under a short fade.
            struct FTake {FVector A,B,From,To; float Fov;};
            static const FTake Takes[]={
                {{-5100,1960,740},{-1790,2210,2260},{-2670,-3900,1290},{718,-2180,1460},67},
                {{-12240,2970,3590},{-16750,3280,3100},{-16080,6100,3310},{-17250,6090,3390},58},
                {{-8550,-1200,430},{-4270,-3440,1190},{-400,-1280,1450},{950,-1750,1540},71},
                {{-3240,-4980,154},{-2620,-4955,242},{-2670,-5730,209},{-2110,-5720,195},65}};
            const double Clip=FMath::Fmod(T/21.,double(UE_ARRAY_COUNT(Takes)));
            const FTake& Take=Takes[int(Clip)];
            const double U=FMath::Frac(Clip);
            const double Ease=U*U*U*(U*(6*U-15)+10);
            Eye=FMath::Lerp(Take.A,Take.B,.14+.72*Ease)+FVector(0,0,66*FMath::Sin(Ease*UE_PI)*(Clip<3?1:.12));
            Focus=FMath::Lerp(Take.From,Take.To,(.14+.72*Ease));
            Lens=Take.Fov;
            if(PlayerCameraManager)PlayerCameraManager->SetManualCameraFade(FMath::Clamp(float((FMath::Abs(U-.5)-.47)*33.333),0.f,1.f),FLinearColor::Black,false);
        }
        else
        {
            const double U=32.-IntroLeft;
            Eye=FVector(-3910,-3270,510);
            Focus=FVector(370,-1850,1800);
            if(U<19)
            {
                if(!Studio)Studio=GetWorld()->SpawnActor<AIntroStudio>();
                if(Studio){Studio->Present(U);Studio->View(Eye,Focus,Lens);}
            }
            else if(U<24)
            {
                Eye+=FVector(207,164,-72)*(U-19);
                Lens=85.f;
            }
            else if(U<28)
            {
                Eye=FVector(-3280+100*(U-24),-5010,224);
                Focus=FVector(-2630,-5750,232);
                Lens=57.f;
            }
            else
            {
                Focus=H->GetActorLocation()+FVector(0,0,38);
                Eye=Focus+FVector(-270,225,110-15*(U-28));
            }
        }
        if(Inside||Pinned)
        {
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FilmSafe),false,H);
            Query.AddIgnoredActor(D);
            if(GetWorld()->LineTraceSingleByChannel(Hit,Focus,Eye,ECC_Camera,Query))
                Eye=FMath::Lerp(Focus,Eye,FMath::Max(.15f,Hit.Time-.045f));
        }
        FilmCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        FilmCamera->GetCameraComponent()->SetFieldOfView(Lens);
        FilmCamera->GetCameraComponent()->bConstrainAspectRatio=false;
        if(GetViewTarget()!=FilmCamera)SetViewTarget(FilmCamera);
        bFilm=true;
    }
    else if(bFilm)
    {
        SetViewTargetWithBlend(H,.28f,VTBlend_Cubic,0.f,true);
        bFilm=false;
    }

    if(InIntro()&&PreviousIntro<0.f)
    {
        if(auto* Sound=TinyAudio::Find(TEXT("Transfer")))
            TransferAudio=UGameplayStatics::SpawnSound2D(this,Sound,.91f,1.f,32.f-IntroLeft);
    }
    if(IsValid(TransferAudio))
    {
        if(!InIntro()){TransferAudio->FadeOut(.1f,0);TransferAudio=nullptr;}
        else TransferAudio->SetPaused(Screen!=0);
    }
    if(InIntro()&&IntroLeft<=13.f&&PreviousIntro>13.f)
        UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Land")),.71f,.79f);
    if(InIntro()&&IntroLeft<=8.f&&PreviousIntro>8.f)
        UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("Coil")),.38f,1.1f);
    PreviousIntro=InIntro()?IntroLeft:-1.f;
    if(Inside!=bInChamber)
    {
        bInChamber=Inside;
        if(Inside)
        {
            UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("VacuumCatch")),.84f,.88f);
            ChamberAudio=UGameplayStatics::SpawnSound2D(this,TinyAudio::Find(TEXT("Vacuum")),.01f,.8f);
        }
        else if(IsValid(ChamberAudio))
        {
            ChamberAudio->FadeOut(.65f,0);ChamberAudio=nullptr;
        }
    }
    if(Inside&&IsValid(ChamberAudio))
    {
        const float Surge=D->DraftPulse();
        ChamberAudio->SetPitchMultiplier(.73f+.32f*Surge);
        ChamberAudio->SetVolumeMultiplier(.44f+.26f*Surge);
    }

    const int Track=Title?1:0;
    if(MusicState!=Track)
    {
        if(IsValid(Theme))Theme->FadeOut(.6f,0);
        if(IsValid(Pulse))Pulse->FadeOut(.6f,0);
        MusicState=Track;
        Theme=UGameplayStatics::SpawnSound2D(this,TinyAudio::Find(Title?TEXT("Afterglow"):TEXT("PopWander")),.02f);
        Pulse=Title?nullptr:UGameplayStatics::SpawnSound2D(this,TinyAudio::Find(TEXT("PopPulse")),.001f);
        if(Theme)Theme->FadeIn(1.7f,1);
    }
    const auto Pos=H->GetActorLocation();
    bool Threat=Inside||Pinned||H->IsDown()||H->Health<30;
    if(Lf&&!State->AtBase(Pos))
        Threat|=Lf->Breeze()>.55f||(Lf->Present()&&FVector::Dist2D(Pos,Lf->OwnerTrip.Point(Lf->Now()))<2450)
            ||(Lf->Cat.Pose>=2&&Lf->Cat.Pose<7&&FVector::Dist(Pos,Lf->Cat.Point(Lf->Now()))<2800)
            ||(D->Phase!=EDisasterPhase::Docked&&FVector::Dist(Pos,D->GetActorLocation())<2600);
    if(Lf)for(bool Cat:{false,true})
    {
        const int Stage=Lf->Threat(H,Cat);
        Threat|=Stage==1||Stage==2;
    }
    if(Threat)MusicUntil=T+3.;
    if(!Title&&!InIntro()&&H->Health<32&&!H->IsDead()&&T>=NextBeat)
    {
        NextBeat=T+(H->IsDown()?1.18:.9);
        UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("HouseRumble")),.16f,.70f);
    }
    Risk=FMath::FInterpTo(Risk,T<MusicUntil?1.f:0.f,Dt,Threat?2.4f:.55f);
    // Fade across the threshold, preserving the warm score under the sofa.
    const double Distance=FBox(FVector(-3540,-6020,0),FVector(-1800,-4710,430)).ComputeSquaredDistanceToPoint(Pos);
    const float Outside=Lf?Lf->Night()*FMath::SmoothStep(0.f,870.f,float(FMath::Sqrt(Distance))):0.f;
    if(IsValid(Theme))Theme->SetVolumeMultiplier(Title?.39f:InIntro()?.08f:.27f*(1.f-Risk)*(1.f-Outside)+.001f);
    if(IsValid(Pulse))Pulse->SetVolumeMultiplier(InIntro()?.001f:.36f*Risk*(1.f-.89f*Outside)+.001f);
}
