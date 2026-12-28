#include "FieldPack.h"
#include "TinyCharacter.h"
#include "ExplorerVisual.h"
#include "TinyController.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

const FToolSpec& UFieldPack::Spec(uint8 Id)
{
    static const FToolSpec Table[]={
        {TEXT(""),TEXT(""),0,TEXT("Свободно"),TEXT("Free slot"),TEXT("Перетащите сюда предмет"),TEXT("Move an item here")},
        {TEXT("Hook"),TEXT("Grapnel"),245,TEXT("Крюк-кошка"),TEXT("Grappling hook"),TEXT("Наведите прицел на поверхность в пределах 2 м. {0} — к крюку, {1} — назад, {2} — отпустить. Затраты 24 ед."),TEXT("Aim at a surface within 2 m. {0} reels in, {1} pays out, {2} releases. Costs 24 stamina.")},
        {TEXT("Lamp"),TEXT("SwitchOn"),320,TEXT("Фонарик"),TEXT("Flashlight"),TEXT("Подсвечивает путь под мебелью. Луч следует за взглядом."),TEXT("Light the way under furniture. The beam follows your aim.")},
        {TEXT("Chute"),TEXT("Canopy"),115,TEXT("Парашют"),TEXT("Parachute"),TEXT("Раскройте бумажный купол во время падения. Нажмите ещё раз, чтобы сложить."),TEXT("Deploy the paper canopy while falling. Press again to fold it.")},
        {TEXT("Kit"),TEXT("Bandage"),190,TEXT("Аптечка"),TEXT("First aid kit"),TEXT("Восстанавливает до 65 ед. здоровья. Можно использовать один раз."),TEXT("Restore up to 65 health. Single use.")},
        {TEXT("Rope"),TEXT("Coil"),260,TEXT("Верёвка"),TEXT("Rope"),TEXT("Встаньте у края. Удерживайте {1} для спуска и {0} для подъёма. Затраты 12 ед."),TEXT("Face outwards at a ledge. Hold {1} to descend or {0} to climb. Costs 12 stamina.")},
        {TEXT("Pack"),TEXT("Satchel"),0,TEXT("Рюкзак"),TEXT("Backpack"),TEXT("Шесть ячеек"),TEXT("Six slots")},
        {TEXT("Nut"),TEXT("Pickup"),280,TEXT("Гайка"),TEXT("Hex nut"),TEXT("Доставьте в контейнер под диваном или передайте товарищу."),TEXT("Deliver to the bin under the sofa or give to a teammate.")}
    };
    return Table[Id<UE_ARRAY_COUNT(Table)?Id:0];
}

namespace
{
    UStaticMesh* ToolMesh(uint8 Id)
    {
        if(Id==7)return LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Props/Nut.Nut"));
        const TCHAR* Name=Id==3?TEXT("Folded"):UFieldPack::Spec(Id).Asset;
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Gear/SM_%s.SM_%s"),Name,Name));
    }
}
AFieldDrop::AFieldDrop()
{
    bReplicates=true;
    bAlwaysRelevant=true;
    Visual=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Supply"));
    SetRootComponent(Visual);
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void AFieldDrop::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFieldDrop,Kind);
    DOREPLIFETIME(AFieldDrop,Contract);
}
void AFieldDrop::ShowItem()
{
    if(Kind)Visual->SetStaticMesh(ToolMesh(Kind));
}
AFieldDrop* AFieldDrop::Place(UWorld* World,uint8 Id,FVector Origin,int32 Round)
{
    if(!World||World->GetNetMode()==NM_Client||Id==0||Id>7||Id==6)return nullptr;
    const auto* Asset=ToolMesh(Id);
    if(!Asset)return nullptr;
    FHitResult Floor;
    if(!World->LineTraceSingleByObjectType(Floor,Origin,Origin-FVector(0,0,390),
        FCollisionObjectQueryParams(ECC_WorldStatic))||Floor.bStartPenetrating||Floor.ImpactNormal.Z<.67)return nullptr;
    const auto Bounds=Asset->GetBounds();
    const FVector Where=Floor.ImpactPoint+FVector(0,0,Bounds.BoxExtent.Z-Bounds.Origin.Z+1.4);
    auto* Drop=World->SpawnActor<AFieldDrop>(Where,FRotator(0,23,0));
    if(Drop){Drop->Kind=Id;Drop->Contract=Round;Drop->ShowItem();}
    return Drop;
}

UFieldPack::UFieldPack()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
    Cells={1,2,3,4,5,0};
    Condition.Init(100,Slots);
}
ATinyCharacter* UFieldPack::OwnerHero() const {return CastChecked<ATinyCharacter>(GetOwner());}
void UFieldPack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UFieldPack,Cells,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,Condition,COND_OwnerOnly);
    DOREPLIFETIME(UFieldPack,bLight);
}
void UFieldPack::BeginPlay()
{
    Super::BeginPlay();
    auto* Hero=OwnerHero();
    if(GetNetMode()==NM_DedicatedServer)return;
    auto Attach=[&](uint8 Kind)
    {
        auto* Mesh=NewObject<UStaticMeshComponent>(Hero);
        Mesh->SetupAttachment(Hero->GetRootComponent());
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetStaticMesh(ToolMesh(Kind));
        Mesh->SetVisibility(false);
        Mesh->RegisterComponent();
        return Mesh;
    };
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
    AddTickPrerequisiteComponent(Hero->Explorer);
    Torch=Attach(2);
    Pouch=Attach(4);
    Beam=NewObject<USpotLightComponent>(Hero);
    Beam->SetupAttachment(Torch);
    Beam->SetRelativeLocation(FVector(19,0,0));
    Beam->SetLightColor(FLinearColor(1.f,.88f,.65f));
    Beam->SetIntensity(88000.f);
    Beam->SetAttenuationRadius(2600);
    Beam->SetOuterConeAngle(26);
    Beam->SetInnerConeAngle(12);
    Beam->SetCastShadows(false);
    Beam->SetVisibility(false);
    Beam->RegisterComponent();
    Icons.SetNum(8);
    for(int Id=1;Id<=7;Id++)
    {
        const TCHAR* Name=Spec(Id).Asset;
        Icons[Id]=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Gear/T_%s.T_%s"),Name,Name));
    }
}
void UFieldPack::TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,TickType,Tick);
    const auto* H=OwnerHero();
    if(bLight&&GetOwner()->HasAuthority()&&(LampSeconds+=Dt)>=15.f)
    {
        LampSeconds-=15.f;
        Wear(2,4);
    }
    if(!Beam)return;
    const bool On=bLight&&H->Explorer&&H->Explorer->LightInHand();
    const bool Eyes=H->IsLocallyControlled()&&H->bFirstPerson;
    Torch->SetVisibility(On);
    Beam->SetVisibility(On);
    if(On)Torch->SetWorldTransform(H->Explorer->LampPose());
    if(KitTime>0)
    {
        KitTime=FMath::Max(0.f,KitTime-Dt);
        const float Phase=FMath::Sin(KitTime*UE_PI/1.1f);
        Pouch->SetRelativeLocationAndRotation(FVector(30+14*Phase,4,10+22*Phase),FRotator(-32*Phase,178,0));
        Pouch->SetVisibility(KitTime>0&&!Eyes);
    }
}
int32 UFieldPack::Weight() const
{
    int32 Total=0;
    for(uint8 Id:Cells)Total+=Spec(Id).Grams;
    return Total;
}
bool UFieldPack::Fits(uint8 Id) const
{
    return Id&&Id<=7&&Id!=6&&Cells.Contains(0)&&Weight()+Spec(Id).Grams<=Capacity;
}
bool UFieldPack::Allowed() const
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    const auto* H=OwnerHero();
    return H->HasAuthority()&&State&&!State->bLobby&&State->DeliveredMask!=7&&H->CanAct()&&!H->Casualty;
}
void UFieldPack::Cue_Implementation(uint8 Kind)
{
    if(Kind==4)KitTime=1.1f;
    TinyAudio::At(OwnerHero(),Spec(Kind).Sound,.65f);
}
void UFieldPack::Commit()
{
    auto* H=OwnerHero();
    if(!H->HasAuthority())return;
    if(!Has(2))bLight=false;
    H->ForceNetUpdate();
    if(auto* PC=Cast<ATinyController>(H->GetController()))PC->ClientStore(Cells,Condition);
}
bool UFieldPack::Has(uint8 Id) const
{
    if(Id==6)return true;
    for(int I=0;I<Cells.Num();++I)if(At(I)==Id&&HealthAt(I)>0)return true;
    return false;
}
void UFieldPack::Wear(uint8 Id,int Amount)
{
    if(!GetOwner()->HasAuthority()||!Durable(Id)||Amount<=0)return;
    int I=ActiveCell;
    if(At(I)!=Id)
        for(I=0;I<Cells.Num();++I)if(At(I)==Id&&HealthAt(I))break;
    if(!Condition.IsValidIndex(I))return;
    Condition[I]=FMath::Max(0,HealthAt(I)-Amount);
    Commit();
}
void UFieldPack::ServerRepair_Implementation(uint8 Slot,uint8 Id)
{
    if(!Allowed()||At(Slot)!=Id||!Durable(Id)||HealthAt(Slot)>=100||
        !ATinyState::AtBase(GetOwner()->GetActorLocation()))return;
    Condition[Slot]=100;
    Cue(6);
    Commit();
}
void UFieldPack::Restore(const TArray<uint8>& Saved,const TArray<uint8>& Health)
{
    if(!OwnerHero()->HasAuthority()||Saved.Num()!=Slots)return;
    int32 Sum=0;
    for(uint8 Id:Saved)
    {
        if(Id>7||Id==6)return;
        Sum+=Spec(Id).Grams;
    }
    if(Sum>Capacity)return;
    Cells=Saved;
    for(int I=0;I<Slots;++I)
        Condition[I]=Durable(At(I))&&Health.IsValidIndex(I)?FMath::Min<int>(100,Health[I]):100;
}
void UFieldPack::ServerOrder_Implementation(const TArray<uint8>& Order)
{
    if(bOrdered||Order.Num()!=Slots)return;
    bOrdered=true;
    // A guest may only request a permutation of what this server has issued.
    auto Left=Cells;
    TArray<uint8> Sorted;
    Sorted.Init(0,Slots);
    for(int32 I=0;I<Slots;++I)
        if(Order[I]&&Left.RemoveSingle(Order[I]))Sorted[I]=Order[I];
    for(uint8 Id:Left)if(Id)Sorted[Sorted.Find(0)]=Id;
    // Match instances, including duplicates, rather than accepting client durability.
    auto Old=Cells, Values=Condition;
    for(int I=0;I<Slots;++I)
    {
        int Match=Old.Find(Sorted[I]);
        if(Match==INDEX_NONE)return;
        Values[I]=Condition[Match];
        Old[Match]=255;
    }
    Condition=MoveTemp(Values);
    Cells=Sorted;
    Commit();
}
void UFieldPack::ServerMove_Implementation(uint8 From,uint8 To,uint8 Expected)
{
    if(!Allowed()||!Expected||At(From)!=Expected||!Cells.IsValidIndex(To)||From==To)return;
    Cells.Swap(From,To);
    Condition.Swap(From,To);
    Commit();
}
void UFieldPack::ServerUse_Implementation(uint8 Cell,uint8 Expected)
{
    if(!Allowed()||!Expected||At(Cell)!=Expected||GetWorld()->GetTimeSeconds()<NextAction)return;
    if(!HealthAt(Cell)&&!(Expected==3&&OwnerHero()->bGliding))return;
    TGuardValue<int> Selected(ActiveCell,Cell);
    if(Expected==2)bLight=!bLight;
    else if(!OwnerHero()->UseGear(Expected))return;
    NextAction=GetWorld()->GetTimeSeconds()+.16;
    if(Expected==4)Cells[Cell]=0;
    Cue(Expected);
    Commit();
}
AFieldDrop* UFieldPack::Nearest() const
{
    const auto* H=OwnerHero();
    const FVector Eyes=H->GetPawnViewLocation();
    double Score=-2.;
    AFieldDrop* Best=nullptr;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TinyGearReach),true,H);
    for(TActorIterator<AFieldDrop> It(GetWorld());It;++It)
    {
        const FVector Reach=It->GetActorLocation()+FVector(0,0,6)-Eyes;
        if(!It->Kind||Reach.SizeSquared()>FMath::Square(290.))continue;
        const double Aim=FVector::DotProduct(H->GetBaseAimRotation().Vector(),Reach.GetSafeNormal());
        const double Rank=Aim-.001*Reach.Size();
        if(Aim<.15||Rank<Score||GetWorld()->LineTraceTestByChannel(Eyes,Eyes+Reach,ECC_Visibility,Params))continue;
        Best=*It;
        Score=Rank;
    }
    return Best;
}
ATinyCharacter* UFieldPack::Neighbor() const
{
    const auto* H=OwnerHero();
    ATinyCharacter* Best=nullptr;
    double Distance=265.;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(*It==H||!It->CanAct())continue;
        const double D=FVector::Dist(It->GetActorLocation(),H->GetActorLocation());
        if(D>Distance)continue;
        FCollisionQueryParams Ray(SCENE_QUERY_STAT(TinyPass),true,H);
        Ray.AddIgnoredActor(*It);
        if(GetWorld()->LineTraceTestByChannel(H->GetPawnViewLocation(),It->GetPawnViewLocation(),ECC_Visibility,Ray))continue;
        Best=*It;
        Distance=D;
    }
    return Best;
}
ATinyItem* UFieldPack::Freight() const
{
    const auto* Mate=Neighbor();
    if(Mate&&Mate->Carry&&Mate->Carry->Holder==Mate&&Mate->Carry->IsHeavy()&&!Mate->Carry->Assistant)return Mate->Carry;
    return nullptr;
}
bool UFieldPack::Interact()
{
    if(!Allowed()||OwnerHero()->Carry)return false;
    if(auto* Load=Freight())return Load->Pair(OwnerHero());
    AFieldDrop* Drop=Nearest();
    if(!Drop)return false;
    if(Fits(Drop->Kind))
    {
        const int Free=Cells.Find(0);
        Condition[Free]=Drop->Remaining;
        Cells[Free]=Drop->Kind;
        Drop->Kind=0;
        Drop->Destroy();
        Cue(6);
        Commit();
    }
    return true;
}
void UFieldPack::ServerDrop_Implementation(uint8 Cell,uint8 Expected,bool bPass)
{
    const auto* H=OwnerHero();
    if(!Allowed()||!Expected||At(Cell)!=Expected||H->bGliding||!H->GetCharacterMovement()->IsMovingOnGround())return;
    if(bPass)
    {
        auto* Mate=Neighbor();
        if(!Mate||!Mate->Pack->Fits(Expected))return;
        const int Free=Mate->Pack->Cells.Find(0);
        Mate->Pack->Condition[Free]=Condition[Cell];
        Mate->Pack->Cells[Free]=Expected;
        Mate->Pack->Commit();
        Mate->Pack->Cue(6);
    }
    else
    {
        const FVector From=H->GetActorLocation();
        const FVector To=From+FRotator(0,H->GetBaseAimRotation().Yaw,0).Vector()*105.;
        FCollisionQueryParams Ignore(SCENE_QUERY_STAT(TinyGearDrop),false,H);
        auto* State=GetWorld()->GetGameState<ATinyState>();
        if(GetWorld()->SweepTestByChannel(From,To,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(24),Ignore))return;
        auto* Drop=AFieldDrop::Place(GetWorld(),Expected,To,Expected==7?State->Round:0);
        if(!Drop)return;
        Drop->Remaining=Condition[Cell];
    }
    Condition[Cell]=100;
    Cells[Cell]=0;
    Cue(6);
    Commit();
}
bool UFieldPack::SubmitNut()
{
    if(!Allowed()||!Has(7))return false;
    Cells[Cells.Find(7)]=0;
    Commit();
    return true;
}
void UFieldPack::ResetCargo()
{
    if(!OwnerHero()->HasAuthority()||!Has(7))return;
    for(uint8& Id:Cells)if(Id==7)Id=0;
    Commit();
}
