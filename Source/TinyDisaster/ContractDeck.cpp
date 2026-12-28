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
        {TEXT("Пропавший разведчик"),TEXT("Missing Scout")}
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
    if(BonusDone)return English?TEXT("Radio check complete"):TEXT("Связь проверена");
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
