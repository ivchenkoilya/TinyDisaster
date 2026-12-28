#include "TinyController.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "TinyItem.h"
#include "FieldPack.h"

namespace Hideout
{
    // All costs are in whole units. Tool keys match UFieldPack::Spec.
    struct FPlan
    {
        int Id,Level,Chapter,Parts;
        const TCHAR *Ru,*En;
    };
    constexpr FPlan Plans[]={
        {4,1,0,1,TEXT("Марля и пластырь"),TEXT("Gauze and tape")},
        {1,1,0,2,TEXT("Скрепка и нить"),TEXT("Clip and thread")},
        {2,1,1,2,TEXT("Светодиод и батарейка"),TEXT("LED and cell")},
        {5,1,0,1,TEXT("Шнур и карабин"),TEXT("Cord and clasp")},
        {3,2,1,2,TEXT("Бумага и стропы"),TEXT("Paper and lines")}
    };
    struct FGrade
    {
        int Id;
        FHideoutCost Cost[2];
        int Level[2],Chapter[2];
        const TCHAR *Ru,*En,*UnitRU,*UnitEN;
        int Stats[3];
    };
    constexpr FGrade Tree[]={
        {1,{{80,3},{155,7,1}},{1,3},{0,3},TEXT("Инструменты"),TEXT("Tools"),TEXT("см зацепа"),TEXT("cm reach"),{200,230,260}},
        {6,{{95,3},{165,6,1}},{1,3},{0,2},TEXT("Рюкзаки"),TEXT("Packs"),TEXT("г нагрузки"),TEXT("g capacity"),{1500,1900,2300}},
        {4,{{65,2},{115,4}},{1,2},{0,1},TEXT("Медицина"),TEXT("Medical"),TEXT("ед. здоровья"),TEXT("HP restored"),{65,78,91}},
        {3,{{70,3},{135,5}},{1,3},{0,2},TEXT("Передвижение"),TEXT("Mobility"),TEXT("скорость снижения"),TEXT("sink rate"),{252,224,196}},
        {5,{{80,3},{160,6,1}},{2,3},{0,3},TEXT("Защита"),TEXT("Protection"),TEXT("% защиты"),TEXT("% reduction"),{0,9,18}},
        {2,{{65,2},{130,5}},{1,2},{0,1},TEXT("Инструменты"),TEXT("Tools"),TEXT("мин. света"),TEXT("min light"),{10,15,20}}
    };
    constexpr int Thresholds[]={0,200,550,1000,1600,2300,3200,4300,5600,7100};
    constexpr FHideoutCost BuildCost[]={{},{90,3},{165,6,1}};
    constexpr int BuildStory[]={0,1,4};
    constexpr FHideoutCost StoryCost[]={{},{0,2},{},{0,3,1},{},{},{}};
    constexpr FHideoutCost Clinic{15},Fix{0,1},Dye{60},Visit{25,2,0,50};
    constexpr FHideoutCost Prizes[]={{120,6,0,250},{175,9,1,340},{285,15,1,560},{450,23,2,900},{240,12,2,500}};
    constexpr FHideoutCost Optional{55,3,0,90};
    FHideoutCost Payout(int Route,bool Bonus)
    {
        auto Pay=Prizes[Route==14?1:Route<=10?0:FMath::Clamp(Route-9,0,4)];
        if(Route>=11&&Bonus){Pay.Crumbs+=Optional.Crumbs;Pay.Scrap+=Optional.Scrap;Pay.XP+=Optional.XP;}
        return Pay;
    }
    FString StationName(int Station,bool English)
    {
        static const TCHAR* Ru[]={TEXT("Верстак"),TEXT("Магазин"),TEXT("Склад"),TEXT("Медпункт"),TEXT("Контракты"),TEXT("Лаборатория"),TEXT("Гардероб"),TEXT("Трофеи")};
        static const TCHAR* En[]={TEXT("Workbench"),TEXT("Outfitter"),TEXT("Storage"),TEXT("Clinic"),TEXT("Contracts"),TEXT("Laboratory"),TEXT("Wardrobe"),TEXT("Trophies")};
        return (English?En:Ru)[FMath::Clamp(Station,0,7)];
    }
    FString Story(int Step,bool English)
    {
        static const TCHAR* Ru[]={TEXT("Осмотрите преобразователь в лаборатории"),TEXT("Сведите дорожки схемы на верстаке"),TEXT("Возьмите заказ на электронику у доски"),TEXT("Соберите модуль на верстаке в мастерской"),TEXT("Запустите первый опыт в лаборатории"),TEXT("Прочитайте отчёт о сбое"),TEXT("Далее понадобится стабилизатор поля")};
        static const TCHAR* En[]={TEXT("Inspect the converter in the lab"),TEXT("Reconnect the traces at the workbench"),TEXT("Take the electronics contract at the board"),TEXT("Build the module in a tier 2 workshop"),TEXT("Run a first test in the lab"),TEXT("Review the fault log"),TEXT("Next up · a field stabilizer")};
        return (English?En:Ru)[FMath::Clamp(Step,0,6)];
    }
}
int32 FExplorerRecord::Level() const
{
    int Level=0;
    for(int Value:Hideout::Thresholds)if(XP>=Value)++Level;
    return FMath::Max(1,Level);
}
FString FHideoutCost::Label() const
{
    TArray<FString> Parts;
    if(Crumbs)Parts.Add(FString::FromInt(Crumbs)+TEXT(" CRUMBS"));
    if(Scrap)Parts.Add(FString::FromInt(Scrap)+TEXT(" SCRAP"));
    if(Core)Parts.Add(FString::FromInt(Core)+TEXT(" CORE"));
    if(XP)Parts.Add(FString::FromInt(XP)+TEXT(" XP"));
    return FString::Join(Parts,TEXT("   ·   "));
}

void ATinyController::Catalog(int32 Station,TArray<FBenchEntry>& List) const
{
    using namespace Hideout;
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* S=GetWorld()->GetGameState<ATinyState>();
    if(!S||!H||!Profile||Profile->Personal.Tiers.Num()!=7)return;
    const auto& R=Profile->Personal;
    const int Step=S->StoryStep;
    auto* P=H->Pack.Get();
    auto Add=[&](int Id,EBench Type,int Value,FString Name,FString Group,FString Description,FString Stat,FHideoutCost Cost,int Mesh,int Level=1,int Chapter=0)->FBenchEntry&
    {
        auto& E=List.Add_GetRef(FBenchEntry{Id,Type,Value,Name,Group,Description,Stat,Cost,FString(),Mesh});
        if(R.Level()<Level)E.Lock=L(TEXT("Нужен уровень "),TEXT("Requires level "))+FString::FromInt(Level);
        else if(Step<Chapter)E.Lock=Story(Step,bEnglish);
        else if(R.Crumbs<Cost.Crumbs||R.Scrap<Cost.Scrap||R.Core<Cost.Core)E.Lock=L(TEXT("Недостаточно ресурсов"),TEXT("More resources needed"));
        return E;
    };
    const auto GearName=[&](int Id){const auto& Tool=P->Spec(Id);return L(Tool.Ru,Tool.En);};
    const FString Status=L(TEXT("Глава 01   /   Ошибка масштаба"),TEXT("Chapter 01   /   Scale fault"));
    const FString Done=L(TEXT("Готово"),TEXT("Complete"));
    const FString Locked=L(TEXT("Только ведущий"),TEXT("Host only"));
    if(Station==5||(Station==0&&(Step==1||Step==3)))
    {
        static const TCHAR* Ru[]={
            TEXT("Импульс втянул нас в поле прибора. Чтобы вернуть прежний рост, придётся восстановить контур. Снимите обгоревшую крышку."),
            TEXT("Под слоем копоти видны знаки питания, логики и привода. Восстановите медные дорожки, чтобы прочесть схему."),
            TEXT("Для проверки контура нужен ток батарейки, логика микрочипа и привод из шестерни. Заказ появился на доске."),
            TEXT("Соедините найденные питание и контроллер с шестернёй привода. Закрепите на общей плате один CORE."),
            TEXT("Подаём короткий импульс на тестовый образец. Если контур устойчив, кольцо должно удержать масштаб."),
            TEXT("Размер образца изменился лишь на миг. Датчик зафиксировал дрейф фазы. Следующая цель — стабилизатор и эталон длины."),
            TEXT("Модуль исправен, но включать полный ток ещё опасно. Чтобы снова стать большими, нам нужен стабильный контур.")};
        static const TCHAR* En[]={
            TEXT("A pulse pulled us into the field. To get back to full size we need the scale circuit. Remove the scorched cover."),
            TEXT("Power, logic and drive marks survived. Rebuild the copper traces to recover the drawing."),
            TEXT("We need battery power, a controller and a gear for the drive. Check the contract board."),
            TEXT("Mount the recovered cell, controller and gear drive on one CORE to make the diagnostic module."),
            TEXT("Pulse a test sample. A steady field should hold the new scale in the ring."),
            TEXT("The sample grew for an instant. Phase drift detected. We need a stabilizer and a reference length next."),
            TEXT("Diagnostics are online. Full power is unsafe until the field is stable. We still need to get back to full size.")};
        const int Targets[]={5,0,4,0,5,5,5};
        auto& E=Add(100+Step,Station==Targets[Step]&&Step!=6?EBench::Analyze:EBench::Read,Step,Story(Step,bEnglish),Status,L(Ru[Step],En[Step]),
            FString::Printf(TEXT("%02d   /   06     ·     "),Step)+StationName(Targets[Step],bEnglish),StoryCost[Step],Step>=3?18:15);
        if(Step==3&&S->BaseLevel<2)E.Lock=L(TEXT("Нужна мастерская II"),TEXT("Workshop II required"));
    }
    if(Station==5||Station==1)
    {
        const int Tier=S->BaseLevel;
        for(int I=1;I<=2;++I)
        {
            auto& B=Add(120+I,EBench::Improve,I,I==1?L(TEXT("Мастерская II"),TEXT("Workshop II")):L(TEXT("Лаборатория III"),TEXT("Laboratory III")),
                L(TEXT("Развитие убежища"),TEXT("Hideout")),
                I==1?L(TEXT("Установите лупу и рабочую лампу для пайки диагностической платы."),TEXT("Install a loupe and a work light to solder the diagnostic board.")):
                     L(TEXT("Добавьте распределительный щит. Его питание откроет точную настройку фонаря и крюка."),TEXT("Fit a switchboard to enable fine adjustment of lamps and hooks.")),
                FString::Printf(TEXT("LEVEL   %d    →    %d"),I,I+1),BuildCost[I],18+I,1,BuildStory[I]);
            if(Tier>I)B.Lock=Done;
            else if(Tier<I)B.Lock=L(TEXT("Сначала мастерская II"),TEXT("Build workshop II first"));
            else if(!IsRoomHost())B.Lock=Locked;
        }
    }
    if(Station==0||Station==3||Station==2)
    {
        if(Station==3)
        {
            auto& E=Add(160,EBench::Treat,0,L(TEXT("Перевязка"),TEXT("Treatment")),StationName(3,bEnglish),
                L(TEXT("Восстановить здоровье в убежище без расхода походной аптечки."),TEXT("Recover at home without spending a field kit.")),FString::Printf(TEXT("%.0f   →   100 HP"),H->Health),Clinic,13);
            if(H->Health>=100.f)E.Lock=L(TEXT("Здоровье в норме"),TEXT("Full health"));
        }
        for(const auto& Plan:Plans)
        {
            int I=Plan.Id;
            if(Station==3&&I!=4)continue;
            bool Bin=Station==2;
            auto& E=Add((Bin?200:220)+I,Bin?EBench::Parts:EBench::Build,I,Bin?L(Plan.Ru,Plan.En):GearName(I),
                Bin?L(TEXT("Комплект деталей"),TEXT("Parts bundle")):L(TEXT("Чертёж"),TEXT("Blueprint")),
                Bin?L(TEXT("Отобрать из лома комплект для сборки. Верстак расходует один комплект."),TEXT("Sort scrap into parts. One bundle is needed per build.")):
                    L(P->Spec(I).UseRu,P->Spec(I).UseEn),
                (Bin?GearName(I):L(Plan.Ru,Plan.En))+FString::Printf(TEXT("   ·   × %d"),R.Materials[I]),Bin?FHideoutCost{0,Plan.Parts}:FHideoutCost{},I,Plan.Level,Plan.Chapter);
            if(Bin&&R.Materials[I]>=99)E.Lock=L(TEXT("Полный склад"),TEXT("Storage full"));
            if(!Bin&&E.Lock.IsEmpty())
            {
                if(!R.Materials[I])E.Lock=L(TEXT("Сначала подготовьте детали на складе"),TEXT("Prepare parts in storage first"));
                else if(!P->Fits(I))E.Lock=L(TEXT("Освободите место в рюкзаке"),TEXT("Free up pack space"));
            }
        }
    }
    if(Station==0)
    {
        for(int I=0;I<P->Cells.Num();++I)
            if(UFieldPack::Durable(P->At(I)))
            {
                auto& E=Add(260+I,EBench::Mend,I,GearName(P->At(I)),L(TEXT("Ремонт"),TEXT("Repair")),
                    L(TEXT("Заменить изношенные детали и восстановить заряд."),TEXT("Replace worn parts and recharge.")),
                    FString::Printf(TEXT("#%d   ·   %d%%    →    100%%"),I+1,P->HealthAt(I)),Fix,P->At(I));
                if(P->HealthAt(I)>=100)E.Lock=L(TEXT("В ремонте не нуждается"),TEXT("Good condition"));
            }
    }
    if(Station==0||Station==1||Station==3)
    {
        for(const auto& Spec:Tree)
        {
            int I=Spec.Id,N=R.Tiers[I],Next=FMath::Min(N+1,2);
            if(Station==3&&I!=4)continue;
            auto Name=I==5?L(TEXT("Пробковые накладки"),TEXT("Cork padding")):GearName(I);
            FString Desc;
            switch(I)
            {
                case 1: Desc=L(TEXT("Усиленная катушка тянет быстрее и медленнее изнашивается."),TEXT("A reinforced spool pulls faster with less wear."));break;
                case 2: Desc=L(TEXT("Ёмкий элемент продлевает работу и увеличивает дальность луча."),TEXT("A higher capacity cell extends battery life and throw."));break;
                case 3: Desc=L(TEXT("Управляемые стропы смягчают посадку и помогают поворачивать."),TEXT("Trim lines improve steering and soften landings."));break;
                case 4: Desc=L(TEXT("Новая укладка повышает эффективность каждой аптечки."),TEXT("More efficient dressing improves each medical kit."));break;
                case 5: Desc=L(TEXT("Амортизация гасит часть удара. Сильные удары по-прежнему опасны."),TEXT("Spread part of an impact. Heavy blows remain dangerous."));break;
                case 6: Desc=L(TEXT("Каждая секция добавляет одну ячейку и 400 г нагрузки."),TEXT("Each section adds a slot and 400 g of capacity."));break;
            }
            auto& E=Add(300+I,EBench::Buy,I,Name,L(Spec.Ru,Spec.En)+FString::Printf(TEXT("   ·   MK %d"),N+1),Desc,
                FString::Printf(TEXT("%d    →    %d   "),Spec.Stats[N],Spec.Stats[Next])+L(Spec.UnitRU,Spec.UnitEN),
                Spec.Cost[Next-1],I==5?6:I,Spec.Level[Next-1],Spec.Chapter[Next-1]);
            if(N>=2)E.Lock=Done;
            else if((I==1||I==2)&&N==1&&S->BaseLevel<3)E.Lock=L(TEXT("Нужна лаборатория III"),TEXT("Requires lab III"));
        }
    }

    if(Station==1||Station==6)
    {
        for(int I=0;I<4;++I)
        {
            const TCHAR* Ru[]={TEXT("Куртка"),TEXT("Рюкзак"),TEXT("Кепка"),TEXT("Окантовка")};
            const TCHAR* En[]={TEXT("Jacket"),TEXT("Pack"),TEXT("Cap"),TEXT("Trim")};
            for(int J=Station==1?1:0;J<3;++J)
            {
                int Code=I*3+J;
                bool Owned=!J||(R.Paint&(1<<Code));
                FString Tone=J==0?L(TEXT("Исходный"),TEXT("Original")):
                    I==3?(J==1?L(TEXT("Мёд"),TEXT("Honey")):L(TEXT("Платина"),TEXT("Platinum"))):
                    I==0?(J==1?L(TEXT("Вариант II"),TEXT("Variant II")):L(TEXT("Вариант III"),TEXT("Variant III"))):
                    J==1?L(TEXT("Бирюза"),TEXT("Teal")):L(TEXT("Терракота"),TEXT("Rust"));
                auto& E=Add(340+Code,EBench::Dress,Code,L(Ru[I],En[I])+TEXT("   /   ")+Tone,L(TEXT("Косметика"),TEXT("Cosmetics")),
                    L(TEXT("Цвет видят и ваши напарники. Вы сможете сменить его в гардеробе."),TEXT("Visible to your crewmates. Swap colors in your wardrobe.")),
                    Owned?L(TEXT("В коллекции"),TEXT("Owned")):L(TEXT("Купить и надеть"),TEXT("Buy and equip")),Owned?FHideoutCost{}:Dye,40+Code);
                if(R.Dress[I]==J)E.Lock=L(TEXT("Надето"),TEXT("Equipped"));
                else if(!Owned&&(Code==1||Code==5||Code==7))E.Lock=L(TEXT("Награда за достижение"),TEXT("Achievement reward"));
            }
        }
    }
    if(Station==4)
    {
        for(int I:{13,11,12,14,10,0,1,2,3,4,5,6,7,8,9})
        {
            FString Category=I==13?Status:I==12?L(TEXT("Сложный маршрут"),TEXT("Expert")):I==11?L(TEXT("Свободная вылазка"),TEXT("Open route")):L(TEXT("Побочный заказ"),TEXT("Side job"));
            FString Desc;
            if(I==13)Desc=L(TEXT("Проверьте наводки, доставьте компоненты и измерьте фоновый сигнал без сетевого питания."),TEXT("Trace interference, retrieve parts and sample the signal with mains power off."));
            else if(I==14)Desc=L(TEXT("Отыщите пострадавшего по сигналу SOS. Поднимите его и отнесите на базу."),TEXT("Track the SOS signal. Carry the injured scout back home."));
            else if(I==10)Desc=L(TEXT("Верните три модуля, настройте импульс у ящика или на клавиатуре и проверьте сигнал."),TEXT("Fit the three modules, calibrate at the bin or on the keyboard, then test the pulse."));
            else if(I>=11)Desc=L(TEXT("Чередуйте спасение, разведку и доставку. Проверьте связь у голубого маяка ради премии."),TEXT("Alternate rescues, surveys and deliveries. Test the radio at the blue beacon for a bonus."));
            else Desc=L(TEXT("Короткое задание в гостиной. Задачи и ориентиры открываются клавишей "),TEXT("Short job in the living room. Open tasks and markers with "))+KeyText(EKeys::CapsLock)+TEXT(".");
            auto& E=Add(400+I,EBench::Mission,I,S->Title(I,bEnglish),Category,Desc,Payout(I,false).Label(),{},14);
            if(I==13&&Step!=2)E.Lock=Step>2?Done:Story(Step,bEnglish);
            else if(I==S->Route)E.Lock=L(TEXT("Текущий маршрут"),TEXT("Current route"));
            else if(!IsRoomHost())E.Lock=Locked;
        }
    }
    if(Station==7)
    {
        Add(500,EBench::Read,0,L(TEXT("Личное дело"),TEXT("Explorer record")),FString::Printf(TEXT("LV %d   /   %d XP"),R.Level(),R.XP),
            bEnglish?FString::Printf(TEXT("Expeditions   %d\nCrafts   %d\nRepairs   %d"),R.Runs,R.Crafted,R.Repairs):
                FString::Printf(TEXT("Экспедиций завершено   %d\nСоздано предметов   %d\nРемонтов   %d"),R.Runs,R.Crafted,R.Repairs),
            L(TEXT("Маршруты"),TEXT("Routes"))+FString::Printf(TEXT("    %d / 15"),int(FMath::CountBits(uint32(R.Routes)))),{},17);
        const TCHAR* Ru[]={TEXT("Первый выход"),TEXT("Золотые руки"),TEXT("Картограф")};
        const TCHAR* En[]={TEXT("First outing"),TEXT("Handy"),TEXT("Cartographer")};
        const TCHAR* Goals[]={TEXT("Завершите экспедицию. Награда — второй вариант куртки."),TEXT("Создайте три предмета. Награда — терракотовый рюкзак."),TEXT("Найдите три памятные отметки. Награда — бирюзовая кепка.")};
        const TCHAR* Tasks[]={TEXT("Finish an expedition for a second jacket variant."),TEXT("Craft three items for a rust pack."),TEXT("Discover all three landmarks for a teal cap.")};
        for(int I=0;I<3;++I)
            Add(510+I,EBench::Read,I,L(Ru[I],En[I]),L(TEXT("Достижение"),TEXT("Achievement")),L(Goals[I],Tasks[I]),
                R.Medals&(1<<I)?Done:FString::Printf(TEXT("%d / %d"),I==0?0:I==1?R.Crafted:int(FMath::CountBits(uint32(R.Finds))),I==0?1:3),{},21);
        const TCHAR* Places[]={TEXT("Кромка столика"),TEXT("Дальняя скамья"),TEXT("Стол у лампы")};
        const TCHAR* Sites[]={TEXT("Coffee table edge"),TEXT("Far bench"),TEXT("Lamp table")};
        for(int I=0;I<3;++I)
        {
            const bool Found=R.Finds&(1<<I);
            Add(530+I,Found?EBench::Read:EBench::Collect,I,L(Places[I],Sites[I]),L(TEXT("Памятные отметки"),TEXT("Landmarks")),
                L(TEXT("Включите ориентир и доберитесь до него. Заберите награду по возвращении в убежище."),TEXT("Pin the location and reach the mark. Collect the prize when you return to the hideout.")),
                Found?Done:Hideout::Visit.Label(),{},21);
        }
    }
}

void ATinyController::ServerTrade_Implementation(int32 Station,int32 Entry,int32 Revision,int32 WorldStage)
{
    auto* H=Cast<ATinyCharacter>(GetPawn());
    auto* S=GetWorld()->GetGameState<ATinyState>();
    auto* Mode=GetWorld()->GetAuthGameMode<ATinyMode>();
    if(!Visitor.IsValid()||!Mode||!Profile||!H||!S||Station<0||Station>=8||S->bLobby||S->DeliveredMask==7||
       !S->AtBase(H->GetActorLocation())||!H->CanAct()||H->Casualty||bTransacting||Mode->Book->bReadOnly)return;
    auto& R=Profile->Personal;
    if(Revision!=R.Revision||WorldStage!=S->StoryStep+10*S->BaseLevel)return;
    TArray<FBenchEntry> Entries;
    Catalog(Station,Entries);
    const auto* E=Entries.FindByPredicate([&](const auto& Option){return Option.Id==Entry;});
    if(!E||!E->Enabled())return;
    TGuardValue<bool> Batch(bTransacting,true);
    const int I=E->Value;
    uint8 Cue=2;
    switch(E->Action)
    {
        case EBench::Buy: ++R.Tiers[I];RefreshGear();break;
        case EBench::Parts: ++R.Materials[I];Cue=8;break;
        case EBench::Build:
            if(!R.Materials[I]||!H->Pack->Supply(I))return;
            --R.Materials[I];++R.Crafted;Cue=3;break;
        case EBench::Mend: if(!H->Pack->Repair(I))return; ++R.Repairs;Cue=3;break;
        case EBench::Treat: H->Health=100.f;H->ForceNetUpdate();Cue=4;break;
        case EBench::Dress:
            R.Paint|=1<<I; R.Dress[I/3]=I%3; RefreshGear();Cue=5;break;
        case EBench::Improve:
            if(!IsRoomHost()||S->BaseLevel!=I)return;
            ++S->BaseLevel;Cue=3;break;
        case EBench::Analyze:
            if(S->StoryStep!=I||I>=6||I==2)return;
            ++S->StoryStep;Cue=6;break;
        case EBench::Mission:
            if(!IsRoomHost())return;
            Mode->ChooseRoute(I);Cue=7;break;
        default:return;
    }
    R.Crumbs-=E->Cost.Crumbs; R.Scrap-=E->Cost.Scrap; R.Core-=E->Cost.Core;
    S->ForceNetUpdate();
    CommitRecord(Cue);
}

namespace Hideout
{
    const FVector Marks[]={{1051,-994,1442},{-27720,-6150,1737},{-14570,-4795,2074}};
    FVector Landmark(int Index){return Marks[FMath::Clamp(Index,0,2)];}
}

void ATinyController::ScanSites()
{
    if(!HasAuthority()||!Visitor.IsValid()||!Profile||!GetPawn())return;
    const auto* S=GetWorld()->GetGameState<ATinyState>();
    if(!S||S->bLobby||S->DeliveredMask==7)return;
    const auto Pos=GetPawn()->GetActorLocation();
    auto& R=Profile->Personal;
    for(int I=0;I<3;++I)
    {
        if((R.Finds|R.Pending)&(1<<I))continue;
        auto Mark=Hideout::Landmark(I);
        if(FVector::Dist2D(Pos,Mark)<360.&&FMath::Abs(Pos.Z-Mark.Z)<145.)
        {
            R.Pending|=1<<I;
            CommitRecord(8);
        }
    }
    if(R.Pending&&S->AtBase(Pos))
    {
        const int N=FMath::CountBits(uint32(R.Pending&~R.Finds));
        R.Finds|=R.Pending;R.Pending=0;
        R.Crumbs+=Hideout::Visit.Crumbs*N;R.Scrap+=Hideout::Visit.Scrap*N;R.XP+=Hideout::Visit.XP*N;
        CommitRecord(2);
    }
}
