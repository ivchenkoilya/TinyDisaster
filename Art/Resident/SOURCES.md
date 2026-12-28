# Хозяин квартиры

[Man in T-Shirt and Jeans](https://grab3d.com/models/characters/man-in-t-shirt/), Grab3D, [CC0](https://grab3d.com/dl/man-in-t-shirt/LICENSE.txt). Базовая модель и текстуры подготовлены с помощью Meshy и доработаны в Blender. Исходная ходьба взята из того же [файла с ригом](https://grab3d.com/dl/man-in-t-shirt-rigged/man-in-t-shirt-rigged.glb). Скрипт сверяет SHA-256 перед импортом. Ассеты и их модификации разрешены для распространения по [условиям Grab3D](https://grab3d.com/license/).

В Blender 4.0 из корня репозитория

~~~powershell
& "C:\Program Files\Blender Foundation\Blender 4.0\blender.exe" --background --factory-startup --python-exit-code 1 --python Art/Resident/build.py -- "путь к man-in-t-shirt-rigged.glb"
~~~

Для проверки экспортируемой сетки установленным аддоном Blender MCP можно добавить параметр **--addons blender_mcp** после **--factory-startup**. Скрипт получает сведения об объекте в том же процессе. Для регистрации в редакторе используйте командлет PythonScript с Tools/ImportResident.py и параметром **-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"**. Все подготовленные файлы доступны в репозитории, для игры повторный импорт не нужен.

Высота исходного скелета с сеткой в прямой стойке составляет 178 см. В игровой сцене размер приведён к 6 480 единицам UE. Ключи шага измерены от пола. Позы отдыха, просмотра телевизора, работы, взаимодействия с вещами и уборки рассчитаны в build.py. Верх тела и переходы смешиваются в ResidentVisual.cpp.
