#include "ContractDeck.h"
#include "TinyMode.h"
#include "TinyCharacter.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "Misc/ConfigCacheIni.h"

namespace TDContracts
{
    struct FTextPair
    {
        const TCHAR* Ru;
        const TCHAR* En;
        const TCHAR* Local(bool English) const {return English?En:Ru;}
    };
    constexpr FTextPair Names[]={
        {TEXT("Первый контакт"),TEXT("First Contact")},
        {TEXT("Тяжёлый груз"),TEXT("Heavy Load")},
        {TEXT("На высоте"),TEXT("High Ground")},
        {TEXT("Запас прочности"),TEXT("Spare Parts")},
        {TEXT("До конца уборки"),TEXT("Cleaning Rush")},
        {TEXT("Территория кота"),TEXT("Cat Territory")},
        {TEXT("Контакт с гигантом"),TEXT("Giant Contact")},
        {TEXT("Большая уборка"),TEXT("Cleaning Day")},
        {TEXT("Шквал"),TEXT("Windstorm")},
        {TEXT("Без света"),TEXT("Blackout")},
        {TEXT("Обратный импульс"),TEXT("Return Pulse")},
        {TEXT("Свободная экспедиция"),TEXT("Open Expedition")},
        {TEXT("Красная смена"),TEXT("Red Shift")},
        {TEXT("Цепь обратной связи"),TEXT("Feedback Circuit")},
        {TEXT("Пропавший разведчик"),TEXT("Missing Scout")},
        {TEXT("За дверцей"),TEXT("Behind the Door")},
        {TEXT("Резерв питания"),TEXT("Power Reserve")},
        {TEXT("В час обеда"),TEXT("Lunch Rush")},
        {TEXT("Сигнал под водой"),TEXT("Signal Underwater")},
        {TEXT("Холодная цепь"),TEXT("Cold Chain")},
        {TEXT("Верхний ярус"),TEXT("Top Shelf")},
        {TEXT("Крепёж для базы"),TEXT("Shelter Supplies")},
        {TEXT("Энергомодуль"),TEXT("Energy Module")}
    };
    static_assert(UE_ARRAY_COUNT(Names)==ATinyState::MissionCount);
    struct FOperation
    {
        FTextPair Task;
        FTextPair Hint;
    };
    constexpr FOperation Operations[]={
        {{TEXT("Доставить компоненты"),TEXT("Deliver parts")},
         {TEXT("Отнесите три детали в ящик под диваном."),TEXT("Take all three parts to the bin under the sofa.")}},
        {{TEXT("Доставить тяжёлую батарейку"),TEXT("Deliver the heavy battery")},
         {TEXT("У второго края груза нажмите {E}."),TEXT("Press {E} at the free end to share the load.")}},
        {{TEXT("Исследовать высоту"),TEXT("Survey the high ground")},
         {TEXT("Примените крюк у края. Наверху нажмите {E}."),TEXT("Hook onto the ledge. Press {E} at the marker.")}},
        {{TEXT("Сдать гайки из рюкзака"),TEXT("Deliver nuts from your pack")},
         {TEXT("Соберите три гайки. Сдавайте по одной."),TEXT("Find three nuts. Deliver one at a time.")}},
        {{TEXT("Сдать батарейку во время уборки"),TEXT("Deliver a battery while cleaning")},
         {TEXT("Сдайте груз, пока робот пылесосит."),TEXT("Deliver while the vacuum is running.")}},
        {{TEXT("Унести чип из логова кота"),TEXT("Retrieve the chip from the cat")},
         {TEXT("Крадитесь или бросьте вещь на {G}."),TEXT("Sneak or hold {G} to throw a decoy.")}},
        {{TEXT("Сдать груз при хозяине"),TEXT("Deliver while the owner is home")},
         {TEXT("Успейте сдать груз до ухода хозяина."),TEXT("Deliver before the owner leaves.")}},
        {{TEXT("Сдать гайки при уборке"),TEXT("Deliver nuts during cleaning")},
         {TEXT("Сдайте две гайки, пока робот работает."),TEXT("Bring two nuts while the robot cleans.")}},
        {{TEXT("Доставить чип при ветре"),TEXT("Deliver the chip in the wind")},
         {TEXT("Присядьте у потока. Несите чип на базу."),TEXT("Crouch in gusts. Bring the chip home.")}},
        {{TEXT("Осмотреть метку в темноте"),TEXT("Survey the marker in the dark")},
         {TEXT("Найдите метку. В темноте нажмите {E}."),TEXT("Reach the marker. Press {E} in the dark.")}},
        {{TEXT("Собрать преобразователь"),TEXT("Assemble the converter")},
         {TEXT("Установите детали и настройте импульс."),TEXT("Install the parts and tune the pulse.")}},
        {{TEXT("Вернуться к ящику"),TEXT("Return to the bin")},
         {TEXT("У ящика нажмите {E} для сдачи отчёта."),TEXT("Press {E} at the bin to file your report.")}}
    };
    static_assert(UE_ARRAY_COUNT(Operations)==ATinyState::Extraction+1);

    const TCHAR* KitchenBrief(int32 Route,bool English)
    {
        static constexpr FTextPair Briefs[]={
            {TEXT("За дверцей кухонного шкафа остался регулятор. Найдите ручку, доберитесь до платы и верните её в убежище."),
             TEXT("Find the kitchen cabinet handle. Climb in and recover a voltage regulator for the shelter.")},
            {TEXT("Сверьте маркировку на столе. Доставьте тяжёлый аккумулятор вдвоём с напарником или наденьте разгрузку."),
             TEXT("Read the markings on the table. Haul the heavy cell home with a teammate or a load sling.")},
            {TEXT("Снимите показания на рабочей поверхности, пока хозяин готовит. Найдите путь мимо плиты и принесите отчёт."),
             TEXT("Take a counter reading while the resident prepares food. Avoid hot surfaces and bring the report back.")},
            {TEXT("Разведчик пропал у мойки. Захватите плот, найдите сигнал в зоне разлива и вынесите товарища под диван."),
             TEXT("A scout went silent near the sink. Pack a raft, locate the signal in the flood and carry the scout home.")},
            {TEXT("Сравните температуру у столешницы и в холодильнике. Возьмите термозащиту и оставьте путь для отхода."),
             TEXT("Compare temperatures on the counter and inside the fridge. Bring thermal gear and plan a way out.")},
            {TEXT("На верхней полке лежит редкий контроллер. Проверьте крюк и парашют. Спуск с платой сложнее подъёма."),
             TEXT("Retrieve a rare controller from the top shelf. Check your hook and parachute. Plan a safe descent with the board.")},
            {TEXT("Соберите крепёж под кухонным гарнитуром и на мебели. Освободите ячейки или разделите груз между участниками."),
             TEXT("Recover fasteners from the kitchen floor and furniture. Free pack slots or split the load between explorers.")},
            {TEXT("Сверьте напряжение на обеденном столе. Доставьте аккумулятор и регулятор под диван. Для большой группы нужен второй канал защиты."),
             TEXT("Check the voltage on the table. Bring a cell and a regulator home. Large teams need a second protection circuit.")}
        };
        static_assert(UE_ARRAY_COUNT(Briefs)==ATinyState::MissionCount-ATinyState::KitchenChip);
        return Briefs[Route-ATinyState::KitchenChip].Local(English);
    }

    // Operations and routes are separate keys. Flood rescue uses the same
    // physical casualty as SearchParty, after the kitchen flow has started.
    static const FOperation& KitchenOperation(uint8 Mission)
    {
        using S=ATinyState;
        static constexpr FOperation Data[]={
            {{TEXT("Доставить регулятор из шкафа"),TEXT("Bring back the regulator")},
             {TEXT("Откройте шкаф. Заберите плату и несите к ящику."),TEXT("Open the cabinet. Bring its board to the bin.")}},
            {{TEXT("Доставить тяжёлый аккумулятор"),TEXT("Deliver the heavy cell")},
             {TEXT("Наденьте разгрузку или несите вдвоём на {E}."),TEXT("Use a load sling or share the load with {E}.")}},
            {{TEXT("Измерить нагрев при готовке"),TEXT("Measure heat while cooking")},
             {TEXT("Нажмите {E} на столешнице, пока хозяин готовит."),TEXT("Press {E} on the counter while the resident cooks.")}},
            {{TEXT("Найти разведчика у мойки"),TEXT("Search by the sink")},
             {TEXT("Проверьте место пропажи. Берегитесь потока."),TEXT("Check the last signal. Watch for moving water.")}},
            {{TEXT("Проверить холодную полку"),TEXT("Check the cold shelf")},
             {TEXT("В холодильнике нажмите {E} и выходите к двери."),TEXT("Press {E} inside the fridge. Return to the door.")}},
            {{TEXT("Достать контроллер с полки"),TEXT("Recover the controller")},
             {TEXT("Крюк поможет наверху. Плату несите под диван."),TEXT("Hook onto the shelf. Take the board home.")}},
            {{TEXT("Доставить крепёж на базу"),TEXT("Supply shelter fasteners")},
             {TEXT("Ищите гайки под шкафами. В ящике сдавайте по одной."),TEXT("Check under cabinets. Submit nuts one at a time.")}},
            {{TEXT("Собрать комплект питания"),TEXT("Retrieve the power circuit")},
             {TEXT("Плата в шкафу, аккумулятор у стола. Груз нужен базе."),TEXT("Board in cabinet, cell by the table. Bring both home.")}},
            {{TEXT("Сверить напряжение на столе"),TEXT("Read the table label")},
             {TEXT("Найдите метку на обеденном столе и нажмите {E}."),TEXT("Find the mark on the dining table. Press {E}.")}},
            {{TEXT("Измерить температуру кухни"),TEXT("Sample the room temperature")},
             {TEXT("Нажмите {E} на столешнице для первого замера."),TEXT("Press {E} on the counter for the first reading.")}}
        };
        static_assert(UE_ARRAY_COUNT(Data)==int(S::AmbientProbe)-int(S::KitchenChip)+1);
        return Data[Mission-S::KitchenChip];
    }

    FLengths FLengths::Load()
    {
        FLengths Result;
        const TCHAR* Section=TEXT("TinyDisaster.Contracts");
        GConfig->GetInt(Section,TEXT("Circuit"),Result.Circuit,GGameIni);
        GConfig->GetInt(Section,TEXT("Expert"),Result.Expert,GGameIni);
        GConfig->GetInt(Section,TEXT("ExtraPerGuest"),Result.ExtraPerGuest,GGameIni);
        Result.Circuit=FMath::Clamp(Result.Circuit,5,16);
        Result.Expert=FMath::Clamp(Result.Expert,Result.Circuit+1,20);
        Result.ExtraPerGuest=FMath::Clamp(Result.ExtraPerGuest,1,3);
        return Result;
    }

    TArray<uint8> Draw(uint8 Route,const FCrew& Crew,const FLengths& Lengths,FRandomStream& Random)
    {
        if(Route<=ATinyState::ReturnPulse||Route==ATinyState::SearchParty)return {Route};
        using S=ATinyState;
        if(Route>=S::KitchenChip&&Route<S::MissionCount)
        {
            TArray<uint8> Plan;
            if(Route==S::PowerHaul||Route==S::EnergyModule)Plan.Add(S::ReadMeter);
            if(Route==S::ColdSurvey||(Route==S::MealWatch&&Crew.Count>=2))Plan.Add(S::AmbientProbe);
            if(Route==S::HighSalvage&&Crew.Count>=3)Plan.Add(S::KitchenChip);
            Plan.Add(Route==S::FloodRescue?uint8(S::SearchParty):Route);
            Plan.Add(S::Extraction);
            return Plan;
        }
        if(Route==ATinyState::Electronics)
        {
            // Trace interference, salvage a control chip, restore the power
            // train, then verify the signal without the apartment mains.
            TArray<uint8> Story;
            if(Crew.bCanClimb)Story.Add(2);
            Story.Add(5);
            if(Crew.Count>=2)Story.Add(1);
            Story.Add(0);
            if(Crew.Count>=3)Story.Add(6);
            if(Crew.Count==4)Story.Add(8);
            Story.Add(Crew.bHasLamp?9:3);
            Story.Add(ATinyState::Extraction);
            return Story;
        }
        const bool Expert=Route==ATinyState::Expert;
        const int32 Count=(Expert?Lengths.Expert:Lengths.Circuit)
            +Lengths.ExtraPerGuest*(FMath::Clamp(Crew.Count,1,4)-1)+int32(Crew.bAdvanced);
        TArray<uint8> Result;
        // Draw without replacement. Every full circuit includes a rescue,
        // a shared lift, technical salvage and a delivery under observation.
        TArray<uint8> Available;
        while(Result.Num()<Count)
        {
            if(Available.IsEmpty())
            {
                Available={0,1,3,5,6,ATinyState::SearchParty};
                if(Expert||!Result.IsEmpty())Available.Append({4,7,8});
                if(Crew.bCanClimb)Available.Add(2);
                if(Crew.bHasLamp)Available.Add(9);
            }
            int32 Pick=Random.RandHelper(Available.Num());
            if(!Result.IsEmpty()&&Available[Pick]==Result.Last())Pick=(Pick+1)%Available.Num();
            Result.Add(Available[Pick]);
            Available.RemoveAtSwap(Pick);
        }
        Result.Add(ATinyState::Extraction);
        return Result;
    }
}

const TCHAR* ATinyState::Title(int Index,bool English)
{
    return TDContracts::Names[FMath::Clamp(Index,0,MissionCount-1)].Local(English);
}

const TCHAR* ATinyState::Task(bool English) const
{
    if(RunPlan.Card==4&&Mission==KitchenChip)return English?TEXT("Recover the pulse counter"):TEXT("Забрать счётчик импульсов");
    if(RunPlan.Card==4&&Mission==ReadMeter)return English?TEXT("Read the scale reference"):TEXT("Снять эталон с весов");
    if(RunPlan.Card&&RunPlan.Main==KitchenChip&&Mission==AmbientProbe)
        return RunPlan.Card==4?(English?TEXT("Test the counter"):TEXT("Проверить счётчик")):
            (English?TEXT("Replace the relay"):TEXT("Заменить реле"));
    if(Mission==SearchParty&&Route==FloodRescue&&!Fitted)return TDContracts::KitchenOperation(FloodRescue).Task.Local(English);
    if(Mission>=KitchenChip&&Mission<=AmbientProbe)return TDContracts::KitchenOperation(Mission).Task.Local(English);
    if(Mission==Extraction&&!CanFile())return English?TEXT("Regroup under the sofa"):TEXT("Собраться под диваном");
    if(Mission==SearchParty&&IsValid(RescueCargo)&&RescueCargo->Carrier)
        return English?TEXT("Carry the scout home"):TEXT("Донести разведчика до базы");
    if(Mission==SearchParty)return English?TEXT("Rescue the scout"):TEXT("Спасти разведчика");
    if(Route==Electronics)
    {
        switch(Mission)
        {
        case 2:return English?TEXT("Locate the interference"):TEXT("Найти источник помех");
        case 5:return English?TEXT("Recover the control chip"):TEXT("Забрать чип управления");
        case 0:return English?TEXT("Restore the drive train"):TEXT("Собрать привод линзы");
        case 9:return English?TEXT("Test the isolated circuit"):TEXT("Проверить цепь без сети");
        }
    }
    return TDContracts::Operations[FMath::Min<int32>(Mission,Extraction)].Task.Local(English);
}

const TCHAR* ATinyState::Hint(bool English) const
{
    if(RunPlan.Card==4&&Mission==KitchenChip)
        return English?TEXT("Recover the counter in the cabinet and bring it home."):TEXT("Заберите счётчик из шкафа. Верните на базу.");
    if(RunPlan.Card&&RunPlan.Main==KitchenChip&&Mission==AmbientProbe)
        return English?TEXT("Press {E} at the counter to test the circuit."):TEXT("На столешнице нажмите {E} для проверки цепи.");
    if(Mission==AmbientProbe&&Route==MealWatch)
        return English?TEXT("Take a baseline reading on the dining table with {E}."):TEXT("Нажмите {E} на обеденном столе для первого замера.");
    if(Mission==SearchParty&&Route==FloodRescue&&!Fitted)return TDContracts::KitchenOperation(FloodRescue).Hint.Local(English);
    if(Mission==EnergyModule&&CargoCount==3)
        return English?TEXT("Cell by the table, chips in cabinet and on top shelf."):TEXT("Аккумулятор у стола. Платы в шкафу и на верхней полке.");
    if(Mission>=KitchenChip&&Mission<=AmbientProbe)return TDContracts::KitchenOperation(Mission).Hint.Local(English);
    if(Mission==Extraction&&!CanFile())
        return English?TEXT("Bring a majority of the team home."):TEXT("Верните на базу большинство команды.");
    if(Mission==SearchParty&&IsValid(RescueCargo)&&RescueCargo->Carrier)
        return English?TEXT("Cross into the shelter under the sofa."):TEXT("Зайдите с разведчиком под диван.");
    if(Mission==SearchParty)return English?TEXT("Free your hands. Press {E} to lift."):TEXT("Освободите руки и нажмите {E}.");
    return TDContracts::Operations[FMath::Min<int32>(Mission,Extraction)].Hint.Local(English);
}

const TCHAR* ATinyState::BonusText(bool English) const
{
    if(Route<Circuit)return TEXT("");
    if(RunPlan.Card&&BonusDone)return English?TEXT("Optional objective complete"):TEXT("Дополнительная цель выполнена");
    if(RunPlan.Optional==1)return English?TEXT("Bonus · turn on your light at the beacon"):TEXT("Бонус · включите фонарь у маяка");
    if(RunPlan.Optional==2)return English?TEXT("Bonus · crouch to read the sensor"):TEXT("Бонус · присядьте у датчика");
    if(BonusDone)return English?TEXT("Radio check complete"):TEXT("Связь проверена");
    if(Route>=KitchenChip)return English?TEXT("Optional · test the radio under the cabinets"):TEXT("Бонус · проверьте связь под шкафами");
    return English?TEXT("Optional · test the radio at the beacon"):TEXT("Бонус · проверьте связь у маяка");
}

bool ATinyState::CanFile() const
{
    // Include late joiners, exclude the missing scout and removed players.
    // A disconnected client can never hold an expedition open.
    int32 Crew=0,Home=0;
    for(TActorIterator<ATinyCharacter> It(GetWorld());It;++It)
    {
        if(It->Seat>=4||!It->GetPlayerState()||It->GetPlayerState()->IsABot()||(HasAuthority()&&!It->GetController()))continue;
        ++Crew;
        if(AtBase(It->GetActorLocation()))++Home;
    }
    return Home>Crew/2;
}
