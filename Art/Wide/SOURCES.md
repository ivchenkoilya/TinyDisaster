# Комната · Domestic Chaos

## Происхождение

Новые модели, карты цвета, нормалей DirectX и шероховатости взяты из каталога [Poly Haven](https://polyhaven.com/license) на условиях [CC0](https://creativecommons.org/publicdomain/zero/1.0/). У пахиры используется также карта непрозрачности листьев. Файлы в `CC0` предназначены для повторного экспорта. Геометрия объединена по зонам с сохранением исходных UV. Папка содержит и материалы первой версии для окна и книг.

| Слот | Источник | Автор | Карты |
| --- | --- | --- | --- |
| Notebook | [classic_laptop](https://polyhaven.com/a/classic_laptop) | Arrangemonk | 2k |
| AngleLamp | [desk_lamp_arm_01](https://polyhaven.com/a/desk_lamp_arm_01) | Yann Kervran, Kuutti Siitonen | 1k |
| Parcel | [cardboard_box_01](https://polyhaven.com/a/cardboard_box_01) | Rahul Chaudhary | 2k |
| Lounge | [mid_century_lounge_chair](https://polyhaven.com/a/mid_century_lounge_chair) | Kuutti Siitonen | 2k |
| Binder | [binder_notebook](https://polyhaven.com/a/binder_notebook) | DaDrood | 1k |
| Seat | [dining_chair_02](https://polyhaven.com/a/dining_chair_02) | James Ray Cock | 1k |
| Spectacles | [round_spectacles](https://polyhaven.com/a/round_spectacles) | Sean Buckley | 1k |
| Library | [wooden_bookshelf_worn](https://polyhaven.com/a/wooden_bookshelf_worn) | Ulan Cabanilla | 2k |
| DisplayShelf | [wooden_display_shelves_01](https://polyhaven.com/a/wooden_display_shelves_01) | James Ray Cock | 2k |
| Office | [metal_office_desk](https://polyhaven.com/a/metal_office_desk) | Ulan Cabanilla | 2k |
| Pendant | [modern_ceiling_lamp_01](https://polyhaven.com/a/modern_ceiling_lamp_01) | James Ray Cock | 1k |
| Stationery | [stationery_supplies](https://polyhaven.com/a/stationery_supplies) | Mateusz Sadek | 1k |
| Pachira | [pachira_aquatica_01](https://polyhaven.com/a/pachira_aquatica_01) | Rob Tuytel, Rico Cilliers | 2k |
| Framed | [hanging_picture_frame_02](https://polyhaven.com/a/hanging_picture_frame_02) | James Ray Cock | 1k |
| SideTable | [side_table_01](https://polyhaven.com/a/side_table_01) | James Ray Cock | 1k |
| WallClock | [wall_clock](https://polyhaven.com/a/wall_clock) | PierreB3D | 1k |

В этой сцене повторно используются источники первой гостиной из [реестра интерьера](../Room/SOURCES.md). Для лампы сохранены пружины и шарниры, вместо струбцины сделано настольное основание. Внешнее стекло рам и очков снято. Стволы пахиры используют древесную отделку, листья — оригинальный атлас. Книги с гравировкой, рабочая доска, проводка, плетёные крепления лестницы, коробки для архивов и скамья рассчитаны под размеры проходов в Blender.

## Повторная сборка

В Blender 4.0 запустите `blender --background --factory-startup -P room.py` из этой папки. Скрипт создаёт `Wide.blend`, палитру и шесть FBX для Unreal. Все части имеют общий центр. Используйте множитель импорта 36 и поворот вокруг вертикали 90 градусов. `LivingShell` содержит пол и стены, `Voile` содержит прозрачные занавески. Исходные диван, журнальный стол, телевизионная тумба, кресло у окна, светильник, ковёр, мастерская и бумажки подключаются отдельно на карте. Внутренние размеры расширенной комнаты составляют 4,6 × 11,4 м.

## Проверенные опоры

После повторного импорта пяти исходных моделей до разделения занавесок в Blender на всех мешах сохранились UV. Проверка `mesh.validate()` не потребовала исправлений. Высоты измерены пересечением луча с готовыми FBX. Проходимость персонажа проверяется отдельно в игре.

- На линии у книжного шкафа при Y = −2,40 м высота каждой из семи опор растёт на 56 мм до второй полки на высоте 391,9 мм.
- Рядом с креслом у бокового окна игрок поднимается по книгам и архивным коробкам вдоль X = −0,827 м от Y = −5,85 к −5,08 м. От верхней книги путь к сиденью идёт влево по X. Между опорами перепад до 63 мм.
- У письменного стола одна самодельная лестница из двух тонких планок с 24 перевязанными ступенями. Её ось проходит от (1,05, −4,39, 0) до (1,34, −4,39, 0,7875) м. Высота столешницы при выходе составляет около 787 мм.
