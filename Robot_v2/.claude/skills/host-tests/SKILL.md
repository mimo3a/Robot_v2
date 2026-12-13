---
name: host-tests
description: Build and run the Robot V2 host unit tests (CMake/CTest with MSVC, no board needed) and report which tests pass or fail. Use when the user asks to run, check or verify the host tests, or after changing robot_control, robot_hardware, robot_encoder or Tests/.
argument-hint: "Optional CTest label or name filter, e.g. -L hw_brake or -R control_"
user-invocable: true
---

# Host tests for Robot V2

These tests run the real C modules on the PC. A fake hardware layer replaces the STM32 registers.
No board, debugger or motor power is used.

## Tools

CMake and CTest are not on PATH. Use the copies bundled with STM32CubeIDE:

```
C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cmake.win32_1.1.200.202605190741/tools/bin/cmake.exe
C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cmake.win32_1.1.200.202605190741/tools/bin/ctest.exe
```

If that folder is missing (for example after a CubeIDE update), search
`C:/STM/CubeIDE` for `cmake.exe` and tell the user the new path.
The C compiler is MSVC from Visual Studio 2022 Build Tools.

## Steps

Run all commands from the Git root `C:\RaspberryPI\Robot_v2` in PowerShell.

1. Configure:
   `& $cmake -S Robot_v2/Tests -B Robot_v2/Tests/build -G "Visual Studio 17 2022" -A x64`
   If CMake complains that the existing cache used a different generator or platform,
   do not delete the folder on your own. Tell the user and ask first.
2. Build:
   `& $cmake --build Robot_v2/Tests/build --config Debug`
   Show only lines with `error` or `warning` (ignore MSB8029). A build error stops here: report it.
3. Run:
   `& $ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure`
   If the user gave a filter in the arguments (for example `-L hw_brake` or `-R control_`), add it.

## Report

- Total passed / failed, and the numbers per label (encoder, hw_brake, control_stop, g0_probe, ...).
- For each failed test: its name and the first line of its output.
- Expected failures: tests that print "capability missing: intentional RED" are placeholders for
  features not written yet (MOVE, link, priorities). Count them separately and say they are expected.
  Any other failure is a real problem.
- Compare with the last count recorded in `Robot_v2/specs/001-safe-motor-control/validation.md`
  and say if the number of tests or passes changed.

Do not edit source code, tests or validation.md as part of this skill. Only build, run and report.
Write the report in the user's language, in simple words.
