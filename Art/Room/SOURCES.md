# Гостиная Tiny Disaster

## Модели и карты Poly Haven

Все указанные в таблице исходники опубликованы на условиях [CC0 1.0](https://polyhaven.com/license). Их можно изменять и распространять вместе с игрой и проектом. Исходники новых моделей сохранены в папке CC0 под именами ресурсов Poly Haven. Другие файлы Tiny Disaster сохраняют свои условия использования.

| Модель | Авторы | Применение и обработка |
| --- | --- | --- |
| [Book Encyclopedia Set 01](https://polyhaven.com/a/book_encyclopedia_set_01) | John Malcolm | Шесть томов на столе и под ним. Переплёты BookPrint 4K и бумага Pages 2K |
| [Potted Plant 02](https://polyhaven.com/a/potted_plant_02) | Rico Cilliers | Растения на подоконнике и тумбе. Foliage 2K с маской, ClayPot 1K. Камешки в грунте заменены упрощённой вставкой |
| [Potted Plant 04](https://polyhaven.com/a/potted_plant_04) | James Ray Cock | Суккуленты на подоконнике и тумбе, Succulent 1K |
| [Alarm Clock 01](https://polyhaven.com/a/alarm_clock_01) | Yann Kervran и James Ray Cock | Будильник на тумбе со стрелками. Удалено стекло, карты Clock 1K |
| [Throw Pillows 01](https://polyhaven.com/a/throw_pillows_01) | Serhii Khromov | Две подушки на диване в обивке Canvas и Velvet |
| [Ceramic Vase 01](https://polyhaven.com/a/ceramic_vase_01) | James Ray Cock | Керамическая ваза на тумбе, материал Ceramic |
| [Modern Arm Chair 01](https://polyhaven.com/a/modern_arm_chair_01) | Vibrant Nordic | Кресло из предыдущей версии. Положение изменено с учётом складок штор |

Для материалов с исходной UV-развёрткой сохранены карты цвета Diff, нормалей N в формате DirectX и шероховатости R. Для листьев требуется маска Foliage_Alpha и двусторонний материал. Для тюля нужен двусторонний полупрозрачный материал Sheer. Основные материалы комнаты указаны в [реестре проекта](../../ASSET_LICENSES.md).

## Воспроизведение

Сцену заново создаёт Blender 4.0 при запуске room.py в фоновом режиме с --factory-startup. Скрипт сохраняет LivingRoom.blend, общую модель и девять FBX в Parts. Цвета в Blender служат для проверки расположения объектов. Итоговые материалы настраиваются в Unreal Engine. Файл hem.json содержит 78 точек крепления бахромы в метрах Blender. Повторный экспорт меняет геометрию и точки крепления вместе.

Мягкие части дивана, складки покрывала, подшитый край, занавески, свисающие побеги, пульт и канцелярские принадлежности смоделированы для этой комнаты в Blender. Конструкция дивана учитывает размеры мастерской под ним.

Мятые бумажки и магазинный чек генерирует отдельно Paper/trail.py. Надписи вымышлены и превращены в геометрию встроенным шрифтом Blender. Модель Paper/PaperTrail.fbx предназначена для декоративного размещения без физической коллизии.
