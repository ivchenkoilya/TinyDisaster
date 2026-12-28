# TINY DISASTER · POP

**0.4.0** · Windows x64 · Unreal Engine 5.9 · 1–4 игрока / players · RU / EN

Вспышка в мастерской уменьшила вас до пяти сантиметров. Чтобы вернуть прежний рост, почините преобразователь под диваном. Пока вы тащите батарейку через гостиную, хозяин может включить вентилятор, а кот услышит, как по полу катится гайка.

A flash in the workshop leaves you five centimetres tall. Repair the converter under the sofa to get back to full size. As you haul a battery across the living room, the owner might switch on the fan, and the sound of a rolling nut could draw the cat straight to you.

[Начать игру](#ru) · [Quick start](#en) · [Маршруты / Routes](#routes) · [Управление / Controls](#controls) · [Сборка и тесты / Build and test](#build)

![Мастерская под диваном / Under-sofa workshop](Docs/Pop/PopBase.png)

<a id="ru"></a>
## Начать игру

Распакуйте **TinyDisaster-0.4.0-Pop-Win64.zip** целиком и запустите `TinyDisaster.exe` в корне. Оставьте рядом папки `Engine` и `TinyDisaster`. Если Windows сообщает об отсутствии библиотек Visual C++, запустите `Engine/Extras/Redist/en-us/vc_redist.x64.exe` из архива.

В главном меню выберите **RU** или **EN**. Кнопка **Маршрут** переключает 11 контрактов. Для короткой вылазки выберите «Первый контакт». По умолчанию открыт сюжетный маршрут «Обратный импульс».

**В одиночку** нажмите «Одиночная игра». **В локальной сети** ведущий выбирает «Создать комнату». Остальные игроки с той же версией игры нажимают «Присоединиться» и вводят локальный IPv4 ведущего. Играйте в одной доверенной сети, порт UDP 7777. Ведущий начинает экспедицию из лобби. В LAN время идёт даже с открытым меню или рюкзаком. Если ведущий выходит, сеанс завершается.

### Обратный импульс

1. Нажмите **E**, чтобы пропустить вступление, или посмотрите, что произошло в мастерской. **Caps Lock** показывает и скрывает задание, направления и расстояния до целей.
2. Найдите отмеченные батарейку, микрочип и шестерню. Нажмите **E**, чтобы взять деталь. Вернитесь под диван и нажмите **E** у приёмного ящика справа от верстака. Установите так все три детали.
3. Освободите руки и закройте рюкзак. У ящика клавиши **1** (ток), **2** (чип) и **3** (оптика) временно управляют преобразователем. Повторите показанную последовательность. Например, «Оптика → Чип → Ток» означает **3 → 2 → 1**. Код меняется между экспедициями и содержит от трёх до шести цифр в зависимости от числа участников. После ошибки введите код заново. Детали останутся на месте.
4. Можно откалибровать устройство на компьютере жильца. После установки деталей заберитесь на письменный стол и наступите по порядку на цифровые клавиши. Для повторного нажатия сойдите с клавиши. При отключении электричества дождитесь восстановления питания.
5. Для запуска вернитесь к ящику со свободными руками. В одиночку нажмите **E**. В команде у ящика должны стоять **два разных игрока**. Оба нажимают **E** в течение восьми секунд. Если опоздали, повторите подтверждение.

<a id="en"></a>
## Quick start

Extract **TinyDisaster-0.4.0-Pop-Win64.zip** in full. Run `TinyDisaster.exe` alongside its `Engine` and `TinyDisaster` folders. If Windows reports missing Visual C++ libraries, run `Engine/Extras/Redist/en-us/vc_redist.x64.exe` from the archive.

Select **EN** or **RU** in the main menu. Use **Route** to cycle through 11 contracts before starting solo or hosting a room. **Return Pulse** is the default story route. Try **First Contact** for a shorter trip.

For **LAN co-op**, use the same game version on a trusted local network. The host creates a room and starts the expedition from the lobby. Other players join using the host’s local IPv4 address over UDP 7777. Menus and the backpack only pause a solo game. When the host leaves, the session ends.

### Return Pulse

1. Watch the opening or press **E** to skip it. **Caps Lock** toggles the objective, directions and distances.
2. Find the marked battery, microchip and gear. Press **E** to pick up a part, then **E** at the intake bin to the right of the workbench under the sofa. Install all three parts.
3. Stand empty-handed at the bin with the backpack closed. During calibration, **1** (Power), **2** (Chip) and **3** (Lens) override quick slots there. Follow the displayed sequence. For example, Lens → Chip → Power means **3 → 2 → 1**. Each expedition generates a code of three to six digits based on team size. A mistake resets your input and leaves the parts installed.
4. For an alternative way to calibrate, climb onto the owner’s desk after installation and step on the keyboard’s number keys in order. Step off a key before pressing it again. During a blackout, wait for power to return.
5. Return to the bin with free hands. Press **E** once in solo play. In co-op, **two different players** must both stand there empty-handed and press **E** within eight seconds of each other. If the window expires, confirm again.

![Главное меню и выбор маршрута / Main menu and route selection](Docs/Pop/Menu_RU.png)

<a id="routes"></a>
## Маршруты / Routes

| Контракт / Contract | Условие победы | How to finish |
| --- | --- | --- |
| Обратный импульс · Return Pulse | Соберите, откалибруйте и запустите преобразователь. | Assemble, calibrate and start the converter. |
| Первый контакт · First Contact | Сдайте батарейку, чип и шестерню. | Deliver the battery, chip and gear. |
| Тяжёлый груз · Heavy Load | Доставьте тяжёлую батарейку. Вдвоём нажмите E с разных концов, чтобы идти быстрее. | Deliver the heavy battery. Press E at opposite ends to carry it faster together. |
| На высоте · High Ground | Поднимитесь к метке, встаньте на поверхность и нажмите E. | Climb to the marker and press E while standing on the surface. |
| Запас прочности · Spare Parts | Сдайте из рюкзака три гайки. Можно по одной. | Deliver three nuts from your pack, one or more per trip. |
| До конца уборки · Cleaning Rush | Сдайте батарейку, пока работает пылесос. | Deliver the battery while the robot is cleaning. |
| Территория кота · Cat Territory | Принесите чип из логова кота. | Retrieve and deliver the chip from the cat’s den. |
| Контакт с гигантом · Giant Contact | Сдайте батарейку в присутствии хозяина. | Deliver the battery while the owner is in the room. |
| Большая уборка · Cleaning Day | Сдайте две гайки во время уборки. | Deliver two nuts during cleaning. |
| Шквал · Windstorm | Сдайте чип при работающем вентиляторе. | Deliver the chip while the fan is running. |
| Без света · Blackout | Во время отключения света встаньте у метки и нажмите E. | Stand at the marker and press E during a blackout. |

Если событие закончилось, сохраните груз до следующего подходящего момента. Каждый участник победившей команды получает **120 CRUMBS, 6 SCRAP и 250 XP**. Локальный профиль `TinyExplorer_01` хранит награды, число завершённых экспедиций и лучшее время. При следующем запуске вы начинаете новую вылазку.

If an event ends, keep your cargo for the next opportunity. Each winning player earns **120 CRUMBS, 6 SCRAP and 250 XP**. Rewards, completed expeditions and best time are saved locally in `TinyExplorer_01`. Relaunching starts a fresh outing.

![Крюк у края мебели / Grappling at a furniture edge](Docs/Pop/Grapple.png)

<a id="controls"></a>
## Управление / Controls

| Клавиша / Key | Действие | Action |
| --- | --- | --- |
| WASD · мышь / mouse | Идти и смотреть | Move and look |
| Левый Shift / Left Shift · левый Ctrl / Left Ctrl | Бежать · присесть | Sprint · crouch |
| Alt · V | Удерживать Alt для свободного обзора · сменить вид от первого или третьего лица | Hold Alt to look around while moving · switch first/third person |
| Пробел / Space | Прыгнуть, спрыгнуть с лестницы или троса. В падении нажать ещё раз, чтобы ухватиться за край | Jump, leave a ladder or line. Press again while falling to catch an edge |
| E · Пробел / Space · Ctrl | На уступе подтянуться клавишей E или пробелом, отпустить край клавишей Ctrl | When hanging, pull up with E or Space, release with Ctrl |
| E | Взаимодействовать, подобрать, сдать, помочь, залезть на лестницу. Можно прыгнуть на лестницу | Interact, pick up, deliver, assist, climb a ladder. Jumping onto a ladder also works |
| G | Отпустить предмет. Удержать и отпустить для броска | Tap to release an object. Hold and release to throw |
| A · D · E | При захвате нажимать меняющуюся клавишу на экране | Follow the changing prompt to escape a grab |
| H | Поднять или опустить товарища без сознания | Carry or put down a downed teammate |
| R | Сдаться через 3 с без сознания. После победы начать следующую вылазку в одиночку или у ведущего | Give up after 3 seconds downed. After victory, restart as host or solo player |
| Caps Lock · Esc | Показать или скрыть задание · открыть или закрыть меню | Toggle objective guide · open or close menu |
| Tab / B · 1–6 · F | Рюкзак · быстрые ячейки · фонарик в любой ячейке | Backpack · quick slots · flashlight in any slot |
| T · F6 | Удерживать для голосовой связи в LAN · настроить голос и отключить участника | Hold for proximity voice in LAN · adjust voice levels or mute a player |

### Рюкзак / Backpack

![Шесть ячеек рюкзака / Six backpack slots](Docs/Pop/PopPack.png)

**1 130 / 1 500 г** в начальном комплекте. Выберите вещь мышью или стрелками. Перетащите её или нажмите номер ячейки для перемещения или обмена. **Enter** применяет вещь, **Q** передаёт её ближайшему товарищу, **X** выбрасывает. Оставленные в прошлой одиночной игре базовые инструменты ищите у верстака. В LAN сохраняется раскладка, а предметы выдаёт сервер.

The starting kit weighs **1,130 / 1,500 g**. Select an item with the mouse or arrows. Drag it or press a slot number to move or swap it. **Enter** uses the item, **Q** gives it to a nearby teammate, **X** drops it. Look by the workbench for basic tools left behind in a previous solo game. LAN play keeps your slot order and uses the server’s inventory.

| Старт / Default | Предмет и применение | Gear and use |
| --- | --- | --- |
| 1 | Крюк-кошка. Снизу смотрите на свободный уступ. Стоимость подъёма 24 ед. выносливости. | Grappling hook. Face a clear ledge from below. Costs 24 stamina. |
| 2 | Фонарик. Светит в направлении взгляда. | Flashlight. The beam follows your aim. |
| 3 | Парашют. Раскройте в падении с запасом высоты и свободным местом над головой. Нажмите ещё раз, чтобы сложить. | Parachute. Deploy while falling with enough height and overhead clearance. Press again to fold. |
| 4 | Одноразовая аптечка. Восстанавливает до 65 ед. здоровья. | First aid kit. Restores up to 65 health once. |
| 5 | Верёвка. Встаньте на край лицом к спуску. Стоимость спуска 12 ед. выносливости. | Rope. Face outwards at the edge to descend for 12 stamina. |
| 6 | Свободно. Для гайки понадобится 280 г. | Empty. A nut needs 280 g of capacity. |

## Жизнь в гостиной / Life in the living room

![Жилец за работой / The owner at work](Docs/Pop/PopResident.png)

Боковой выход **EXIT 02** ведёт под подлокотник. Через шторы можно пройти. **Хозяин** работает, смотрит телевизор и перемещается по комнате. Скрип двери и тяжёлые шаги дают время уйти под мебель. Следите за местами падения предметов. Ветер сдвигает мелочи и сносит открытый парашют. Присядьте за укрытием. В темноте включите фонарик. Клавиши компьютера, кнопка пульта и выключатель света реагируют на игрока.

Look for **EXIT 02** under the armrest. You can walk through the curtains. **The owner** works, watches TV and walks around the room. Listen for the door and heavy steps, then move under furniture. Avoid marked impact zones. Wind moves loose objects and catches an open parachute. Crouch behind cover or switch on the flashlight when the room goes dark. You can trigger the desk keys, TV remote and light switch yourself.

![Бенгальский кот / Bengal cat](Docs/Pop/Bengal.png)

**Кот** реагирует на движение и шум. Прокрадитесь мимо или бросьте в сторону монетку. Если кот прижал вас лапой, трижды нажмите **A** или **D** по подсказке, затем **E**. У пылесоса внутри две защёлки. На каждой выполните два движения по подсказке и нажмите **E**. Напарник со свободными руками может освободить вас клавишей **E**. Товарища без сознания можно привести в чувство той же клавишей или отнести под диван. После гибели вы вернётесь на базу через три секунды.

**The cat** notices motion and noise. Sneak past or throw a coin to distract it. If pinned under a paw, follow three **A** or **D** prompts and press **E**. Inside the robot vacuum, release two latches. Follow two direction prompts and press **E** for each latch. A teammate with free hands can press **E** to release you. Use the same key to revive a downed teammate, or carry them under the sofa. After death, you respawn at the base in three seconds.

<a id="build"></a>
## Сборка и тесты / Build and test

### Исходники / Source

Windows x64 · Unreal Engine 5.9 · MSVC x64/x86 · Windows SDK · Git LFS · PowerShell 7 · Python 3.11+ (ZIP)

Выполняйте команды из корня репозитория. Затем откройте `TinyDisaster.uproject` и запустите `/Game/Maps/LivingRoom` в Standalone Game. Ресурсы уже импортированы. `Tools/Map.py` перезаписывает карту и раскладку предметов.

Run from the repository root, then open `TinyDisaster.uproject` and play `/Game/Maps/LivingRoom` in Standalone Game. Content is already imported. Running `Tools/Map.py` overwrites the map and item layout.

~~~powershell
git lfs install --local
git lfs pull
git lfs fsck
./Tools/Build.ps1
~~~

### Development

**TDPop** проверяет вступление, установку деталей, ошибку ввода, калибровку у ящика и награды. **TDKeyboard** проходит калибровку на столе. В тесте LAN `-Clients` задаёт число гостей сверх ведущего. Запускайте `-Pop` отдельно от остальных сценариев LAN.

**TDPop** checks the intro, installation, incorrect input, bin calibration and rewards. **TDKeyboard** uses the desk keyboard. LAN tests run locally with one host plus the number of guests set by `-Clients`. Run `-Pop` separately from other LAN scenarios.

~~~powershell
./Tools/Play.ps1 -Scenarios TDPop,TDKeyboard -Render -Sound -Width 1920 -Height 1080
1..3 | ForEach-Object { ./Tools/TestLan.ps1 -Pop -Clients $_ }
~~~

Дополнительные проверки / Additional checks

~~~powershell
./Tools/Play.ps1 -Scenarios TDHouse,TDRoutine,TDGear,TDSurvivorCheck,TDChaos,TDVacuum
./Tools/TestLan.ps1 -House -Clients 3
./Tools/TestLan.ps1 -Expedition -Voice
./Tools/Play.ps1 -Scenarios TDPerf -Render -Width 1920 -Height 1080 -Uncapped
~~~

Скрипты используют редактор или исполняемый файл **Development** через `-Game`. Голосовой тест использует тестовый сигнал. Для кадров нужен `-Render`. Журналы находятся в `Saved/Checks` и `Saved/LAN`, снимки в `Saved/Screenshots`. Если Zen недоступен, добавьте `-FileCache` при сборке и запуске проверок редактора.

The scripts use the editor by default or a **Development** executable supplied via `-Game`. The voice check uses a test signal. Use `-Render` for screenshots. See `Saved/Checks` and `Saved/LAN` for logs and `Saved/Screenshots` for captures. Add `-FileCache` to the build and editor checks if Zen is unavailable.

### Windows x64

~~~powershell
./Tools/Build.ps1 -Package -Shipping
python Tools/Release.py ./Saved/Distribution
~~~

Сборка Shipping попадает в `Saved/Pop/Windows`. Скрипт выпуска создаёт `TinyDisaster-0.4.0-Pop-Win64.zip` и файл `.sha256` в указанной папке. Для повторной упаковки выберите новую папку. Команда `./Tools/Build.ps1 -Package` создаёт Development в `Saved/Release/Windows`.

Shipping is staged in `Saved/Pop/Windows`. The release script creates `TinyDisaster-0.4.0-Pop-Win64.zip` and a `.sha256` checksum in the chosen directory. Use a fresh output directory when repackaging. Run `./Tools/Build.ps1 -Package` for a Development build in `Saved/Release/Windows`.

## Документация / Documentation

- [Быстрый старт / Quick start](Docs/QuickStart.txt) · [Голос / Voice](Docs/Voice.md) · [Игровые системы / Gameplay](GAME_DESIGN.md)
- [История версий / Changelog](CHANGELOG.md) · [Результаты тестов / Test report](TEST_REPORT.md) · [Планы / Roadmap](ROADMAP.md)
- [Работа с проектом / Project guide](AGENTS.md) · [Архитектура / Architecture](ARCHITECTURE.md) · [Арт / Art direction](ART_DIRECTION.md)
- [Лицензии / Licences](ASSET_LICENSES.md) · [Pop](Art/Pop/SOURCES.md) · [Снаряжение / Gear](Art/Gear/README.md)
