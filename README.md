# VST — шаблон DPF + NanoVG

Репозиторий для нескольких аудиоплагинов на C++17. Основная цель — Linux VST3.
`TemplateGain` — рабочий стереоэффект с gain от −60 до +12 дБ, плавным bypass,
индикаторами пиков и автоматизацией. Чтобы изменить уровень, тяните ручку вверх/вниз.

## Быстрый старт

Нужны Bash, Git, CMake ≥ 3.23, Ninja, компиляторы C/C++17, pkg-config,
заголовки X11 и OpenGL. На Manjaro/Arch при необходимости:

```bash
sudo pacman -S --needed git base-devel cmake ninja pkgconf libx11 libglvnd libxcursor libxext libxrandr alsa-lib
```

Для каждого проекта создавайте отдельный клон. Пример из родительского каталога шаблона `VST`:

```bash
git clone ./VST MyPlugins
cd MyPlugins
git submodule update --init --recursive
./scripts/test.sh release
```

Или сразу `git clone --recurse-submodules <URL> MyPlugins`. Для получения субмодулей
нужен доступ к GitHub. DPF зафиксирован в `external/DPF`, в него входят NanoVG,
шрифт и VST3-интерфейс travesty. Pugl — вложенный субмодуль DPF.
Отдельный Steinberg SDK не нужен. После инициализации сборка работает офлайн.
После смены ревизии в основном репозитории повторите `git submodule update --init --recursive`.

## Новый плагин

```bash
./scripts/new-plugin.sh MyEffect Me01
./scripts/build.sh debug MyEffect-vst3
./scripts/build.sh debug MyEffect-standalone
./build/linux-debug/bin/MyEffect
```

Генератор копирует `plugins/TemplateGain` в `plugins/MyEffect`, заменяет имя,
URI и четырёхсимвольный ID. Сохраните исходный шаблон для генерации следующих плагинов.
CMake подключает каждый `plugins/*/CMakeLists.txt` автоматически.

| Файл | Что менять |
| --- | --- |
| `plugins/MyEffect/DistrhoPluginInfo.h` | Название, автор, бренд, URI, лицензия, конфигурация входов/выходов и GUI |
| `plugins/MyEffect/Parameters.hpp` | Общие для DSP и UI индексы, диапазоны и значения по умолчанию |
| `plugins/MyEffect/Plugin.cpp` | Метаданные, версия, связь с DPF, обработка аудио |
| `plugins/MyEffect/UI.cpp` | Рисование NanoVG, мышь и передача параметров хосту |
| `plugins/MyEffect/CMakeLists.txt` | Цель сборки и дополнительные исходники |
| `shared/dsp/` | Независимые от DPF алгоритмы, например `StereoGain.hpp` |
| `shared/gui/` | Общие элементы GUI, например палитра `Theme.hpp` |
| `tests/` | Тесты DSP и загрузки Linux VST3 |

Имя каталога и CMake-цели должны совпадать. Для дополнительных файлов используйте
`target_sources(MyEffect-dsp PRIVATE Filter.cpp)` и `target_sources(MyEffect-ui PRIVATE Knob.cpp)`
после `add_audio_plugin(MyEffect)`. Не меняйте опубликованные ID и порядок параметров:
старые проекты DAW используют их для идентификации и автоматизации. Перед публикацией
замените демонстрационные данные в `DistrhoPluginInfo.h` своими.

## Сборка

```bash
./scripts/build.sh                                    # Release: все VST3 и тестовые программы
./scripts/build.sh debug                              # без оптимизации, с символами
./scripts/build.sh relwithdebinfo TemplateGain-vst3    # оптимизация с символами
./scripts/build.sh debug TemplateGain-standalone       # приложение без DAW (цель DPF jack)
./scripts/build.sh debug clean                         # очистить результаты Debug через Ninja
./scripts/test.sh                                      # сборка и CTest (по умолчанию Debug)
./scripts/install.sh TemplateGain                      # Release в ~/.vst3
./scripts/install.sh TemplateGain "$PWD/dist/linux"    # либо в указанный каталог
```

Скрипты используют `CMakePresets.json`. Напрямую: `cmake --preset linux-debug`,
затем `cmake --build --preset linux-debug --target TemplateGain-vst3`.
Чтобы ограничить параллелизм, задайте `CMAKE_BUILD_PARALLEL_LEVEL=4`.
Для clangd/IDE используйте `build/linux-debug/compile_commands.json`.

Готовый бандл: `build/linux-release/bin/TemplateGain.vst3/`. Переносите каталог
целиком. Установка обновляет одноимённый плагин в выбранном каталоге.
В REAPER проверьте путь к VST3 и запустите повторное сканирование.

`test.sh` проверяет обработку стерео, переход в bypass и загрузку каждого VST3
через `dlopen` с чтением класса аудиоплагина. Для быстрой проверки окна без звукового
сервера после сборки Debug standalone запустите `./build/linux-debug/bin/TemplateGain selftest`
(на машине без дисплея — через `xvfb-run -a`). Для обычного запуска standalone
нужен доступ к аудиоустройству через JACK или один из доступных DPF бэкендов.
Перед выпуском проверьте звук, GUI, сохранение проекта и автоматизацию в DAW.

## Кросс-компиляция для Windows x86_64

Профиль `windows-release` использует `cmake/toolchains/mingw64.cmake` и отдельный
каталог `build/windows-release`. На Manjaro установите `mingw-w64-gcc` и запустите:

```bash
./scripts/build.sh windows-release TemplateGain-vst3
```

Перенесите весь каталог `build/windows-release/bin/TemplateGain.vst3/` в
`C:\Program Files\Common Files\VST3\`. Сборка TemplateGain проверена с MinGW-w64 GCC 16.2.
Загрузку и работу плагина в Windows DAW нужно проверить отдельно.
