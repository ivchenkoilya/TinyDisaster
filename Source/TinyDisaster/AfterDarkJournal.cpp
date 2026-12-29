#include "AfterDarkRuns.h"

namespace AfterDark
{
    int32 Today()
    {
        // UTC, beginning on a Monday (0001-01-01), independent of the guest's locale.
        return int32(FDateTime::UtcNow().GetTicks()/ETimespan::TicksPerDay);
    }
    int32 GoalAt(int Slot,int Day,int Week)
    {
        if(!Slot)return Jobs;
        if(Slot==1)return (Day%2)?Rare:Night;
        if(Slot==2)return (Week%2)?Rescue:Blackout;
        return Difficult;
    }
    int32 Target(int Slot){return Slot==0?2:1;}
    FHideoutCost Prize(int Slot)
    {
        return Slot<2?FHideoutCost{25,1,0,40}:FHideoutCost{60,3,0,100};
    }
    FString FindName(int Index,bool English)
    {
        const TCHAR* Ru[]={TEXT("Контроллер с позолотой"),TEXT("Перламутровая пуговица"),TEXT("Стеклянный глазок"),TEXT("Чертёж ремонтного стенда"),TEXT("Платиновая окантовка"),TEXT("Знак ночного дозора")};
        const TCHAR* En[]={TEXT("Gold-plated IC"),TEXT("Pearl button"),TEXT("Glass eye"),TEXT("Service rig blueprint"),TEXT("Platinum trim"),TEXT("Night watch badge")};
        return (English?En:Ru)[FMath::Clamp(Index,0,5)];
    }

    void RecordBoard(TArray<FBenchEntry>& List,const FExplorerRecord& R,bool En)
    {
        auto L=[En](const TCHAR* Ru,const TCHAR* English){return FString(En?English:Ru);};
        const TCHAR* GoalsRu[]={TEXT("Выполнить два заказа"),TEXT("Спасти товарища или разведчика"),TEXT("Найти редкий чип"),
            TEXT("Пережить отключение света"),TEXT("Завершить ночной заказ"),TEXT("Пройти сложный маршрут")};
        const TCHAR* GoalsEn[]={TEXT("Finish two contracts"),TEXT("Rescue a teammate or scout"),TEXT("Recover a rare IC"),
            TEXT("Survive a blackout"),TEXT("Finish a night job"),TEXT("Finish a hard job")};
        const TCHAR* TipsRu[]={TEXT("Подойдут любые два заказа, в том числе короткие."),TEXT("Поднимите товарища или отнесите разведчика на базу. Завершите экспедицию."),
            TEXT("Доставьте чип из логова кота или с верхней полки. Вернитесь на базу."),TEXT("Встретьте отключение сети вне базы. Переживите его и сдайте отчёт."),
            TEXT("Выберите ночную карточку и вернитесь до рассвета."),TEXT("Завершите заказ на HARD или NIGHTMARE. Подойдёт и сопоставимый CUSTOM.")};
        const TCHAR* TipsEn[]={TEXT("Any two jobs count, including short routes."),TEXT("Revive a teammate or carry a scout home. Finish the expedition."),
            TEXT("Recover a chip from the cat or the top shelf and return home."),TEXT("Weather a power cut outside the shelter, then finish your run."),
            TEXT("Take the night card and return before dawn."),TEXT("Finish on HARD, NIGHTMARE or equivalent CUSTOM settings.")};
        for(int I=0;I<4;++I)
        {
            const int Goal=GoalAt(I,R.DailyStamp,R.WeeklyStamp);
            const bool Claimed=(R.Claims&(1<<I))!=0;
            const int Progress=R.Challenges.IsValidIndex(I)?R.Challenges[I]:0;
            const FString Status=FString::Printf(TEXT("%d / %d   ·   "),Progress,Target(I))+Prize(I).Label();
            const FString Lock=Claimed?L(TEXT("Награда получена"),TEXT("Reward claimed")):Progress<Target(I)?
                L(TEXT("В процессе"),TEXT("In progress")):FString();
            List.Add({710+I,EBench::Claim,I,L(GoalsRu[Goal],GoalsEn[Goal]),
                I<2?L(TEXT("На сегодня   /   UTC"),TEXT("Daily   /   UTC")):L(TEXT("На неделю   /   UTC"),TEXT("Weekly   /   UTC")),
                L(TipsRu[Goal],TipsEn[Goal]),Status,{},Lock,21});
        }

        const TCHAR* Ru[]={TEXT("Верните чип из логова кота или достаньте контроллер с верхней полки."),
            TEXT("У ночного маяка под корпусом кое-что блестит. Выполните дополнительную задачу до рассвета."),
            TEXT("Переживите отключение света в квартире. За стеклом перегоревшего индикатора обнаружится крошечная линза."),
            TEXT("Восстановите реле на кухне. На верстаке откроется одновременный ремонт инструментов за один CORE."),
            TEXT("Пройдите ночную вылазку без гибели до рассвета. Примерьте платиновую окантовку в гардеробе."),
            TEXT("Завершите бесконечный контракт на NIGHTMARE с дополнительной целью. Знак появится в витрине.")};
        const TCHAR* English[]={TEXT("Retrieve a chip from the cat or recover the controller on the top shelf."),
            TEXT("Something glints under the night beacon. Complete the optional task before dawn."),
            TEXT("Survive a blackout in the apartment. The cracked indicator holds a tiny glass lens."),
            TEXT("Repair the kitchen relay. The bench can now service all tools at once for one CORE."),
            TEXT("Finish a night run before dawn with no deaths. Equip platinum trim in your wardrobe."),
            TEXT("Complete an endless NIGHTMARE job with its bonus. The badge will appear in the trophy case.")};
        const int Preview[]={23,24,25,10,51,21};
        for(int I=0;I<6;++I)
        {
            const bool Owned=(R.Collection&(1<<I))!=0;
            const auto Rarity=I<2?L(TEXT("Редкий"),TEXT("Rare")):I<5?L(TEXT("Эпический"),TEXT("Epic")):L(TEXT("Легендарный"),TEXT("Legendary"));
            List.Add({730+I,EBench::Read,I,FindName(I,En),L(TEXT("Коллекция   /   "),TEXT("Collection   /   "))+Rarity,
                L(Ru[I],English[I]),Owned?L(TEXT("В коллекции"),TEXT("Collected")):L(TEXT("Не найдено"),TEXT("Undiscovered")),{},FString(),Preview[I]});
        }
    }
}

bool FExplorerRecord::Calendar(int32 Today)
{
    bool Changed=Challenges.Num()!=4;
    Challenges.SetNumZeroed(4);
    // Keep the latest stamp if the host machine's clock moves backwards.
    if(Today>DailyStamp)
    {
        DailyStamp=Today;
        Claims&=~3;
        Challenges[0]=Challenges[1]=0;
        Changed=true;
    }
    if(Today/7>WeeklyStamp)
    {
        WeeklyStamp=Today/7;
        Claims&=~12;
        Challenges[2]=Challenges[3]=0;
        Changed=true;
    }
    return Changed;
}

void FExplorerRecord::Tally(int Goal,int Count)
{
    Calendar(AfterDark::Today());
    for(int I=0;I<4;++I)
        if(AfterDark::GoalAt(I,DailyStamp,WeeklyStamp)==Goal)
            Challenges[I]=FMath::Min(AfterDark::Target(I),Challenges[I]+Count);
}
