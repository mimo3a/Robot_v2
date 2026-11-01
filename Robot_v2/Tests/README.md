# Minimal host harness

Run from Git root `C:/RaspberryPI/Robot_v2` with a native C11 compiler and CMake/CTest:

```powershell
cmake -S Robot_v2/Tests -B Robot_v2/Tests/build
cmake --build Robot_v2/Tests/build --config Debug
ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure
```

On Windows with Visual Studio Build Tools 2022, add
`-G "Visual Studio 17 2022" -A x64` to the configure command.
If CMake/CTest are not on PATH, invoke their installed executables by absolute path.

The only test checks the test harness: fake time rollover, GPIO state and explicit PWM commit.
It does not test motor control, encoder arithmetic, safety deadlines or actual hardware.
There is no HAL/FreeRTOS dependency. Fake fields can be set directly by future scenario tests;
the fake is not a production driver interface or a timing-accurate STM32 simulation.

Firmware compilation and flashing remain in STM32CubeIDE. These host commands never flash,
connect to the board or run motors. No new compiler/dependency is downloaded by this project.
