#include "TinyController.h"
#include "TinyCharacter.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "HouseLife.h"
#include "FieldPack.h"
#include "DisasterManager.h"
#include "Camera/CameraActor.h"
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
    if(Screen==0&&!InIntro())bGuideOpen=!bGuideOpen;
}
void ATinyController::Torch()
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    if(!H||Screen||InIntro())return;
    const int Id=H->Pack->Cells.Find(2);
    if(Id!=INDEX_NONE)H->Pack->ServerUse(Id,2);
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
    if(!Screen&&H&&D&&(D->Life->Pinned==H||D->IsTrapped(H)))ServerStruggle(-1);
}
void ATinyController::StruggleRight()
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* D=ADisasterManager::Find(GetWorld());
    if(!Screen&&H&&D&&(D->Life->Pinned==H||D->IsTrapped(H)))ServerStruggle(1);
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
        if(Story)IntroLeft=13.5f;
    }
    if(InIntro()&&!Screen)IntroLeft=FMath::Max(0.f,IntroLeft-Dt);
    if(Title||InIntro()||Inside||Pinned)
    {
        if(!FilmCamera)FilmCamera=GetWorld()->SpawnActor<ACameraActor>();
        if(!FilmCamera)return;
        FVector Eye,Focus;
        float Lens=67.f;
        if(Inside)
        {
            const FVector Front=D->GetActorForwardVector();
            Focus=D->GetActorLocation()+FVector(0,0,175);
            Eye=Focus-Front*1000+FVector(0,0,870);
            Lens=61;
        }
        else if(Pinned)
        {
            const FVector Paw=H->GetActorLocation();
            const auto Out=(Paw-Lf->Cat.Point(Lf->Now())).GetSafeNormal2D();
            Focus=Paw+FVector(0,0,105);
            Eye=Paw+Out*760+FVector(-Out.Y,Out.X,0)*640+FVector(0,0,275);
        }
        else if(Title)
        {
            const double U=FMath::Sin(T*.091),V=FMath::Cos(T*.091);
            // Start on the cat by the sofa, then pan towards the desk and back.
            const double Turn=FMath::SmoothStep(-.84,.70,-V);
            Eye=FVector(-3770+330*U,-3560+240*V,280+105*U);
            const double Yaw=FMath::Lerp(8.,141.,Turn);
            Focus=Eye+FRotator(8.+5.*Turn,Yaw,0).Vector()*4200.;
            Lens=67.f+8.f*Turn;
        }
        else
        {
            const double U=13.5-IntroLeft;
            if(U<4.5)
            {
                Eye=FVector(-4560+155*U,-3330,560+80*U);
                Focus=FVector(-1040,-40,1620);
            }
            else if(U<9.)
            {
                Eye=FVector(-3130+66*(U-4.5),-5260,212);
                Focus=FVector(-2739,-5751,249);
                Lens=52.f;
            }
            else
            {
                Eye=FVector(-3360+58*(U-9.),-4785,202);
                Focus=FVector(-2490,-5550,167);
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

    const int Track=Title?1:0;
    if(MusicState!=Track)
    {
        if(IsValid(Theme))Theme->FadeOut(.6f,0);
        if(IsValid(Pulse))Pulse->FadeOut(.6f,0);
        MusicState=Track;
        Theme=UGameplayStatics::SpawnSound2D(this,TinyAudio::Find(Title?TEXT("PopMenu"):TEXT("PopWander")),.02f);
        Pulse=Title?nullptr:UGameplayStatics::SpawnSound2D(this,TinyAudio::Find(TEXT("PopPulse")),.001f);
        if(Theme)Theme->FadeIn(1.7f,1);
    }
    const auto Pos=H->GetActorLocation();
    bool Threat=Inside||Pinned||H->IsDown()||H->Health<30;
    if(Lf&&!State->AtBase(Pos))
        Threat|=Lf->Breeze()>.55f||(Lf->Present()&&FVector::Dist2D(Pos,Lf->OwnerTrip.Point(Lf->Now()))<2450)
            ||(Lf->Cat.Pose>=2&&Lf->Cat.Pose<7&&FVector::Dist(Pos,Lf->Cat.Point(Lf->Now()))<2800)
            ||(D->Phase!=EDisasterPhase::Docked&&FVector::Dist(Pos,D->GetActorLocation())<2600);
    if(Threat)MusicUntil=T+3.;
    if(!Title&&!InIntro()&&H->Health<32&&!H->IsDead()&&T>=NextBeat)
    {
        NextBeat=T+(H->IsDown()?1.18:.9);
        UGameplayStatics::PlaySound2D(this,TinyAudio::Find(TEXT("HouseRumble")),.16f,.70f);
    }
    Risk=FMath::FInterpTo(Risk,T<MusicUntil?1.f:0.f,Dt,Threat?2.4f:.55f);
    if(IsValid(Theme))Theme->SetVolumeMultiplier(Title?.39f:.27f*(1.f-Risk)+.001f);
    if(IsValid(Pulse))Pulse->SetVolumeMultiplier(.36f*Risk+.001f);
}
