# Снаряжение Little Survivors

Модели, палитра и свет для предметной съёмки созданы в Blender 4.0 для Tiny Disaster. Геометрия отрисована в Cycles с прозрачным фоном. Для иконки детали используется ранее изготовленная модель из Art/Props/Nut.fbx. Карты материалов берутся из существующей библиотеки проекта, см. [реестр](../../ASSET_LICENSES.md). Файлы референсов не распространяются.

Из корня проекта в PowerShell запустите отдельный фоновый Blender. При наличии установленного аддона Blender MCP к команде после factory-startup можно добавить --addons blender_mcp. Проверка идёт внутри процесса без открытия порта.

~~~powershell
& "C:\Program Files\Blender Foundation\Blender 4.0\blender.exe" --background --factory-startup --python-exit-code 1 --python Art/Gear/gear.py
$UE="C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $UE "$PWD\TinyDisaster.uproject" -run=pythonscript "-script=$PWD\Tools\ImportGear.py" -unattended -nullrhi -nosound -NoP4
~~~

В каталоге Content/Gear находятся восемь статических сеток с префиксом SM_, 15 материалов M_Gear_ и семь иконок T_. При импорте размеры в сантиметрах UE проверяются автоматически после применения масштаба 36. Центр купола находится над точкой подвеса. Ось фонарика +X, ось нити Z. Для предмета на полу используется сложенный вариант парашюта Folded. На скелете исследователя сохранён вшитый рюкзак Hiker, чтобы избежать наложения двух моделей.
