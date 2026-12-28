# TINY DISASTER · AFTERGLOW

**0.5.0** · Windows x64 · Unreal Engine 5.9 · 1–4 игрока / players · RU / EN

В лаборатории 04 вы впервые испытываете перенос на себе. Перегрузка меняет масштаб, и через мгновение вы уже в чужой гостиной. Ваш рост теперь пять сантиметров. Часть установки уцелела под диваном. Успеете вернуть остальные детали, пока кот занят катящейся монеткой?

In Lab 04 you test the transporter on yourself. An overload changes your scale and drops you into a stranger’s living room, five centimetres tall. Part of the machine survives under the sofa. Can you get the rest back while the cat chases a rolling coin?

[Начать игру](#ru) · [Quick start](#en) · [Маршруты / Routes](#routes) · [Управление / Controls](#controls) · [Сборка и тесты / Build and test](#build)

![Мастерская под диваном / Under-sofa workshop](Docs/Afterglow/Workshop.png)

<a id="ru"></a>
## Начать игру

Распакуйте **TinyDisaster-0.5.0-Afterglow-Win64.zip** целиком. Запустите `TinyDisaster.exe` рядом с папками `Engine` и `TinyDisaster`. Если Windows сообщает об отсутствии библиотек Visual C++, запустите `Engine/Extras/Redist/en-us/vc_redist.x64.exe` из архива.

В главном меню камера облетает гостиную под новую тему Afterglow. Выберите **RU**, затем кнопкой **Маршрут** выберите один из 11 контрактов. Сюжетный «Обратный импульс» выбран по умолчанию. Для короткой вылазки подойдёт «Первый контакт». Нажмите **Одиночная игра** или соберите команду.

### Комната на 1–4 участника

1. Все участники используют одну версию игры в одной доверенной локальной сети (UDP 7777). Ведущий выбирает **Создать комнату → Скопировать код** и лично отправляет друзьям приглашение `TD-…`. Код содержит сетевой адрес ведущего и ключ текущей комнаты.
2. Друзья выбирают **Присоединиться**, вставляют код целиком и нажимают **Подключиться**. Приглашение действует только в LAN. Подключение через Steam и поиск через интернет пока недоступны.
3. Для тренировки можно создать комнату одному и нажать **Добавить бота** до трёх раз. Боты занимают места в команде, следуют за игроком, помогают нести тяжёлый груз и спасать товарищей. Освободите место для друга кнопкой **Убрать бота**.
4. Ведущий нажимает **Начать экспедицию**. Меню и рюкзак приостанавливают только одиночную игру. С выходом ведущего сеанс завершается.

### Обратный импульс

1. Посмотрите 32-секундное вступление или нажмите **E**, чтобы его пропустить. **Caps Lock** открывает задание с направлениями и расстояниями. Часы и прогресс видны слева вверху.
2. Найдите батарейку, микрочип и шестерню. Поднимите деталь клавишей **E**. Под диваном прицельтесь в приёмник справа от верстака, зажмите и отпустите **G**. Попадание засчитывается сразу. Можно подойти с деталью и нажать **E**.
3. После установки трёх деталей закройте рюкзак и встаньте у приёмника со свободными руками. Повторите последовательность из пяти или шести сигналов. Здесь **1** (ток), **2** (чип) и **3** (оптика) временно заменяют быстрые ячейки. Ошибка обнуляет только ввод.
4. Другой способ калибровки — забраться на рабочий стол жильца и наступить на цифровые клавиши в нужном порядке. Для повторного нажатия сойдите с клавиши. При отключении электричества дождитесь восстановления питания.
5. Вернитесь к приёмнику со свободными руками. В одиночку нажмите **E**. В команде два участника должны оставаться рядом с приёмником и подтвердить запуск в течение восьми секунд. Каждый нажимает **E**. Бот рядом может подтвердить вторым. Если опоздали, повторите подтверждение.

<a id="en"></a>
## Quick start

Extract **TinyDisaster-0.5.0-Afterglow-Win64.zip** in full. Run `TinyDisaster.exe` alongside the `Engine` and `TinyDisaster` folders. If Windows reports missing Visual C++ libraries, run `Engine/Extras/Redist/en-us/vc_redist.x64.exe` from the archive.

The title camera tours the apartment to the new Afterglow theme. Select **EN** and click **Route** to cycle through 11 contracts. **Return Pulse** is the default story route. Try **First Contact** for a shorter trip. Choose **Play solo** or invite a crew.

### LAN lobby for 1–4

1. Use the same version on a trusted local network (UDP 7777). The host chooses **Host a LAN game → Copy room code** and shares the full `TD-…` invitation privately with friends. It contains the host’s network address and a key for this room.
2. Guests select **Join a LAN game**, paste the code and choose **Connect**. Invitations work on LAN only. Steam invites and internet matchmaking are unavailable.
3. For practice, host a room on your own and choose **Add bot** up to three times. Bots occupy player slots, follow you, help carry heavy loads and attempt rescues. Use **Remove bot** to make room for a friend.
4. The host selects **Start expedition**. Menus and backpacks pause solo play only. The session ends when the host leaves.

### Return Pulse

1. Watch the 32-second opening or press **E** to skip. **Caps Lock** shows directions and distances. The clock and progress are at the top left.
2. Find the battery, microchip and gear. Press **E** to pick up a part. Under the sofa, aim at the tray to the right of the workbench. Hold and release **G** to throw it in for immediate credit. You can also walk up and deliver it with **E**.
3. Once all three parts are installed, stand empty-handed at the tray with the pack closed. Repeat the five- or six-signal sequence. During calibration **1** (Power), **2** (Chip) and **3** (Lens) override quick slots there. A mistake resets your input only.
4. Alternatively, climb onto the resident’s desk and step on the keyboard’s number keys in order. Step off a key before pressing it again. During a blackout, wait for power to return.
5. Return to the tray with free hands and press **E**. In co-op, two teammates must stay at the tray empty-handed and each press **E** within eight seconds. A nearby bot can provide the second confirmation. If time runs out, confirm again.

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

<a id="controls"></a>
## Управление / Controls

| Клавиша / Key | Действие | Action |
| --- | --- | --- |
| WASD · мышь / mouse | Идти и смотреть | Move and look |
| Левый Shift / Left Shift · левый Ctrl / Left Ctrl | Бежать · присесть | Sprint · crouch |
| Alt · V | Удерживать Alt для свободного обзора с обычной чувствительностью. V вдали от лестницы меняет вид от первого или третьего лица | Hold Alt for free look at normal sensitivity. V switches first/third person away from ladders |
| Пробел / Space | Прыжок, в том числе из приседа. В падении нажмите ещё раз, чтобы ухватиться за край | Jump, even from crouch. Press again while falling to catch a ledge |
| V или / or W · S | У лестницы удерживайте V или W для подъёма, S для спуска. После прыжка на лестницу отпустите W и нажмите снова | Hold V or W to ascend a ladder, S to descend. If you jump onto a ladder, release W and press it again |
| W · S · Пробел / Space | На тросе крюка W тянет к зацепу, S возвращает. Отпустите клавиши, чтобы зависнуть. Пробел отсоединяет от троса или лестницы | On the grapple line, W pulls you towards the anchor and S moves you back. Release to hold. Space detaches from a line or ladder |
| E · Пробел / Space · Ctrl | На уступе подтянитесь клавишей E или пробелом, отпустите край клавишей Ctrl | When hanging, pull up with E or Space, release with Ctrl |
| E · G | E подбирает предмет, сдаёт груз или помогает товарищу. G кладёт предмет, удержание и отпускание G бросает его | E picks up, delivers or assists. Tap G to release cargo, hold and release G to throw |
| H · R | H поднимает или опускает товарища без сознания. R позволяет сдаться через 3 с без сознания. После победы ведущий или одиночный игрок начинает заново на R | H carries or sets down a downed teammate. R gives up after 3 seconds downed. After victory press R to restart as host or solo player |
| Caps Lock · Esc | Задание и ориентиры · меню | Objective and markers · menu |
| Tab / B · 1–6 · F | Рюкзак · быстрые ячейки · фонарик в любой ячейке | Backpack · quick slots · flashlight in any slot |
| T · F6 | Удерживать для голосовой связи в LAN · настроить голос или отключить участника | Hold for proximity voice in LAN · adjust voice levels or mute a player |

В **Настройках** измените размер точки прицела, отключите её при значении 0 или выберите цвет. Нажмите **Применить**. Подсказка действия появляется под прицелом.

In **Settings**, choose a reticle colour and dot radius, or set the radius to 0 to hide it. Press **Apply**. Interaction prompts appear below the reticle.

### Рюкзак / Backpack

![Снаряжение и прочность / Gear and durability](Docs/Afterglow/PopPack.png)

**1 130 / 1 500 г** в начальном комплекте. Выберите вещь мышью или стрелками. Перетащите её или нажмите номер ячейки для перемещения или обмена. **Enter** применяет вещь, **Q** передаёт её ближайшему товарищу, **X** выбрасывает.

**Ремонт.** Крюк, фонарик, парашют и верёвка изнашиваются. При нулевой прочности предмет перестаёт работать. Под диваном откройте рюкзак, выберите изношенную вещь и нажмите **Enter**, чтобы восстановить 100% прочности. Оставленные в прошлой одиночной игре базовые инструменты ищите у верстака. В LAN сохраняется раскладка, а предметы выдаёт сервер.

The starting kit weighs **1,130 / 1,500 g**. Select an item with the mouse or arrows. Drag it or press a slot number to move or swap it. **Enter** uses the item, **Q** gives it to a nearby teammate and **X** drops it.

**Repairs.** The hook, flashlight, parachute and rope wear out with use. At zero durability a tool stops working. At the base under the sofa, open your pack, select the worn item and press **Enter** to restore it to 100%. Look by the workbench for basic tools left behind in a previous solo game. LAN play retains your slot order and uses the server’s inventory.

| Старт / Default | Предмет и применение | Gear and use |
| --- | --- | --- |
| 1 | Крюк-кошка. Наведите точку на видимую твёрдую поверхность в пределах 2 м и нажмите 1. Нужно 24 ед. выносливости и свободное место для движения | Aim at a visible solid surface within 2 m and press 1 to fire the grappling hook. Leave room to move and keep 24 stamina available |
| 2 | Фонарик в руке. Луч следует за прицелом | Handheld flashlight. The beam follows your aim |
| 3 | Парашют. Раскройте в падении с запасом высоты и свободным местом над головой. Нажмите ещё раз, чтобы сложить | Parachute. Deploy while falling with enough height and overhead clearance. Press again to fold |
| 4 | Одноразовая аптечка. Восстанавливает до 65 ед. здоровья | First aid kit. Restores up to 65 health once |
| 5 | Верёвка. Встаньте на край лицом к спуску. Держите S для спуска, W для подъёма. Нужно 12 ед. выносливости | Rope. Face outwards at the edge. Hold S to descend or W to climb. Requires 12 stamina |
| 6 | Свободно. Для гайки понадобится 280 г | Empty. A nut needs 280 g of capacity |

## Жизнь в гостиной / Life in the living room

![Жилец в гостиной / The resident in the living room](Docs/Afterglow/TheGiant.png)

**Время и маршруты.** Экспедиция начинается в 06:00. День до 20:00 занимает десять реальных минут, ночь до 06:00 ещё пять. Боковой выход из убежища ведёт под подлокотник. Смотрите под мебель, проходите между шторами, ищите пути на стол по книгам и картонным мосткам. На столе работают клавиши компьютера. Попробуйте также пульт и выключатель света.

**Обнаружение.** У жильца и кота отдельные шкалы справа вверху. Чем дольше и чаще вы на виду, тем сильнее их интерес. Бег и фонарик выдают вас. Присядьте, погасите свет и скройтесь за мебелью, пока шкала не спадёт. Жилец меняет порядок дел и может прерваться, заметив вас. Уходите с его пути. При порывах ветра присядьте за укрытием и помните, что ветер сносит парашют.

**Спасение.** Бросьте монетку в сторону, чтобы отвлечь кота. Под лапой выполните три движения **A** или **D** по подсказке, затем нажмите **E**. Если попали в пылесборник, двигайтесь вдоль стенки, где тяга слабее. У светящихся стрелок сверните к центру и дойдите до подсвеченного люка. Товарищ снаружи может освободить вас клавишей **E** со свободными руками. Этой же клавишей можно привести в чувство раненого. После гибели герой вернётся на базу через три секунды.

**Time and routes.** Expeditions start at 06:00. Daylight lasts ten real minutes until 20:00, then night lasts five minutes until 06:00. Find the side exit under the armrest. Scout under furniture, slip through the curtains and use books and cardboard bridges to reach higher surfaces. Try the desk keyboard, remote and light switch.

**Detection.** The resident and cat each have an awareness meter at the top right. Frequent or prolonged exposure draws attention. Running and your flashlight make you more noticeable. Crouch, switch off the light and break line of sight behind furniture until the meters fade. The resident varies his routine and may stop to investigate. Stay out of his path. When the fan starts, crouch behind cover and remember that gusts can push an open parachute.

**Rescue.** Throw a coin to distract the cat. If pinned under a paw, follow three **A** or **D** prompts and press **E**. Inside the dust bin, walk along the side wall to avoid the strongest suction. At the glowing arrows turn towards the middle and walk to the lit hatch. A teammate outside can free you with empty hands and **E**. Use **E** to revive a downed teammate. After death you respawn at base in three seconds.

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
./Tools/Play.ps1 -Scenarios TDAfterglow,TDBotCheck,TDWorkshop -Render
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

Сборка Shipping попадает в `Saved/Afterglow/Windows`. Скрипт выпуска создаёт `TinyDisaster-0.5.0-Afterglow-Win64.zip` и файл `.sha256` в указанной папке. Для повторной упаковки выберите новую папку. Команда `./Tools/Build.ps1 -Package` создаёт Development в `Saved/Release/Windows`.

Shipping is staged in `Saved/Afterglow/Windows`. The release script creates `TinyDisaster-0.5.0-Afterglow-Win64.zip` and a `.sha256` checksum in the chosen directory. Use a fresh output directory when repackaging. Run `./Tools/Build.ps1 -Package` for a Development build in `Saved/Release/Windows`.

## Документация / Documentation

- [Быстрый старт / Quick start](Docs/QuickStart.txt) · [Голос / Voice](Docs/Voice.md) · [Игровые системы / Gameplay](GAME_DESIGN.md)
- [История версий / Changelog](CHANGELOG.md) · [Результаты тестов / Test report](TEST_REPORT.md) · [Планы / Roadmap](ROADMAP.md)
- [Работа с проектом / Project guide](AGENTS.md) · [Архитектура / Architecture](ARCHITECTURE.md) · [Арт / Art direction](ART_DIRECTION.md)
- [Лицензии / Licences](ASSET_LICENSES.md) · [Pop](Art/Pop/SOURCES.md) · [Снаряжение / Gear](Art/Gear/README.md)
