# Alpine Racing

Один круг на время за рулём заднеприводного купе Serein. Granite Pass — кольцо длиной 1,69 км. После финиша игра обновляет таблицу пяти лучших результатов этой трассы.

## Сборка

Нужны CMake 3.16+, компилятор с поддержкой C++20 и доступ к GitHub при первой конфигурации. CMake скачивает зафиксированный архив raylib 5.5 и проверяет его SHA-256.

**macOS.** Установите Xcode Command Line Tools (`xcode-select --install`) и CMake.

```sh
cmake -B build && cmake --build build --parallel
./build/alpine
```

**Linux.** Для Debian и Ubuntu установите системные заголовки X11 и OpenGL, затем соберите проект.

```sh
sudo apt install build-essential cmake libgl1-mesa-dev libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev
cmake -B build && cmake --build build --parallel
./build/alpine
```

**Windows.** Откройте Developer PowerShell for Visual Studio 2022 с установленным набором **Desktop development with C++** и CMake.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
.\build\Release\alpine.exe
```

При наличии CMake 3.20+ и Ninja используйте один пресет на всех трёх ОС.

```sh
cmake --preset release && cmake --build --preset release
```

Пресет кладёт программу в `build/release` (`alpine.exe` на Windows). При переносе программы сохраните каталог `assets` рядом с ней. Флаг `--mute` запускает игру без звука.

## Управление

| Действие | Клавиатура | Геймпад |
| --- | --- | --- |
| Газ / тормоз | W / S или ↑ / ↓ | Правый / левый триггер |
| Руль | A / D или ← / → | Левый стик |
| Ручник | Space | A |
| Передача вверх / вниз | 1 / 2 | X / Y |
| Выбрать автомат / ручной режим | M | X или Y включает ручной режим |
| Переключить камеру | C | B |
| Пауза / продолжить | P | Start |
| Меню | Стрелки, Enter | Крестовина, A |
| Закрыть игру | Esc | Quit в меню |

Начните с торможения до поворота и коротких нажатий руля. Если пропустили контрольный створ, вернитесь к нему или выберите **Restart** в меню паузы. Записи хранятся в `~/.alpine-racing` на macOS и Linux и в `%APPDATA%\Alpine Racing` на Windows.

## Новая трасса

Создайте файл с новым именем и расширением `.track` в `assets/tracks`, затем запустите обычную сборку для копирования ресурсов. Если игра уже собрана, можно положить файл прямо в `assets/tracks` рядом с исполняемым файлом. Трасса появится в меню и будет доступна по ← / →.

```text
name = Riverside
width = 13
start = 0
grass_grip = 0.43
grass_resistance = 0.12

[points]
0 0
0 125 0 15
-90 130 2 14 asphalt
-140 55 2
-100 -75 0 14 grass
0 -65
```

Координаты в метрах. Строка точки имеет порядок `x z [y [width]] [asphalt|grass]`. Высота по умолчанию равна нулю, ширина берётся из заголовка, покрытие по умолчанию асфальтовое. Покрытие применяется от текущей точки до следующей. Старт — индекс контрольной точки с нуля. Последняя точка соединяется с первой автоматически. Для устойчивой работы избегайте самопересечений и очень близких соседних точек. Параметры Serein и кривая момента находятся в `assets/cars/serein.car`.

## Проверка

```sh
./build/alpine --smoke
```

Этот режим открывает обычное окно, проводит ускоренный заезд дискретными командами управления, проверяет все створы и повторное чтение временной таблицы рекордов. Для пресета путь — `build/release/alpine`. На Linux без рабочего стола можно использовать `xvfb-run -a ./build/alpine --smoke`.
