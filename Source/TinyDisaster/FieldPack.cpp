#include "FieldPack.h"
#include "TinyCharacter.h"
#include "TinyBot.h"
#include "ExplorerVisual.h"
#include "TinyController.h"
#include "TinyMode.h"
#include "TinyItem.h"
#include "DisasterManager.h"
#include "HouseLife.h"
#include "TinyClimb.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

const FToolSpec& UFieldPack::Spec(uint8 Id)
{
    static const FToolSpec Table[]={
        {TEXT(""),TEXT(""),0,TEXT("Свободно"),TEXT("Free slot"),TEXT("Перетащите сюда предмет"),TEXT("Move an item here")},
        {TEXT("Hook"),TEXT("Grapnel"),245,TEXT("Крюк-кошка"),TEXT("Grappling hook"),TEXT("Наведите прицел на надёжную поверхность. Выстрел стоит 24 ед. выносливости."),TEXT("Aim at a solid surface. Firing costs 24 stamina.")},
        {TEXT("Lamp"),TEXT("SwitchOn"),320,TEXT("Фонарик"),TEXT("Flashlight"),TEXT("Подсвечивает путь под мебелью. Луч следует за взглядом."),TEXT("Light the way under furniture. The beam follows your aim.")},
        {TEXT("Chute"),TEXT("Canopy"),115,TEXT("Парашют"),TEXT("Parachute"),TEXT("Раскройте бумажный купол во время падения. Нажмите ещё раз, чтобы сложить."),TEXT("Deploy the paper canopy while falling. Press again to fold it.")},
        {TEXT("Kit"),TEXT("Bandage"),190,TEXT("Аптечка"),TEXT("First aid kit"),TEXT("Одноразовая перевязка для похода. Эффективность можно улучшить в медпункте."),TEXT("A single-use dressing for the field. Upgrade its healing effect at the clinic.")},
        {TEXT("Rope"),TEXT("Coil"),260,TEXT("Верёвка"),TEXT("Rope"),TEXT("Встаньте на краю лицом к спуску. Спуск стоит 12 ед. выносливости."),TEXT("Stand at the lip and face outwards. A descent costs 12 stamina.")},
        {TEXT("Pack"),TEXT("Satchel"),0,TEXT("Рюкзак"),TEXT("Backpack"),TEXT("Дополнительные ячейки и грузоподъёмность"),TEXT("More slots and carrying capacity")},
        {TEXT("Nut"),TEXT("Pickup"),280,TEXT("Гайка"),TEXT("Hex nut"),TEXT("Доставьте в контейнер под диваном или передайте товарищу."),TEXT("Deliver to the bin under the sofa or give to a teammate.")},
        {TEXT("Sponge"),TEXT("Satchel"),115,TEXT("Плот-губка"),TEXT("Sponge raft"),TEXT("Пристегните плот. На воде он раскроется сам и удержит вас с грузом."),TEXT("Strap on the raft. It deploys on water, even with cargo.")},
        {TEXT("Skiff"),TEXT("Pickup"),165,TEXT("Лодка"),TEXT("Cap skiff"),TEXT("Пристегните лодку. Её меньше сносит, но тяжёлый груз придётся оставить."),TEXT("Strap on the cap skiff for less drift. Set down heavy cargo first.")},
        {TEXT("Paddle"),TEXT("Tension"),85,TEXT("Весло"),TEXT("Paddle"),TEXT("На плоту или в лодке сделайте гребок в сторону прицела. Нужны свободные руки и 5 ед. выносливости."),TEXT("On a raft or skiff, stroke toward the crosshair. Free both hands. Costs 5 stamina.")},
        {TEXT("Foil"),TEXT("HouseCloth"),150,TEXT("Термонагрудник"),TEXT("Foil vest"),TEXT("Наденьте фольгу на подкладке для защиты от горячего пара, жара и холода."),TEXT("Wear the insulated foil vest to resist steam, heat and cold.")},
        {TEXT("Winch"),TEXT("Coil"),185,TEXT("Страховка"),TEXT("Lifeline"),TEXT("Тяните раненого или уносимого водой товарища. В одиночку зацепитесь за берег и подтянитесь к нему."),TEXT("Reel in a downed or drifting teammate. Alone, aim at the bank to pull yourself to safety.")},
        {TEXT("Sling"),TEXT("Ratchet"),145,TEXT("Разгрузка"),TEXT("Load sling"),TEXT("Затяните ремни для быстрой переноски тяжестей. Вдвоём груз всё равно нести легче."),TEXT("Tighten the sling for a faster solo lift. A second carrier still helps.")},
        {TEXT("Searchlight"),TEXT("KitchenSwitch1"),270,TEXT("Прожектор"),TEXT("Searchlight"),TEXT("Три диода бьют дальше обычного луча. Заряд расходуется медленнее."),TEXT("Three diodes give a longer throw and more light per cell.")},
        {TEXT("Lantern"),TEXT("KitchenSwitch2"),160,TEXT("Кемпинг-лампа"),TEXT("Camp lantern"),TEXT("Поставьте у тропы. Свет отпугивает тараканов, но выдаёт вас. Четыре заряда."),TEXT("Place along a path. Light repels roaches but gives you away. Four charges.")},
        {TEXT("Beacon"),TEXT("Confirm"),90,TEXT("Маячок"),TEXT("Trail beacon"),TEXT("Бирюзовый сигнал для друзей. Стрелка указывает на убежище по прямой. Пять зарядов."),TEXT("A teal pulse for teammates. The arrow points straight towards home. Five charges.")},
        {TEXT("Rattle"),TEXT("Ratchet"),110,TEXT("Трещотка"),TEXT("Noise lure"),TEXT("Бросьте в сторону прицела. Звон заводной пружины отвлекает охотников. Три заряда."),TEXT("Cast along your aim. A rattling spring distracts hunters. Three charges.")},
        {TEXT("Shell"),TEXT("KitchenCutlery"),185,TEXT("Латный жилет"),TEXT("Scale mail"),TEXT("Принимает часть удара. Пластины гнутся, после нескольких ударов нужен ремонт."),TEXT("Absorbs part of each hit. Bent plates need repair after several blows.")},
        {TEXT("Felt"),TEXT("HouseCloth"),70,TEXT("Мягкий шаг"),TEXT("Felt soles"),TEXT("Накладки приглушают шаги и вибрации. Войлок стирается при ходьбе."),TEXT("Muffle steps and vibrations. Moving wears the felt out.")},
        {TEXT("DryCell"),TEXT("Change"),0,TEXT("Батарейка"),TEXT("Spare cell"),TEXT("В кармане помещаются четыре элемента питания. Меняйте их и делитесь в рюкзаке."),TEXT("Your pocket holds four spare cells. Replace or share from the backpack.")}
    };
    static_assert(UE_ARRAY_COUNT(Table)==ToolCount);
    return Table[Id<ToolCount?Id:0];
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
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    PrimaryActorTick.TickInterval=.08f;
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
    DOREPLIFETIME(AFieldDrop,ActiveUntil);
    DOREPLIFETIME(AFieldDrop,Grade);
}
void AFieldDrop::ShowItem()
{
    if(Kind)Visual->SetStaticMesh(ToolMesh(Kind));
    SetActorTickEnabled(ActiveUntil>0.);
}
AFieldDrop* AFieldDrop::Place(UWorld* World,uint8 Id,FVector Origin,int32 Round)
{
    if(!World||World->GetNetMode()==NM_Client||Id==0||Id>=UFieldPack::ToolCount||Id==6)return nullptr;
    const auto* Asset=ToolMesh(Id);
    if(!Asset)return nullptr;
    FHitResult Floor;
    if(!World->LineTraceSingleByObjectType(Floor,Origin,Origin-FVector(0,0,390),
        FCollisionObjectQueryParams(ECC_WorldStatic))||Floor.bStartPenetrating||Floor.ImpactNormal.Z<.67)return nullptr;
    const auto Bounds=Asset->GetBounds();
    const FRotator Pose(Id==UFieldPack::Paddle?90.:0.,23.,0.);
    FVector Where=Floor.ImpactPoint+FVector(0,0,Bounds.BoxExtent.Z-Bounds.Origin.Z+1.4);
    if(UFieldPack::KitchenTool(Id)||Id>=UFieldPack::Searchlight)
    {
        // The oar pivot is at its upper grip. Lay the shaft flat and check
        // the full oriented footprint before removing anything from a pack.
        const FVector Center=Floor.ImpactPoint+FVector(0,0,(Id==UFieldPack::Paddle?Bounds.BoxExtent.X:Bounds.BoxExtent.Z)+1.4);
        if(World->OverlapBlockingTestByChannel(Center,Pose.Quaternion(),ECC_Visibility,
            FCollisionShape::MakeBox(Bounds.BoxExtent)))return nullptr;
        Where=Center-Pose.RotateVector(Bounds.Origin);
    }
    auto* Drop=World->SpawnActor<AFieldDrop>(Where,Pose);
    if(Drop){Drop->Kind=Id;Drop->Contract=Round;Drop->ShowItem();}
    return Drop;
}

UFieldPack::UFieldPack()
{
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
    Cells={1,2,3,4,5,0};
    Condition.Init(100,Slots);
    Grades.Init(0,ToolCount);
}
ATinyCharacter* UFieldPack::OwnerHero() const {return CastChecked<ATinyCharacter>(GetOwner());}
void UFieldPack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UFieldPack,Cells,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,Condition,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,LitSlot,COND_OwnerOnly);
    DOREPLIFETIME(UFieldPack,Grades);
    DOREPLIFETIME(UFieldPack,Outfit);
    DOREPLIFETIME(UFieldPack,Bag);
    DOREPLIFETIME(UFieldPack,Hat);
    DOREPLIFETIME(UFieldPack,Accent);
    DOREPLIFETIME(UFieldPack,bLight);
    DOREPLIFETIME(UFieldPack,LitKind);
    DOREPLIFETIME(UFieldPack,GlowCharge);
    DOREPLIFETIME_CONDITION(UFieldPack,Spares,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,ShellSlot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,FeltSlot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,DeckSlot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,FoilSlot,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFieldPack,HaulSlot,COND_OwnerOnly);
    DOREPLIFETIME(UFieldPack,Worn);
    DOREPLIFETIME(UFieldPack,Hull);
    DOREPLIFETIME(UFieldPack,StrokeEnd);
    DOREPLIFETIME(UFieldPack,LineEnd);
    DOREPLIFETIME(UFieldPack,Anchor);
    DOREPLIFETIME(UFieldPack,Towed);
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
    Beam->SetInnerConeAngle(17);
    Beam->SetCastShadows(false);
    Beam->SetVisibility(false);
    Beam->RegisterComponent();
    // Lens scatter lights the wrist and the side of the pack. It follows
    // the spot's visibility and shares its low-voltage envelope.
    auto* Spill=NewObject<UPointLightComponent>(Hero);
    Spill->SetupAttachment(Beam);
    Spill->SetRelativeLocation(FVector(-64,72,38));
    Spill->SetLightColor(FLinearColor(1.f,.73f,.49f));
    Spill->SetAttenuationRadius(320.f);
    Spill->SetSourceRadius(18.f);
    Spill->SetIntensity(0.f);
    Spill->SetCastShadows(false);
    Spill->SetVisibility(false);
    Spill->RegisterComponent();
    Icons.SetNum(ToolCount);
    for(int Id=1;Id<ToolCount;Id++)
    {
        const TCHAR* Name=Spec(Id).Asset;
        Icons[Id]=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Gear/T_%s.T_%s"),Name,Name));
    }
}
void UFieldPack::DrainBattery(float Dt,float Night)
{
    if(!bLight||!GetOwner()->HasAuthority()||BeamPower()<=0.f)return;
    if(const auto* State=GetWorld()->GetGameState<ATinyState>();State&&State->DeliveredMask==7)return;
    // An automatic boost increases the output at the cost of runtime.
    LampSeconds+=Dt*(1.f+Night*(LitKind==Searchlight?2.f:3.f));
    const float Interval=LampMinutes(LitKind)*.6f;
    if(LampSeconds<Interval)return;
    const int Cost=FMath::FloorToInt(LampSeconds/Interval);
    LampSeconds-=Cost*Interval;
    if(WearSlot(LitSlot,Cost))
    {
        if(HealthAt(LitSlot)==15||!HealthAt(LitSlot))Cue(2);
        Commit();
    }
}
void UFieldPack::TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,TickType,Tick);
    const auto* H=OwnerHero();
    const auto* Manager=bLight?ADisasterManager::Find(GetWorld()):nullptr;
    const float Night=Manager&&Manager->Life?Manager->Life->Night():0.f;
    DrainBattery(Dt,Night);
    if(H->HasAuthority())TickEquipment(Dt);
    if(!Beam)return;
    AnimateEquipment(Dt);
    if(bLight&&LitKind&&(BeamGrade!=Rank(LitKind)||TorchMesh!=LitKind))
    {
        BeamGrade=Rank(LitKind);
        TorchMesh=LitKind;
        Torch->SetStaticMesh(ToolMesh(LitKind));
        Beam->SetRelativeLocation(FVector(LitKind==Searchlight?22.:19.,0,0));
        Beam->SetLightColor(LitKind==Searchlight?FLinearColor(.86f,.95f,1.f):FLinearColor(1.f,.88f,.65f));
        Beam->SetAttenuationRadius(BeamRange());
        Beam->SetOuterConeAngle(LitKind==Searchlight?38.f:32.f);
        Beam->SetCastShadows(H->IsLocallyControlled()&&H->IsPlayerControlled());
        LastPower=-1.f;
    }
    const bool On=bLight&&H->Explorer&&H->Explorer->LightInHand();
    const bool Eyes=H->IsLocallyControlled()&&H->bFirstPerson;
    Torch->SetVisibility(On);
    if(Beam->IsVisible()!=On)Beam->SetVisibility(On,true);
    if(On)
    {
        const float Power=BeamPower()*(1.f+6.8f*Night);
        if(FMath::Abs(Power-LastPower)>.01f)
        {
            LastPower=Power;
            Beam->SetIntensity(88000.f*Power*FMath::Square(float(BeamRange())/2600.f));
            for(USceneComponent* Child:Beam->GetAttachChildren())
                if(auto* Spill=Cast<UPointLightComponent>(Child))Spill->SetIntensity(178.f*Power);
        }
        FTransform Pose=H->Explorer->LampPose();
        Pose.SetScale3D(Pose.GetScale3D()*FVector(1.+.06*BeamGrade,1.,1.));
        Torch->SetWorldTransform(Pose);
        Beam->SetRelativeRotation(FRotator(Eyes?0.:-4.,0.,0.));
    }
    if(KitTime>0)
    {
        KitTime=FMath::Max(0.f,KitTime-Dt);
        const float Phase=FMath::Sin(KitTime*UE_PI/1.1f);
        Pouch->SetRelativeLocationAndRotation(FVector(30+14*Phase,4,10+22*Phase),FRotator(-32*Phase,178,0));
        Pouch->SetVisibility(KitTime>0&&!Eyes);
    }
}
void UFieldPack::Configure(const TArray<uint8>& Tiers,uint8 Coat,uint8 Satchel,uint8 Cap,uint8 Trim)
{
    if(!GetOwner()->HasAuthority())return;
    // Reject changes that would discard tools from upgraded pockets.
    const int NewRank=Tiers.IsValidIndex(6)?FMath::Min<int>(2,Tiers[6]):0;
    if(Weight()>Capacity+400*NewRank)return;
    const int Count=Slots+NewRank;
    for(int I=Count;I<Cells.Num();++I)if(Cells[I])return;
    for(int I=1;I<ToolCount;++I)Grades[I]=Tiers.IsValidIndex(I)?FMath::Min<int>(2,Tiers[I]):0;
    Outfit=FMath::Min<int>(2,Coat);
    Bag=FMath::Min<int>(2,Satchel);
    Hat=FMath::Min<int>(2,Cap);
    Accent=FMath::Min<int>(2,Trim);
    Cells.SetNumZeroed(Count);
    const int Old=Condition.Num();
    Condition.SetNum(Count);
    for(int I=Old;I<Count;++I)Condition[I]=100;
    GetOwner()->ForceNetUpdate();
}
int UFieldPack::WorkingSlot(uint8 Id) const
{
    if(Id)for(int I=0;I<Cells.Num();++I)if(Cells[I]==Id&&HealthAt(I))return I;
    return INDEX_NONE;
}
void UFieldPack::Wear(uint8 Id,int Amount)
{
    // The RPC debits the selected instance and commits once with the action.
    const int Slot=At(ActiveCell)==Id?ActiveCell:WorkingSlot(Id);
    if(WearSlot(Slot,Amount)&&ActiveCell==INDEX_NONE)Commit();
}
bool UFieldPack::WearSlot(int Index,int Cost)
{
    if(!GetOwner()->HasAuthority()||!Durable(At(Index))||!HealthAt(Index)||Cost<=0)return false;
    Condition[Index]=FMath::Max(0,HealthAt(Index)-Cost);
    return true;
}
void UFieldPack::ServerRepair_Implementation(uint8 Slot,uint8 Id)
{
    if(!Allowed()||At(Slot)!=Id||!Durable(Id)||HealthAt(Slot)>=100)return;
    auto* PC=Cast<ATinyController>(OwnerHero()->GetController());
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    if(PC&&PC->Profile&&State)
        PC->ServerTrade(0,260+Slot,PC->Profile->Personal.Revision,State->StoryStep+10*State->BaseLevel);
}
bool UFieldPack::Repair(int Slot)
{
    if(!GetOwner()->HasAuthority()||!Durable(At(Slot))||HealthAt(Slot)>=100)return false;
    Condition[Slot]=100;
    Commit();
    return true;
}
bool UFieldPack::Supply(uint8 Id)
{
    if(!GetOwner()->HasAuthority()||Id==7||!Fits(Id))return false;
    if(Id==DryCell){++Spares;Commit();return true;}
    const int Free=Cells.Find(0);
    Cells[Free]=Id;
    Condition[Free]=100;
    Commit();
    return true;
}
int32 UFieldPack::Weight() const
{
    int32 Total=0;
    for(uint8 Id:Cells)Total+=Spec(Id).Grams;
    return Total;
}
bool UFieldPack::Fits(uint8 Id) const
{
    if(Id==DryCell)return Spares<SpareLimit;
    return Id&&Id<DryCell&&Id!=6&&Cells.Contains(0)&&Weight()+Spec(Id).Grams<=MaxWeight();
}
bool UFieldPack::Allowed() const
{
    const auto* State=GetWorld()->GetGameState<ATinyState>();
    const auto* H=OwnerHero();
    const auto* PC=Cast<ATinyController>(H->GetController());
    const bool Ready=PC?PC->Visitor.IsValid():Cast<ATinyBot>(H->GetController())!=nullptr;
    return H->HasAuthority()&&Ready&&State&&!State->bLobby&&
        State->DeliveredMask!=7&&H->CanAct()&&!H->Casualty;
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
    if(!Flashlight(At(LitSlot))||!HealthAt(LitSlot)){bLight=false;LitSlot=INDEX_NONE;}
    LitKind=bLight?At(LitSlot):0;
    GlowCharge=bLight?HealthAt(LitSlot):0;
    if((At(DeckSlot)!=Sponge&&At(DeckSlot)!=Skiff)||!HealthAt(DeckSlot))
    {
        DeckSlot=INDEX_NONE;
        Hull=0;
        StrokeEnd=0.;
    }
    if(At(FoilSlot)!=Foil||!HealthAt(FoilSlot))FoilSlot=INDEX_NONE;
    if(At(HaulSlot)!=Sling||!HealthAt(HaulSlot))HaulSlot=INDEX_NONE;
    if(At(ShellSlot)!=Shell||!HealthAt(ShellSlot))ShellSlot=INDEX_NONE;
    if(At(FeltSlot)!=Felt||!HealthAt(FeltSlot))FeltSlot=INDEX_NONE;
    Worn=(FoilSlot>=0?1:0)|(HaulSlot>=0?2:0)|(ShellSlot>=0?4:0)|(FeltSlot>=0?8:0);
    if(LineEnd>0.&&!Cells.Contains(Winch))ClearLifeline();
    H->ForceNetUpdate();
    if(auto* PC=Cast<ATinyController>(H->GetController()))PC->StorePack(Cells,Condition);
}
void UFieldPack::Restore(const TArray<uint8>& Saved,const TArray<uint8>& Health)
{
    if(!OwnerHero()->HasAuthority()||Saved.Num()<Slots||Saved.Num()>MaxSlots())return;
    int32 Sum=0;
    for(uint8 Id:Saved)
    {
        if(Id>=DryCell||Id==6)return;
        Sum+=Spec(Id).Grams;
    }
    if(Sum>MaxWeight())return;
    Cells=Saved;
    Cells.SetNumZeroed(MaxSlots());
    for(int I=0;I<MaxSlots();++I)
        Condition[I]=Durable(At(I))&&Health.IsValidIndex(I)?FMath::Min<int>(100,Health[I]):100;
    LitSlot=INDEX_NONE;
    bLight=false;
    DeckSlot=FoilSlot=HaulSlot=ShellSlot=FeltSlot=INDEX_NONE;
    LitKind=GlowCharge=0;
    Worn=0;
    Hull=0;
    StrokeEnd=0.;
    ClearLifeline();
    GetOwner()->ForceNetUpdate();
}
void UFieldPack::ServerOrder_Implementation(const TArray<uint8>& Order)
{
    if(!Allowed()||bOrdered||Order.Num()<Slots||Order.Num()>LargestPack)return;
    bOrdered=true;
    // A guest may only request a permutation of what this server has issued.
    auto Left=Cells;
    auto Previous=Condition;
    const int OldLight=LitSlot;
    const int OldDeck=DeckSlot,OldFoil=FoilSlot,OldHaul=HaulSlot;
    const int OldShell=ShellSlot,OldFelt=FeltSlot;
    Cells.Init(0,MaxSlots());
    Condition.Init(100,MaxSlots());
    auto Assign=[&](int From,int To){
        if(From==OldLight)LitSlot=To;
        if(From==OldDeck)DeckSlot=To;
        if(From==OldFoil)FoilSlot=To;
        if(From==OldHaul)HaulSlot=To;
        if(From==OldShell)ShellSlot=To;
        if(From==OldFelt)FeltSlot=To;
        Cells[To]=Left[From];
        Condition[To]=Previous[From];
        Left[From]=0;
    };
    for(int I=0;I<FMath::Min(Order.Num(),MaxSlots());++I)
    {
        if(!Order[I])continue;
        const int From=Left.Find(Order[I]);
        if(From!=INDEX_NONE)Assign(From,I);
    }
    for(int I=0;I<Left.Num();++I)if(Left[I])Assign(I,Cells.Find(0));
    Commit();
}
void UFieldPack::ServerMove_Implementation(uint8 From,uint8 To,uint8 Expected)
{
    if(!Allowed()||!Expected||At(From)!=Expected||!Cells.IsValidIndex(To)||From==To)return;
    Cells.Swap(From,To);
    Condition.Swap(From,To);
    if(LitSlot==From)LitSlot=To;
    else if(LitSlot==To)LitSlot=From;
    for(int8* Slot:{&DeckSlot,&FoilSlot,&HaulSlot,&ShellSlot,&FeltSlot})
    {
        if(*Slot==From)*Slot=To;
        else if(*Slot==To)*Slot=From;
    }
    Commit();
}
void UFieldPack::ServerUse_Implementation(uint8 Cell,uint8 Expected)
{
    if(!Allowed()||!Expected||At(Cell)!=Expected||GetWorld()->GetTimeSeconds()<NextAction)return;
    if(!HealthAt(Cell)&&!(Expected==3&&OwnerHero()->bGliding))return;
    TGuardValue<int> Selected(ActiveCell,Cell);
    if(Flashlight(Expected))
    {
        bLight=!IsLit(Cell);
        LitSlot=bLight?Cell:INDEX_NONE;
    }
    else if(NightTool(Expected))
    {
        if(!UseNightTool(Cell,Expected))return;
    }
    else if(KitchenTool(Expected))
    {
        if(!UseKitchenTool(Cell,Expected))return;
    }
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
        if(It->ActiveUntil>0.)continue;
        const FVector Reach=(It->Kind>=Sponge?It->Visual->Bounds.Origin:It->GetActorLocation()+FVector(0,0,6))-Eyes;
        if(!It->Kind||Reach.SizeSquared()>FMath::Square(290.))continue;
        const double Aim=FVector::DotProduct(H->GetBaseAimRotation().Vector(),Reach.GetSafeNormal());
        const double Priority=Aim-.001*Reach.Size();
        if(Aim<.15||Priority<Score||GetWorld()->LineTraceTestByChannel(Eyes,Eyes+Reach,ECC_Visibility,Params))continue;
        Best=*It;
        Score=Priority;
    }
    return Best;
}
ATinyCharacter* UFieldPack::Neighbor(bool bForPass) const
{
    const auto* H=OwnerHero();
    ATinyCharacter* Best=nullptr;
    double Distance=265.;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(*It==H||!It->CanAct())continue;
        if(bForPass)
        {
            // Bots can share a lift but have no persistent pack or give-back action.
            // Remote player controllers exist only on the owning client and server.
            const auto* Identity=It->GetPlayerState();
            if(!Identity||Identity->IsABot())continue;
            if(H->HasAuthority()&&!Cast<ATinyController>(It->GetController()))continue;
        }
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
        const bool Battery=Drop->Kind==DryCell;
        if(Battery)++Spares;
        else
        {
            const int Free=Cells.Find(0);
            Condition[Free]=Drop->Remaining;
            Cells[Free]=Drop->Kind;
        }
        Drop->Kind=0;
        Drop->Destroy();
        Cue(Battery?int(DryCell):6);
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
        auto* Mate=Neighbor(true);
        if(!Mate||!Mate->Pack->Allowed()||!Mate->Pack->Fits(Expected))return;
        const int Free=Mate->Pack->Cells.Find(0);
        Mate->Pack->Condition[Free]=Condition[Cell];
        Mate->Pack->Cells[Free]=Expected;
        Condition[Cell]=100;
        Cells[Cell]=0;
        Commit();
        Mate->Pack->Commit();
        Mate->Pack->Cue(6);
        Cue(6);
        return;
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
