# TINY DISASTER · Реестр ассетов

Сведения об источниках для выпусков 26–29 декабря 2026 года. Для материалов с пометкой [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/legalcode) разрешены переработка, коммерческое использование и распространение исходников. Запись о происхождении относится и к копиям после импорта в Unreal. У музыки, шрифтов и программных компонентов свои условия.

## After Dark · 0.9.0

- [Исходники и условия использования паука](Art/Fauna/SOURCES.md). Wolf Spider от vinish.dev, CC BY 4.0. В Blender изменены масштаб, ориентация, материалы и привязка лап. Модель таракана, кокон и паутина созданы для игры.
- [Ночная фонотека](Art/Night/SOURCES.md). Пять записей BigSoundBank под CC0 обработаны для улицы, дыхания и движения членистоногих. Скрипты [обработки](Tools/MixNight.py) и [импорта](Tools/ImportNight.py).
- [Ночное снаряжение](Docs/NightGear.md) создано для проекта в [Blender](Art/NightGear/night.py) с существующей палитрой инструментов. Оборудование использует библиотеку звуков проекта.

## The Hideout · 0.7.0

### Убежище

Для Tiny Disaster в Blender 4.0 изготовлены 13 моделей. Это предметы восьми станций, увеличительная лампа, распределительная шина с приборами, диагностический модуль, поворотное кольцо и медаль. [Сцена Blender](Art/Hideout/Hideout.blend) и [генератор](Art/Hideout/hideout.py) используют [палитру снаряжения](Art/Gear/palette.json). [Импортёр сеток](Tools/ImportHideout.py) назначает материалы `M_Gear_*`. В игре детали крепятся к [мастерской Instinct](Art/Pop/SOURCES.md). Подвес светильников использует трос `SM_Line` из Little Survivors.

Дерево, штукатурка и ткань взяты из существующих карт Kitchen Wood, White Plaster 02, Fabric 044 и Knitted Fleece. Авторы и ссылки приведены ниже. Для пластика и металла использованы [карты предметов](Art/Props/SOURCES.md) на основе Plastic 013B, Metal 032 и Surface Imperfections 008 от ambientCG. Все эти карты опубликованы по CC0.

### Гардероб

[Скрипт Blender](Art/Explorer/tailor.py) создал `T_Threads.png` по UV-развёртке `SK_Explorer.fbx`. Исходные модели Grab3D [Hiker](https://grab3d.com/dl/hiker/LICENSE.txt) и [Baseball Cap](https://grab3d.com/models/props/baseball-cap/) распространяются по [CC0](https://grab3d.com/license/). Красный канал маски выделяет рюкзак, зелёный — кепку, синий — ремни, застёжки и нашивку. [Материал для Unreal](Tools/ImportThreads.py) использует существующие карты цвета и нормалей исследователя.

### Звуки магазина и верстака

[Скрипт сведения](Tools/MixHideout.py) нарезает локальные записи CC0, меняет скорость, фильтрует частоты и ограничивает пики. [Импортёр](Tools/ImportHideoutAudio.py) загружает два коротких эффекта без зацикливания в формате PCM WAV, 48 кГц, 16 бит, моно.

| Эффект | Слои из `Art/Audio` | Первоисточники |
| --- | --- | --- |
| Change · монеты и застёжка сумки | Impact, Grapnel, Satchel | [shelbyshark](https://freesound.org/people/shelbyshark/sounds/501231/), [Reitanna](https://freesound.org/people/Reitanna/sounds/264148/), Kenney [RPG Audio](https://kenney.nl/assets/rpg-audio) и [Impact Sounds](https://kenney.nl/assets/impact-sounds) |
| Ratchet · храповик и удар по дереву | Satchel, Grapnel, SwitchOn, Coil | Kenney [RPG Audio](https://kenney.nl/assets/rpg-audio), [Impact Sounds](https://kenney.nl/assets/impact-sounds) и [Interface Sounds](https://kenney.nl/assets/interface-sounds) |

## Instinct · 0.6.0

[Реестр мастерской](Art/Pop/SOURCES.md) описывает оригинальную анимацию «Альпийский экспресс», корпуса часов, укрытия и эмалевые таблички. Для надписей на `Enamel.png` использованы растровые оттиски Ubuntu Bold и Medium компании Canonical по [Ubuntu Font Licence 1.0](https://canonical.com/legal/font-licence). Файлы шрифтов в комплект не входят. Модель [кистей жильца](Art/Resident/SOURCES.md) переработана из Man in T-Shirt and Jeans от Grab3D, CC0. [Бытовая техника и прихожая](Art/Devices/SOURCES.md) созданы в Blender на основе существующей комнаты.

## Pop

Музыка PopMenu, PopWander и PopPulse создана для игры с помощью Sound, нарезана на три фрагмента по 24 секунды с коротким сглаживанием границ. К этим записям не относится лицензия библиотечных эффектов CC0.

- Дополнительные формы кистей в `SK_ExplorerGrip` созданы в Blender из исходного исследователя. Авторство и лицензия исходной модели сохранены.
- Ковёр использует локальные карты [Carpet 016](https://ambientcg.com/view?id=Carpet016) и [Carpet 004](https://ambientcg.com/view?id=Carpet004) от ambientCG, CC0. Кубик, устройство восстановления роста, детали базы и настенные иллюстрации сделаны для проекта с материалами из прежней палитры.
- Клавиатура, пульт, коридор и дополнительные предметы созданы для проекта на основе существующей комнаты Art/Wide и палитры Art/Gear. Перечень исходных покрытий приведён ниже.

## The Giant

- Хозяин. Grab3D, [Man in T-Shirt and Jeans](https://grab3d.com/models/characters/man-in-t-shirt/), [CC0](https://grab3d.com/dl/man-in-t-shirt/LICENSE.txt). [Модель и движение](Art/Resident/SOURCES.md).
- Кот. Mint, [Bengal Cat](https://mint.gg/free-3d-models/bengal-cat), CC0. [Скелет и подготовка](Art/Cat/SOURCES.md).
- Звук. Одиннадцать записей Freesound по CC0 сведены в десять эффектов для шагов и вибрации пола, двери, одежды, кресла, кота, вентилятора и падения предмета. [Авторы, ссылки на записи и обработка](Art/HouseAudio/SOURCES.md). В репозиторий входят обработанные WAV и [скрипт сведения](Tools/MixHouse.py).
- [Модели окружения](Art/House/SOURCES.md) созданы в Blender для проекта из собственных сеток и существующих материалов. Ассеты Fab Standard в открытый набор исходников не переносились.

## Little Survivors

Для голосового чата используется реализация Opus из модуля Voice Unreal Engine. [Уведомление Opus](Docs/Opus_License.txt) включено и в комплект для Windows. Условия для аудиокодека и движка отделены от лицензий игровых моделей и эффектов.

Шесть моделей снаряжения, трос и сложенный парашют изготовлены в Blender для Tiny Disaster. [Исходники и описание](Art/Gear/README.md). На спине используется рюкзак существующего персонажа Hiker. Изображения пользователя служили визуальными ориентирами.

Новые эффекты в Art/Audio сведены из трёх библиотек Kenney, каждая с [лицензией CC0](https://creativecommons.org/publicdomain/zero/1.0/). Исходники эффектов разрешено распространять и изменять. Звуковые слои обрезаны, переозвучены на разной скорости и сведены в моно 48 кГц. Рецепты — в [MixGear.py](Tools/MixGear.py).

| Библиотека | Оригинальные звуки |
| --- | --- |
| Kenney · [RPG Audio](https://kenney.nl/assets/rpg-audio) | cloth1–4, clothBelt, beltHandle2, bookFlip1, bookFlip3, creak2, handleSmallLeather, metalClick, metalLatch |
| Kenney · [Impact Sounds](https://kenney.nl/assets/impact-sounds) | impactMetal_light_002, impactSoft_heavy_001, impactWood_medium_000 |
| Kenney · [Interface Sounds](https://kenney.nl/assets/interface-sounds) | switch_004 |

## The Beginning

Реестры [декора гостиной](Art/Decor/SOURCES.md) и [инструментов в мастерской](Art/Workshop/SOURCES.md) содержат прямые ссылки на модели, сведения об авторах и описание изменений. Бумажный самолётик, шкала, условные знаки меню и значок Windows разработаны для Tiny Disaster. Скрипт Tools/MakeIcon.ps1 воспроизводит значок в семи размерах. Шрифты меню — штатные шрифты Unreal Engine.

## Геометрия и анимация

Дополнения к гостиной с авторами, лицензиями и источниками перечислены в [реестре интерьера](Art/Room/SOURCES.md). Для новых материалов используются условия [Poly Haven CC0](https://polyhaven.com/license) и [ambientCG CC0](https://docs.ambientcg.com/license/).

| Слой | Автор | Источник |
| --- | --- | --- |
| Панорама двора за стеклом | Greg Zaal | [Sunny Vondelpark](https://polyhaven.com/a/sunny_vondelpark), тонально сжатая панорама |
| Пряжа пледа | colormass, Rico Cilliers | [Knitted Fleece](https://polyhaven.com/a/knitted_fleece), 2048² |
| Клетчатый текстиль | colormass, Rico Cilliers | [Wool Bouclé](https://polyhaven.com/a/wool_boucle), 2048² |
| Ковёр и ворс | ambientCG | [Carpet 016](https://ambientcg.com/view?id=Carpet016), 2048² |
| Кепка главного героя | Grab3D | [Baseball Cap](https://grab3d.com/models/props/baseball-cap/), [CC0](https://grab3d.com/license/), подогнана под голову и скелет Hiker |

| Ресурс | Автор и условия | Использование |
| --- | --- | --- |
| [Modern Arm Chair 01](https://polyhaven.com/a/modern_arm_chair_01) | Vibrant Nordic, [Poly Haven CC0](https://polyhaven.com/license) | Файл `Art/Room/modern_arm_chair_01_1k.fbx`. Для гостиной скорректированы размеры и назначены материалы палитры |
| [Hiker, rigged](https://grab3d.com/models/characters/hiker/) | Grab3D, [CC0 и происхождение модели](https://grab3d.com/dl/hiker/LICENSE.txt), [разрешение на публикацию переработанных файлов](https://grab3d.com/license/) | В `Art/Explorer` находятся облегчённая сетка, скелет, четыре цветовых варианта, карта нормалей и выборки ходьбы и бега. Переходы и дополнительные позы заданы в проекте |

Для повторной обработки персонажа нужен [исходный GLB](https://grab3d.com/dl/hiker-rigged/hiker-rigged.glb). Скрипт сверяет SHA-256 с проверенной версией `1235034c1d7224aeba9a51fe528bf80a19cd37ba67a8897a4a07d8781b96fbb1`.

**Перед выпуском в Steam** отразите в разделе Pre-Generated [анкеты Steamworks](https://partner.steamgames.com/doc/gettingstarted/contentsurvey) применение генеративных инструментов. По данным Grab3D, базовые сетки и текстуры Hiker и Man in T-Shirt and Jeans получены в Meshy и доработаны в Blender. При подготовке окружения и предметов использованы созданные при помощи ИИ скрипты моделирования. Проверьте полный состав релизной сборки перед отправкой анкеты.

Для повторного экспорта персонажа укажите вторым файлом [исходную модель кепки](https://grab3d.com/dl/baseball-cap/baseball-cap.glb). Восемь видов предметов сделаны в Blender для этой игры, четыре адаптированы из моделей Grab3D. В каталоге предметов описана растеризация надписей. Файлы шрифтов не включены. Диагностика `Art/Room/check_mcp.py` использует отдельно установленный модуль `blender_mcp`. Его нет в зависимостях игры. Ни один из предоставленных референсов не встроен в сцену.

## Материалы

В [каталоге предметов](Art/Props/SOURCES.md) перечислены дополнения от Grab3D (карандаш, катушка, ластик, кубик, [CC0](https://grab3d.com/license/)) и картографические материалы ambientCG [Cork 001](https://ambientcg.com/a/Cork001), [Plastic 013B](https://ambientcg.com/a/Plastic013B), [Surface Imperfections 008](https://ambientcg.com/a/SurfaceImperfections008), CC0.

В `Art/Surfaces` для каждой поверхности сохранены исходные JPEG с суффиксами `BaseColor`, `NormalDX` и `Roughness`. Каналы цвета и шероховатости корректируются в материале Unreal. Условия библиотек доступны у [Poly Haven](https://polyhaven.com/license) и [ambientCG](https://docs.ambientcg.com/license/).

| Префикс | Источник | Автор | Размер карт |
| --- | --- | --- | --- |
| Floor | [Oak Wood Planks](https://polyhaven.com/a/oak_wood_planks) | Dimitrios Savva | 2048² |
| Wood | [Kitchen Wood](https://polyhaven.com/a/kitchen_wood) | Rob Tuytel | 2048² |
| Plaster | [White Plaster 02](https://polyhaven.com/a/white_plaster_02) | Rob Tuytel | 1024² |
| Sofa | [Fabric 044](https://ambientcg.com/a/Fabric044) | ambientCG | 1024² |
| Rug | [Carpet 004](https://ambientcg.com/a/Carpet004) | ambientCG | 1024² |
| Curtain | [Fabric 032](https://ambientcg.com/a/Fabric032) | ambientCG | 1024² |
| Cardboard | [Cardboard 002](https://ambientcg.com/a/Cardboard002) | ambientCG | 1024² |
| Metal | [Metal 032](https://ambientcg.com/a/Metal032) | ambientCG | 1024² |

## Новые ресурсы Domestic Chaos

Происхождение геометрии и карт отмечено в каталогах [дополнительной части комнаты](Art/Wide/SOURCES.md), [маршрутов и компонентов](Art/Kit/SOURCES.md) и [робота](Art/Vacuum/SOURCES.md). Записи для событий взяты из Freesound по лицензии CC0. Для игры они обрезаны, отфильтрованы и переведены в моно 48 кГц.

| Событие | Источник |
| --- | --- |
| Работа мотора, зациклено с перекрёстным затуханием | DJ Burnham · [Vacuum Cleaner switch on, run, switch off 2](https://freesound.org/people/DJ%20Burnham/sounds/141682/) |
| Всасывание | bdunis4 · [Vacuum cleaner](https://freesound.org/people/bdunis4/sounds/271460/) |
| Предупреждение | SamsterBirdies · [beep](https://freesound.org/people/SamsterBirdies/sounds/561347/) |
| Доставка | Beetlemuse · [Answering Machine Beep 2](https://freesound.org/people/Beetlemuse/sounds/671235/) |
| Лазание | Сведение шага по дереву и шороха куртки из первого набора |

## Звуковые эффекты Miniature World

На страницах записей Freesound ниже указана Creative Commons 0. Использованы фрагменты общедоступных HQ MP3 с CDN Freesound. После нарезки применены фильтрация низкочастотного шума, регулировка уровня, короткие затухания и сведение слоёв. Формат проекта — PCM WAV, 48 кГц, 16 бит. Все события моно, фон комнаты стереофонический с перекрёстным затуханием для зацикливания.

| Файлы в `Art/Audio` | Автор и оригинал |
| --- | --- |
| StepWood1, StepWood2, слой Land | martian · [footstep on wood foley](https://freesound.org/people/martian/sounds/19292/) |
| StepRug1, StepRug2 | Yuval · [footsteps staircase carpet](https://freesound.org/people/Yuval/sounds/205749/) |
| Room | Yuval · [bedroom roomtone evening](https://freesound.org/people/Yuval/sounds/196199/) |
| Jump, Land, Pickup | Nox_Sound · [Foley Cloth Movement Jacket](https://freesound.org/people/Nox_Sound/sounds/555307/) |
| Слой Jump | GiocoSound · [Footstep Wood Toe 1](https://freesound.org/people/GiocoSound/sounds/421153/) |
| Слой Land | SoundsAreGr8 · [Footstep on wood](https://freesound.org/people/SoundsAreGr8/sounds/340983/) |
| Impact | shelbyshark · [Drop Small Object Onto Tile (2)](https://freesound.org/people/shelbyshark/sounds/501231/) |
| Impact, Pickup | Reitanna · [drop metal thing](https://freesound.org/people/Reitanna/sounds/264148/) |
| Click | Kolombooo · [Button click](https://freesound.org/people/Kolombooo/sounds/629020/) |

При замене исходника сохраните ссылку на конкретную версию, автора, условия распространения исходных файлов и описание изменений. Для публичного репозитория отдельно проверьте право публикации исходника даже при наличии разрешения на использование внутри игры.

## Музыка, мастерская и интерьер 0.5

- Звуки лаборатории, разгона колец, перегрузки и переноса [Transfer](Art/Audio/Transfer.wav) созданы для игры с помощью Sound. Для монтажа отрегулированы громкость и длительность.
- Оригинальная тема главного меню [Afterglow](Art/Audio/Afterglow.wav) создана для Tiny Disaster с помощью Sound. Лицензия CC0 на библиотечные эффекты на неё не распространяется.
- Пять интерьерных отпечатков Print1–5 из [Art/Pop](Art/Pop) созданы для Tiny Disaster с помощью OpenAI ImageGen. Исходные PNG импортируются как матовые настенные репродукции.
- Набор ремонтных инструментов собран из [плоскогубцев, отвёрток и разводного ключа Grab3D](Art/Workshop/SOURCES.md) по [лицензии CC0](https://grab3d.com/license/). Сохранены оригинальные UV и PBR-карты. Механизмы подачи, измерительная оснастка, провода, короба и дополнительные детали изготовлены в Blender для проекта.
- Кириллические таблички преобразованы в геометрию из гарнитуры Inter, Rasmus Andersson, [SIL Open Font License 1.1](https://github.com/rsms/inter/blob/master/LICENSE.txt). Шрифт входит в комплект Blender 4.0 и в игру отдельным файлом не поставляется.

## Fold · кот из The Hideout

Модель, скелетная привязка и три карты материала созданы для Tiny Disaster с нуля в Blender по фотографиям Ильи. Авторская работа проекта при помощи Codex. Источники проекта находятся в [Art/Fold](Art/Fold). Фотографии в файлы игры не включены. Отдельное разрешение на распространение модели за пределами проекта не предоставлялось. Название SK_Bengal сохранено для совместимости с игровым кодом. Запись о Mint выше относится к предыдущему варианту кота.

## Kitchen Chaos · 0.8.0

Кухонный интерьер, поверхности воды, посуда и механизмы в [Art/Kitchen](Art/Kitchen), посуда и продукты жильца в Art/Service, модели и изображения предметов в Art/KitchenGear созданы в Blender для Tiny Disaster. Используются общие карты материалов комнаты и снаряжения, перечисленные выше. Геометрия проёма получена из исходной оболочки Wide.blend.

Нормаль ряби water_n и лёгкая система частиц FountainLightweight используются из установленного Unreal Engine 5.9. Исходные файлы движка в репозиторий не копируются. Сборка использует их как встроенные ресурсы Unreal.

[Звуки кухни и исходные записи](Art/Kitchen/SOURCES.md) получены из библиотеки BigSoundBank (LaSonotheque), CC0. Подготовлены отдельные монофонические фрагменты и бесшовные циклы. Шаги на плитке используют исходные записи обуви на твёрдом бетонном полу.
Энергомодуль и маркировка источника питания созданы в Blender для главы 02. Новая форма кисти жильца основана на той же модели Grab3D с лицензией CC0, см. [источник и скелет](Art/Resident/SOURCES.md).
