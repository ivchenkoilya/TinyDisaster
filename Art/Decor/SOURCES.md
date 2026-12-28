# LivedIn · Декор гостиной

Файл `LivedIn.blend` содержит единый статический слой в метрах Blender, а `LivedIn.fbx` — его триангулированный экспорт. Материалы Blender служат для проверки силуэтов. В игре для каждого слота назначается одноимённый материал `/Game/Surfaces/M_…`. Авторские UV моделей с картами сохранены. Для остальных поверхностей использована проекция в метрах по основной плоскости.

## Пересборка

Оставить папки `Art/Decor` и `Art/Wide` рядом друг с другом. Из корня проекта выполнить

```powershell
& "C:\Program Files\Blender Foundation\Blender 4.0\blender.exe" -b --factory-startup --python-exit-code 1 -P Art/Decor/decor.py
```

Исходники читаются из `Art/Wide/CC0`. При необходимости после `--` можно передать полный путь к папке с FBX. Скрипт обновляет только файлы LivedIn в своей папке. Метод экспорта совпадает с `Art/Wide/room.py`. Для Unreal Engine используется масштаб импорта 36, позиция (0, 0, 0), поворот по рысканию 90° и Nanite. Декор предназначен для размещения с профилем NoCollision. Игровые поверхности, лестницы и препятствия остаются в исходном слое мебели.

## Источники

Для оформления повторно использованы модели [Poly Haven](https://polyhaven.com/license), распространяемые по [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Исходники FBX и карты материалов уже входят в проект.

| Модель | Авторы | Применение |
| --- | --- | --- |
| [Potted Plant 02](https://polyhaven.com/a/potted_plant_02) | Rico Cilliers | Терракотовые горшки и маскированная листва, грунт упрощён |
| [Potted Plant 04](https://polyhaven.com/a/potted_plant_04) | James Ray Cock | Суккуленты в нишах и на настенных полках |
| [Book Encyclopedia Set 01](https://polyhaven.com/a/book_encyclopedia_set_01) | John Malcolm | Книги с разными обложками и страницами |
| [Ceramic Vase 01](https://polyhaven.com/a/ceramic_vase_01) | James Ray Cock | Вазы с материалом Ceramic |
| [Hanging Picture Frame 02](https://polyhaven.com/a/hanging_picture_frame_02) | James Ray Cock | Картина над креслом, деревянная рама без стекла |
| [Wall Clock](https://polyhaven.com/a/wall_clock) | PierreB3D | Часы со стрелками над торшером |
| [Binder Notebook](https://polyhaven.com/a/binder_notebook) | DaDrood | Записные книжки |
| [Round Spectacles](https://polyhaven.com/a/round_spectacles) | Sean Buckley | Очки без прозрачных линз |

В Blender также смоделированы подвесы кашпо и ниспадающие плети, пара акустических колонок с отдельными динамиками и проводами, полки с латунными раскосами, панно с горным пейзажем, ботаническая иллюстрация и связки ключей. Вспомогательные функции геометрии и материалов перенесены из `Art/Wide/room.py`.
