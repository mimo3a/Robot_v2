# Build and debug the firmware

CubeMX sets up the pins and peripherals. You write, build and debug the code in VS Code.
GitHub Actions uses the same CMake build. CubeIDE is not needed.

## Install

1. **STM32CubeMX 6.16.0** (not STM32CubeMX2, that is another program).
2. **VS Code** with the extension **STM32Cube for Visual Studio Code**
   (`stmicroelectronics.stm32-vscode-extension`). It installs GCC 13.3, CMake, Ninja
   and the debugger in `%LOCALAPPDATA%\stm32cube\bundles`.
3. For the tests on the PC: Visual Studio 2022 Build Tools (C++) and Python 3.

In VS Code open the folder `Robot_v2\Robot_v2`, not the Git root. Otherwise `F5` does not find its settings.

## Build

In VS Code: `Ctrl+Shift+B`. In PowerShell, from the folder `Robot_v2\Robot_v2`:

```powershell
./build.ps1
```

Another image: `./build.ps1 -Preset G0`. The script never flashes the board.

| Preset | What it is | Where the result is |
|---|---|---|
| `Debug` | normal firmware for the board, no test code | `build/Debug/` |
| `Release` | normal firmware with other optimization. **Do not use it on the board yet**: its timing is not measured | `build/Release/` |
| `G0` | timing checks with a logic analyzer | `build/G0/` |
| `FaultInject` | fault checks | `build/FaultInject/` |
| `Measure` | time and memory measurement on the board (T043, T046), see [LOAD_MEASURE.md](Tests/target/LOAD_MEASURE.md) | `build/Measure/` |

Each folder has `Robot_v2.elf`, `Robot_v2.bin`, `Robot_v2.hex` and `Robot_v2.map`.

Do not build with just any `arm-none-eabi-gcc` from `PATH`: it may be an old GCC 10.
`build.ps1` picks GCC 13.3 for you.

## Flash and debug

> **First disconnect the motor power by hand.** `F5` writes the firmware to the board.
> At a breakpoint the processor stands still, but the PWM timers may keep running. The watchdog
> also stops then (`deviceStopWDGOnHalt`), so it will not switch the motors off.

1. Connect the ST-LINK over USB.
2. Press `F5`. The configuration `F407: flash and debug` builds Debug, flashes it and
   stops in `main`.
3. For a test image choose `G0 test firmware`, `fault injection firmware` or
   `load measurement firmware` in the list. Flash the normal firmware again after the test.

If something does not work:

- HAL has red underlines: build the project, then run **Developer: Reload Window**.
- `No bundle project could be found`: the files `.settings/bundles.store.json` and
  `.settings/bundles-lock.store.json` are missing. They list the ST tools for debugging. They belong
  in Git, so restore them from there.
- `Target disconnected (errno 10061)`: check that the ST-LINK is connected, then press `F5` again.

## A new .c file

Add it to the list `ROBOT_SOURCES` in `CMakeLists.txt`. CMake does not search for files itself.

## Changes in CubeMX

1. Open `Robot_v2.ioc`. Do not update the project or the library.
2. Toolchain / IDE stays **CMake**.
3. Press **Generate Code**, then look at `git diff` and build the project.

`cmake/stm32cubemx/` belongs to CubeMX. Do not change it by hand. Our part is at the end of
`CMakeLists.txt` and in `CMakePresets.json`. Check after each generation that it is still there.

The old files `Core/Startup/startup_stm32f407vgtx.s`, `STM32F407VGTX_*.ld`, `.project` and `.cproject`
are left over from CubeIDE. CMake does not use them.

## Check all four images

```powershell
python -I Tests/target/build_g0_pair_probe.py --profile all
```

The script builds the normal image and the three test images (G0, fault injection, load measurement) from
zero. It checks that there are no warnings and that no test code is in the normal image. It writes the
file hashes to `Tests/build/g0-pair-probe/<profile>/manifest.json`.

## Tests on the PC and CI

Commands for the tests: [Tests/README.md](Tests/README.md).

For every pull request GitHub Actions (`.github/workflows/ci.yml` in the Git root) builds
Debug, G0, FaultInject and Measure and runs the C and Python tests. The check `ci` shows the overall result.
CI does not flash the board and does not replace checks on the hardware.
