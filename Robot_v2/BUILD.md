# Сборка и отладка прошивки

CubeMX настраивает выводы и периферию. Код пишется, собирается и отлаживается в VS Code.
Та же сборка CMake работает в GitHub Actions. CubeIDE не нужен.

## Установка

1. **STM32CubeMX 6.16.0** (не STM32CubeMX2: это другая программа).
2. **VS Code** и расширение **STM32Cube for Visual Studio Code**
   (`stmicroelectronics.stm32-vscode-extension`). Оно ставит GCC 13.3, CMake, Ninja
   и отладчик в `%LOCALAPPDATA%\stm32cube\bundles`.
3. Для тестов на компьютере: Visual Studio 2022 Build Tools (C++) и Python 3.

В VS Code открывайте папку `Robot_v2\Robot_v2`, а не корень git. Иначе `F5` не видит настройки.

## Сборка

В VS Code: `Ctrl+Shift+B`. В PowerShell из папки `Robot_v2\Robot_v2`:

```powershell
./build.ps1
```

Другая прошивка: `./build.ps1 -Preset G0`. Скрипт никогда не прошивает плату.

| Preset | Что это | Где результат |
|---|---|---|
| `Debug` | обычная прошивка для платы, без тестового кода | `build/Debug/` |
| `Release` | обычная прошивка с другой оптимизацией. **На плате пока не использовать**: время работы не измерено | `build/Release/` |
| `G0` | проверка времени логическим анализатором | `build/G0/` |
| `FaultInject` | проверка аварий | `build/FaultInject/` |
| `Measure` | замер времени и памяти на плате (T043), см. [LOAD_MEASURE.md](Tests/target/LOAD_MEASURE.md) | `build/Measure/` |

В каждой папке: `Robot_v2.elf`, `Robot_v2.bin`, `Robot_v2.hex`, `Robot_v2.map`.

Не собирайте первым попавшимся `arm-none-eabi-gcc` из `PATH`: там может быть старый GCC 10.
`build.ps1` сам выбирает GCC 13.3.

## Прошивка и отладка

> **Сначала физически отключите моторное питание.** `F5` записывает прошивку в плату.
> На точке останова процессор стоит, но таймеры ШИМ могут работать дальше. Сторожевой таймер
> в это время тоже остановлен (`deviceStopWDGOnHalt`), поэтому он не выключит моторы.

1. Подключите ST-LINK по USB.
2. Нажмите `F5`. Конфигурация `F407: flash and debug` собирает Debug, прошивает и
   останавливается в `main`.
3. Для тестовых прошивок выберите в списке `G0 test firmware` или `fault injection firmware`.
   После теста снова прошейте обычную.

Если что-то не работает:

- HAL подчёркнут красным: соберите проект, затем **Developer: Reload Window**.
- Ошибка `No bundle project could be found`: нет файлов `.settings/bundles.store.json` и
  `.settings/bundles-lock.store.json`. В них список инструментов ST для отладки. Они должны
  быть в git, верните их оттуда.

## Новый файл .c

Добавьте его в список `ROBOT_SOURCES` в `CMakeLists.txt`. CMake не ищет файлы сам.

## Изменения в CubeMX

1. Откройте `Robot_v2.ioc`. Обновлять проект или библиотеку не нужно.
2. Toolchain / IDE остаётся **CMake**.
3. **Generate Code**, затем посмотрите `git diff` и соберите проект.

`cmake/stm32cubemx/` принадлежит CubeMX, вручную не менять. Наша часть находится в конце
`CMakeLists.txt` и в `CMakePresets.json`. После генерации проверьте, что она на месте.

Старые `Core/Startup/startup_stm32f407vgtx.s`, `STM32F407VGTX_*.ld`, `.project`, `.cproject`
остались от CubeIDE. CMake их не использует.

## Проверка трёх прошивок

```powershell
python -I Tests/target/build_g0_pair_probe.py --profile all
```

Скрипт собирает с нуля обычную прошивку и три тестовые: G0, аварийную и для замеров. Он проверяет, что нет предупреждений
и что тестовый код не попал в обычную прошивку, и записывает хеши в
`Tests/build/g0-pair-probe/<профиль>/manifest.json`.

## Тесты на компьютере и CI

Команды для тестов: [Tests/README.md](Tests/README.md).

GitHub Actions (`.github/workflows/ci.yml` в корне git) на каждый pull request собирает
Debug, G0, FaultInject и Measure и запускает тесты C и Python. Общий результат: проверка `ci`.
CI не прошивает плату и не заменяет проверки на железе.
