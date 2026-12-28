# The Giant · Предметы гостиной

Семь моделей изготовлены для Tiny Disaster в Blender 4.0. [house.py](house.py) строит сетки через общие функции [parts.py](../Gear/parts.py), экспортирует каждый предмет в FBX и сохраняет обзорную сцену `House.blend`. Положение предметов в этой сцене предназначено для проверки моделей. В игре их расставляет [HouseScene.cpp](../../Source/TinyDisaster/HouseScene.cpp).

| Сетка | Особенности |
| --- | --- |
| `SM_Circulator` | Неподвижная часть вентилятора с проволочной решёткой, кнопками и кабелем |
| `SM_Impeller` | Ступица и пять лопастей. Ось вращения совпадает с локальной X. Центр в игре расположен на 1050 единиц выше основания |
| `SM_Ottoman` | Обитое сиденье и четыре ножки. Отдельные формы столкновений оставляют проход под сиденьем |
| `SM_Atlas` | Книга с тканевым переплётом, закладкой и тиснением |
| `SM_Pillow` | Подушка с кантом и пуговицами |
| `SM_DoorLeaf` | Дверное полотно с ручками. Ось расположена у косяка |
| `SM_Threshold` | Тёмный фон проёма за дверью |

## Карты и материалы

Названия слотов совпадают с ключами [палитры снаряжения](../Gear/palette.json). В Unreal используются существующие материалы `/Game/Gear/M_Gear_*`. Исходные карты сторонних авторов распространяются по [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Авторы и ссылки на оригиналы приведены в [реестре](../../ASSET_LICENSES.md) и [описании материалов мелких предметов](../Props/SOURCES.md).

| Слоты | Карты проекта | Источник |
| --- | --- | --- |
| Wire, Honey | Nickel | ambientCG Metal 032 и Surface Imperfections 008 |
| Tape | Cap | ambientCG Plastic 013B и Surface Imperfections 008 |
| Cloth, Oat, Oxide | Sofa | ambientCG Fabric 044 |
| Wood | Wood | Rob Tuytel, Kitchen Wood |
| Reed | Knit | colormass и Rico Cilliers, Knitted Fleece |
| Leaf, Fold | Plaster | Rob Tuytel, White Plaster 02 |

Материал экрана `M_Television` использует существующую панораму двора `Courtyard` из [Sunny Vondelpark](https://polyhaven.com/a/sunny_vondelpark) Грега Заала, Poly Haven. Материал тюля `M_Breeze` построен в Unreal из констант и функции смещения вершин. Его параметр `Breeze` меняется при разгоне и остановке вентилятора.

## Воспроизведение

Для запуска игры достаточно пакетов в `Content/House`. Чтобы пересоздать модели, запустите отдельный процесс Blender из корня репозитория. При установленном аддоне Blender MCP после `--factory-startup` можно добавить `--addons blender_mcp` для локальной проверки объекта вентилятора.

~~~powershell
& "C:\Program Files\Blender Foundation\Blender 4.0\blender.exe" --background --factory-startup --python-exit-code 1 --python Art/House/house.py
~~~

Перед импортом проверьте наличие материалов снаряжения и текстуры двора в проекте. В PowerShell 7 выполните из корня проекта

~~~powershell
$UE = 'C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
foreach ($Script in 'ImportHouse.py','ImportBreeze.py') {
    & $UE "$PWD\TinyDisaster.uproject" -run=pythonscript "-script=$PWD\Tools\$Script" '-ExecCmds=Interchange.FeatureFlags.Import.FBX 0' '-ddc=(InstalledEnginePak,InstalledLocal)' -unattended -nullrhi -nosound -NoP4
    if ($LASTEXITCODE -ne 0) { throw "Ошибка импорта $Script" }
}
~~~

[ImportHouse.py](../../Tools/ImportHouse.py) переводит размеры FBX в игровые единицы с масштабом 36, назначает материалы и создаёт `M_Television`. [ImportBreeze.py](../../Tools/ImportBreeze.py) пересобирает граф `M_Breeze`. Обе операции перезаписывают соответствующие пакеты. После изменения размеров проверьте привязку крыльчатки, коллизии пуфа и свободное пространство у подвижной книги в игре.
