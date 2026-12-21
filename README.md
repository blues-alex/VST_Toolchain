# VST — шаблон DPF + NanoVG

Репозиторий для нескольких аудиоплагинов на C++17. Основная цель — Linux VST3.
`TemplateGain` — рабочий стереоэффект с gain от −60 до +12 дБ, плавным bypass,
индикаторами пиков и автоматизацией. Чтобы изменить уровень, тяните ручку вверх/вниз.

## Общие элементы управления и обработки

В начале каждого `Plugin::run()` создавайте `const dsp::ScopedNoDenormals guard;` из `shared/dsp/ScopedNoDenormals.hpp`. Это общее имя для `ScopedDenormalDisable` из DPF. На x86-64 в сборках GCC с SSE2 класс включает FTZ и DAZ на время обработки блока, затем восстанавливает исходный MXCSR хоста. Режим вычислений относится к текущему потоку, поэтому защита нужна при каждом вызове `run()`, включая обработку тишины. В `TemplateGain` она уже подключена.

`shared/dsp/Saturation.hpp` предоставляет `dsp::drive::Drive`: вызовите `set` при изменении настроек, `beginFrame` один раз на стереосэмпл и `parallel` (Wet или Mix) либо `insert` (сатуратор с балансом) для каждого канала. В режиме 2× передавайте линейный `direct` отдельно от `signal`. При смене частоты используйте `resumeFrom`, затем `set`.

`shared/dsp/DriveModels.hpp` задаёт 15 схем. `standardOrder` соответствует Circuit Drive Standard, `legacyOrder` сохраняет семейства первых шести значений пресетов Bass Puncher и SubKick. `shared/gui/DriveControls.hpp` рисует общий список Circuit и опциональный переключатель маршрута. `shared/gui/NumericUI.hpp` обрабатывает двойной клик по ручке (сброс к `initial`) и по значению (числовой ввод). Для ограничения шага и зависимостей между параметрами используется тот же метод `send`, что и при перетаскивании.

## Быстрый старт

Нужны Bash, GNU coreutils (`ln -srT`), Git, CMake ≥ 3.23, Ninja, компиляторы C/C++17, pkg-config,
заголовки X11 и OpenGL. На Manjaro/Arch при необходимости:

```bash
sudo pacman -S --needed git base-devel cmake ninja pkgconf libx11 libglvnd libxcursor libxext libxrandr alsa-lib
```

Одного клона шаблона достаточно для всех плагинов. В рабочем каталоге `VST`
используются три соседние папки:

```text
VST/
├── VST_Toolchain/           # этот репозиторий, DPF, скрипты и общие компоненты
│   └── plugins/
│       ├── TemplateGain/    # образец в Git шаблона
│       └── MyEffect -> ../../VST_Plugins/MyEffect
├── VST_Plugins/             # отдельный Git-репозиторий для каждого плагина
│   └── MyEffect/
└── VST_Binaryes/            # готовые релизы по плагинам и рабочие каталоги профилей
```

При первом развёртывании клонируйте шаблон в `VST_Toolchain`. Все команды
ниже выполняются из этой папки. Для существующего клона:

```bash
cd VST_Toolchain
git submodule update --init --recursive
./scripts/test.sh release
```

Для получения субмодулей
нужен доступ к GitHub. DPF зафиксирован в `external/DPF`, в него входят NanoVG,
шрифт и VST3-интерфейс travesty. Pugl — вложенный субмодуль DPF.
Отдельный Steinberg SDK не нужен. После инициализации сборка работает офлайн.
После смены ревизии в основном репозитории повторите `git submodule update --init --recursive`.

## Новый плагин

```bash
./scripts/new-plugin.sh MyEffect Me01
./scripts/build.sh debug MyEffect-vst3
./scripts/build.sh debug MyEffect-standalone
../VST_Binaryes/linux-debug/bin/MyEffect
```

Генератор копирует `plugins/TemplateGain` в `../VST_Plugins/MyEffect`, заменяет имя,
URI и четырёхсимвольный ID, инициализирует Git с веткой `main` без коммита и создаёт
относительную ссылку `plugins/MyEffect`. Git шаблона игнорирует все проекты и ссылки
в `plugins/`, кроме `TemplateGain`. Для работы с Git плагина переходите в его каталог
или используйте `git -C ../VST_Plugins/MyEffect status`.

## Подключение и отключение плагинов

Для существующего проекта выберите подходящую команду. По имени скрипт ищет
проект в `../VST_Plugins/`. Явный путь может быть абсолютным или относительным
к каталогу, из которого вы запускаете скрипт.

```bash
./scripts/link-plugin.sh MyEffect             # подключить по имени
./scripts/link-plugin.sh ~/Audio/OtherEffect  # подключить из другого каталога
./scripts/link-plugin.sh --all                # подключить все проекты из VST_Plugins
./scripts/unlink-plugin.sh MyEffect           # отключить по имени
```

`link-plugin.sh` создаёт относительную ссылку в `plugins/`. Проекту нужны
`CMakeLists.txt` и `DistrhoPluginInfo.h` с уникальным четырёхсимвольным ID.
Повторное подключение того же каталога безопасно. При конфликте имени, ID или
при наличии битой ссылки скрипт остановится. Удалить устаревшую ссылку можно
через `unlink-plugin.sh`: команда удаляет только ссылку, сохраняя исходники и Git.

При каждой сборке CMake подключает `plugins/*/CMakeLists.txt`. Отключённые проекты
останутся отключёнными до явного подключения. После клонирования шаблона
`link-plugin.sh --all` восстановит ссылки на все проекты в `VST_Plugins/`, включая
ранее отключённые. Проекты за пределами этого каталога подключайте по пути.

## Файлы проекта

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

## Передискретизация 2× в новых эффектах

Для следующих стереоэффектов используйте `shared/dsp/Oversampling2x.hpp`. После генерации из `TemplateGain` подключите модуль к DSP эффекта:

1. В конец списка параметров добавьте автоматизируемый переключатель `oversample_2x` (0/1, по умолчанию 0). В шапке интерфейса разместите кнопку **2×**.
2. Оберните обработчик в `dsp::Oversampling2x<Engine, Values, Peaks, oversample>`. `Engine(rate)` получает частоту своей ветки. `resumeFrom(source, values)` переносит состояние между частотами, пересчитывая длительности в сэмплах. `process(in, out, frames, values, direct = nullptr)` должен работать с совпадающими входными и выходными буферами. Если `direct` задан, запишите в него линейную составляющую Dry, а в `out` — остальное. Без Dry заполните `direct` нулями. Первые четыре позиции `Peaks` отведены под входные и выходные пики L/R.
3. После `add_audio_plugin(MyEffect)` вызовите `enable_oversampling_2x(MyEffect)`. Это подключает фиксированную задержку VST3 в 64 сэмпла для обоих режимов. Динамическая задержка DPF добавила бы скрытый параметр перед существующими ID. Адаптер генерируется в каталоге сборки без изменения субмодуля. При обновлении DPF проверьте совместимость `cmake/Oversampling2x.cmake`.
4. Для тестов используйте `tests/OversamplingChecks.hpp`. Примеры интеграции: Bass Puncher и SubKick. Для теста `*.pdc` нужен совмещённый контроллер DPF (`DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1`).

## Сборка

```bash
./scripts/build.sh                                    # Release: все VST3 и тестовые программы
./scripts/build.sh release-all MyEffect                # Linux VST3 + standalone и Windows x64 VST3
./scripts/build.sh release-all                         # те же форматы для всех, включая TemplateGain
./scripts/build.sh debug                              # без оптимизации, с символами
./scripts/build.sh relwithdebinfo TemplateGain-vst3    # оптимизация с символами
./scripts/build.sh debug TemplateGain-standalone       # приложение без DAW (цель DPF jack)
./scripts/build.sh debug clean                         # очистить результаты Debug через Ninja
./scripts/test.sh                                      # сборка и CTest (по умолчанию Debug)
./scripts/install.sh TemplateGain                      # Release в ~/.vst3
./scripts/install.sh TemplateGain "$PWD/dist/linux"    # либо в указанный каталог
```

`release-all` принимает одно или несколько имён подключённых плагинов через пробел.
Для кросс-компиляции нужен MinGW-w64. В каталоге каждого плагина `release-all`
разделяет файлы по платформам. Пример для x86-64:

```text
../VST_Binaryes/MyEffect/
├── Linux/
│   ├── MyEffect.vst3/Contents/x86_64-linux/MyEffect.so
│   └── MyEffect
└── Win/
    └── MyEffect.vst3
```

В Linux копируйте каталог `Linux/MyEffect.vst3/` целиком. Приложение `Linux/MyEffect`
можно запускать без DAW. Для Windows копируйте один файл `Win/MyEffect.vst3`.
Автоматической установки нет.

`release-all` выполняет чистую сборку во временном каталоге и удаляет его при выходе,
в том числе при ошибке компиляции. Готовые файлы обновляются после успешной сборки
обеих платформ. Скрипт удаляет прежний объединённый бандл и standalone из корня
каталога плагина, затем очищает рабочие каталоги `linux-release` и `windows-release`
этого проекта, сохраняя в `bin/` бинарники других плагинов. Каталоги Debug, RelWithDebInfo
и опубликованные релизы других плагинов сохраняются. Обычные команды `release` и
`windows-release` по-прежнему создают рабочие каталоги для инкрементальной сборки.

Пути к `VST_Plugins` и `VST_Binaryes` скрипты определяют по расположению
`VST_Toolchain`. Относительный путь установки в `install.sh` отсчитывается от
текущего каталога. Профили сборки заданы в `CMakePresets.json`. Напрямую: `cmake --preset linux-debug`,
затем `cmake --build --preset linux-debug --target TemplateGain-vst3`.
По умолчанию `build.sh` берёт число параллельных задач из `nproc` во всех режимах.
Чтобы задать лимит вручную: `CMAKE_BUILD_PARALLEL_LEVEL=4 ./scripts/build.sh release-all MyEffect`.
Для clangd/IDE используйте `../VST_Binaryes/linux-debug/compile_commands.json`.

Готовый бандл: `../VST_Binaryes/linux-release/bin/TemplateGain.vst3/`. Переносите каталог
целиком. Установка обновляет одноимённый плагин в выбранном каталоге.
В REAPER проверьте путь к VST3 и запустите повторное сканирование.

`test.sh` проверяет обработку стерео, переход в bypass и загрузку каждого VST3
через `dlopen` с чтением класса аудиоплагина. Для быстрой проверки окна без звукового
сервера после сборки Debug standalone запустите `../VST_Binaryes/linux-debug/bin/TemplateGain selftest`
(на машине без дисплея — через `xvfb-run -a`). Для обычного запуска standalone
нужен доступ к аудиоустройству через JACK или один из доступных DPF бэкендов.
Перед выпуском проверьте звук, GUI, сохранение проекта и автоматизацию в DAW.

## Кросс-компиляция для Windows x86_64

Профиль `windows-release` использует `cmake/toolchains/mingw64.cmake` и отдельный
каталог `../VST_Binaryes/windows-release`. На Manjaro установите `mingw-w64-gcc` и запустите:

```bash
./scripts/build.sh windows-release TemplateGain-vst3
```

Перенесите весь каталог `../VST_Binaryes/windows-release/bin/TemplateGain.vst3/` в
`C:\Program Files\Common Files\VST3\`. Сборка TemplateGain проверена с MinGW-w64 GCC 16.2.
Загрузку и работу плагина в Windows DAW нужно проверить отдельно.
