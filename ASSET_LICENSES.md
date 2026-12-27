# TINY DISASTER · Реестр ассетов Alpha 1

Сверка источников на 26 декабря 2026 года. Для перечисленных ниже заимствованных материалов авторы указывают [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/legalcode). Условия допускают переработку, коммерческое использование и распространение исходников. Запись о происхождении относится и к копиям после импорта в Unreal. Она не распространяет CC0 на проект целиком.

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

**Перед выпуском в Steam** отразите в разделе Pre-Generated [анкеты Steamworks](https://partner.steamgames.com/doc/gettingstarted/contentsurvey) применение генеративных инструментов. По данным Grab3D, базовая сетка и текстуры Hiker получены в Meshy и доработаны в Blender. При подготовке окружения и предметов использованы созданные при помощи ИИ скрипты моделирования. Проверьте полный состав релизной сборки перед отправкой анкеты.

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

## Звуковые эффекты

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
