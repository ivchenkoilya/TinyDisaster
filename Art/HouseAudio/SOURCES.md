# The Giant · Звуки квартиры

Для десяти эффектов использованы одиннадцать записей Freesound. На странице каждого оригинала указана [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/). Проверено 28 декабря 2026 года. Записи разрешено изменять, использовать в коммерческих играх и распространять вместе с исходниками. В проекте лежат обработанные монофонические WAV, 48 кГц, PCM 16 бит.

| Запись и автор | Файлы в Art/Audio |
| --- | --- |
| [Floor Footsteps](https://freesound.org/people/sgrowe/sounds/342543/) · sgrowe | HouseStep1, HouseStep2 |
| [Wooden Floor Body Slams](https://freesound.org/people/Project_Trident/sounds/128103/) · Project_Trident, Simon Panrucker и Carl Peck | HouseStep1, HouseStep2, HouseRumble, HouseFall, DoorOpen |
| [Distant Thunder](https://freesound.org/people/richwise/sounds/361401/) · richwise | HouseStep1, HouseStep2, HouseRumble |
| [Foley - Cotton clothes rustling - Fabric movement sound.wav](https://freesound.org/people/khenshom/sounds/481075/) · khenshom | HouseCloth, HouseStep1, HouseStep2, SeatCreak |
| [Door creak open close.wav](https://freesound.org/people/saturdaysoundguy/sounds/388018/) · saturdaysoundguy | DoorOpen |
| [Creaky Chair Sit](https://freesound.org/people/LewisEmmott5/sounds/732163/) · LewisEmmott5 | SeatCreak |
| [BookFallingFromShelf.wav](https://freesound.org/people/nicholasdaryl/sounds/563457/) · nicholasdaryl | HouseFall |
| [cat meow](https://freesound.org/people/tuberatanka/sounds/110011/) · tuberatanka | CatCall |
| [Cat purring calm close recording](https://freesound.org/people/%C3%91ado/sounds/843098/) · Ñado | CatPurr |
| [Fan, setting 2](https://freesound.org/people/giddster/sounds/437341/) · giddster | FanLoop |
| [Electric Fan 02](https://freesound.org/people/unfa/sounds/170869/) · unfa | FanLoop |

## Обработка

Шаги собраны из двух разных контактов босых ног с деревянным полом. К каждому добавлены резонанс досок, шорох хлопковой одежды и короткий низкочастотный хвост далёкого грома. В HouseRumble высокие частоты убраны для передачи вибрации пола. В DoorOpen сохранены защёлка и скрип петель. В HouseFall удар книги совмещён с откликом пола.

Петля CatPurr длится 8,43 с и охватывает три дыхательных цикла домашнего кота. В 12-секундной FanLoop совмещены поток воздуха и шум мотора. Концы совмещены внутри записи с перекрёстным затуханием равной мощности. На границе повтора остаются соседние отсчёты исходной дорожки. Флаг повтора при импорте нужен только CatPurr и FanLoop.

## Повторное сведение

Нужны Python 3.10 или новее, NumPy и ffmpeg в PATH. В PowerShell из корня проекта выполните

~~~powershell
python Tools/MixHouse.py "$env:TEMP\TinyDisaster-Freesound" --fetch
~~~

[MixHouse.py](https://github.com/ivchenkoilya/TinyDisaster/blob/main/Tools/MixHouse.py) получает доступные на Freesound версии HQ MP3 по идентификаторам, сверяет SHA-256 каждой записи и пересоздаёт десять WAV в Art/Audio. При наличии локальной копии исходников с именами вида 342543.mp3 укажите папку с ними и опустите --fetch. Если Freesound заменит файл, сначала сверьте автора, лицензию и точки нарезки. Оригинальные MP3 остаются в локальном кэше.
