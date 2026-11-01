# Validation record: Robot V2 safe motor control

Date: 2026-11-01. Scope of this run: T001 environment/path/baseline-build audit and its
prerequisite T000 baseline record. No feature source implementation, flashing, motor run,
physical measurement, dependency installation, or commit was performed.

## Task evidence and status

| Task | Result | Evidence boundary |
|------|--------|-------------------|
| T000 | COMPLETE: existing baseline recorded below | Code/history inspection plus explicitly attributed prior user reports; no new physical acceptance |
| T001 | COMPLETE: roots, tool versions/dialect, ignore rules and baseline build verified | Isolated Debug rebuild exited0; no firmware source/config changes |
| T002 | COMPLETE: wiring documentation reconciled | Static code/ioc and contract cross-check only; no physical tests |
| T003 | COMPLETE: Git-root README corrected | Documentation and local-link checks only; no new physical acceptance |
| T004 | COMPLETE: minimal native C11 CMake/CTest harness | MSVC build succeeds; harness smoke1/1 passes; no firmware behavior tested |
| T005–T049 | OPEN | No completion inferred from previous work or this compilation |

Requirements quality gate: requirements.md16/16 checked, no unchecked custom checklist found.
Read-only gate; checklist files were not edited by this implementation run. Existing statements
in older review notes about50 open tasks describe the earlier planning snapshot, not current
implementation progress. Current task checkbox state is authoritative.

## Roots, branch and existing work

- Git root: C:/RaspberryPI/Robot_v2.
- STM32 and Spec Kit working root: C:/RaspberryPI/Robot_v2/Robot_v2.
- Feature: Robot_v2/specs/001-safe-motor-control relative to Git root.
- Branch: 001-safe-motor-control.
- HEAD unchanged: 48149a8efa2cc626ddb18dd0dcf951cc5d936f5d.
- .specify/feature.json retains project-local `specs/001-safe-motor-control`; prerequisite
  script resolves it to the real absolute feature directory. No directory was moved.
- Existing working-tree constitution modification and untracked specs predate this run and
  were preserved. No git staging, commit, switch, reset or merge was performed.
- Sources belong in Robot_v2/Core/, not Git-root Core/. Future host tests/tools belong in
  Robot_v2/Tests/ and Robot_v2/Tools/; those implementations were not created in this run.

Verified history (read-only `git show --no-patch`):

- 4958b8589dc94200ed1c2fb9e76d95f6ecd20e33 — Configure motor PWM and TIM4 encoder with TIM6 HAL timebase.
- f8b2e5ff54652ab45921d1bab85caf5ca778873a — Add left motor TIM1 PWM control and optional startup test.

## T000: baseline to preserve

| Item | Repository evidence | Prior physical evidence / limits |
|------|---------------------|----------------------------------|
| Right motor | TIM3 CH3 PB0 / CH4 PB1; enable PD0/PD1 in main.h/ioc/main.c | User reports tested rotation. Not independently repeated here. |
| Left motor | TIM1 CH1 PE9 / CH2 PE11; enable PD2/PD3 | User reports tested rotation. Not a completed new BRAKE/direction-transition test. |
| PWM | TIM1 168MHz/(167+1)/(99+1); TIM3 84MHz/(83+1)/(99+1), both10kHz | Calculated configuration; no new scope trace. |
| Right encoder | TIM4 PB6/PB7,16-bit; main.c applies `delta=-delta` | User reports manual verification and approximately1320 counts per output-shaft revolution. |
| Left encoder | Planned TIM2 PA15/PB3; no current TIM2 init | Connection/function unconfirmed; no inherited1320 calibration. |
| HAL time base | TIM6 ioc selection and HAL_IncTick callback | No new timing measurement. |
| Normal test setting | `#define LEFT_MOTOR_TEST 0` at main.c:40 | Remains0, not edited. |
| Stop functions | Motor_Stop/LeftMotor_Stop lower enable lines, clear compare | Existing DISABLED behavior, not implemented persistent BRAKE. |
| Error_Handler | GPIOD clock guard and reset of PD0..PD3 | Partial existing protection, not completed CPU-fault/watchdog/latency validation. |
| UART | Blocking HAL_UART_Transmit, status task delay500 ticks | No command protocol/CRC/session/ticket implementation. |
| Supply | Cannot be measured from source | Actual motor supply voltage still unconfirmed; do not assert12V. |

Confirmed directions/scales are retained as user-reported baseline only. No new physical
wheel-side/polarity result is invented; future adapter calibration must preserve sides and
verify actual sign rather than assume cable orientation from a function name.

## T001: environment and exact tools

Discovery: Get-Command, uninstall registry, bounded installation-directory inspection,
existing .cproject and Debug makefiles; no downloads or system PATH changes.

| Tool | Actually observed result |
|------|--------------------------|
| Git | 2.53.0.windows.1 |
| PATH Arm GCC | C:/ProgramData/chocolatey/bin/arm-none-eabi-gcc.exe; GNU Arm Embedded10.2.1, target arm-none-eabi |
| STM32CubeIDE | Registry entry2.0.0; installation C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE with stm32cubeide.exe/stm32cubeidec.exe/headless-build.bat present; GUI not launched |
| Selected baseline compiler | GNU Tools for STM3213.3.rel1.20250523-0900; GCC13.3.1 20240614 |
| Selected bundled make | GNU Make4.4.1_st_20260330-0700 |
| Bundled CMake / CTest | Both4.3.1; verified with --version, not host-test execution |
| Python | C:/Python314/python.exe, Python3.14.0 |
| pyserial | `importlib.util.find_spec('serial')` returnedNone; not installed or added here |
| Host native C compiler | gcc/clang not found on current PATH; host harness compiler still needs selection; Arm cross compiler is not a native Windows test compiler |
| make/cmake/ctest/CubeIDE on PATH | Not on PATH, but bundled executables were found by absolute path; not reported as absent installations |

Compiler used:
`C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.rel1.win32_1.0.100.202509120712/tools/bin/arm-none-eabi-gcc.exe`

Make used:
`C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.make.win32_2.2.200.202604021615/tools/bin/make.exe`

CMake/CTest verified from:
`C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cmake.win32_1.1.200.202605190741/tools/bin/`

### Dialect and build configuration

Debug/Core/Src/subdir.mk actually specifies `-std=gnu11`, `-mcpu=cortex-m4`,
`-mfpu=fpv4-sp-d16`, `-mfloat-abi=hard`, `-O0`, `-g3`, `-Wall`,
`-ffunction-sections`, `-fdata-sections`, `-fstack-usage`, `-fcyclomatic-complexity`.
The generated makefile identifies GNU Tools for STM3213.3.rel1; selected bundled GCC13.3.1
matches that family. The PATH GCC10.2.1 differs and was not substituted into the build.
No compiler option/dialect/global environment variable was changed persistently.

### Ignore verification

The existing Git-root .gitignore covers Debug/Release, elf/map/list/bin/hex/o/d and Eclipse
metadata, but not the isolated validation build or future test/Python caches. Added a scoped
Robot_v2/.gitignore (inside the writable STM32 project) for `.baseline-debug-t001-*/`,
Tests/build/, build/, __pycache__/, Python caches/.venv, auxiliary compiler su/cyclo and tmp/swp.
No Git-root ignore edit was needed. `git -C C:/RaspberryPI/Robot_v2 check-ignore` confirmed:

- Robot_v2/.baseline-debug-t001-20261101/build.log
- Robot_v2/Tests/build/test.exe
- Robot_v2/Tools/__pycache__/motor_bench.pyc

No Docker/Node/ESLint/Prettier/Terraform/Helm setup is present in the STM32 project; no unrelated
ignore/configuration files were created. Git emitted a warning reading the user's global
ignore file; project/root ignore rules and repository operations still worked.

## Baseline build (compile/link only)

Copied only the existing Debug `makefile`, *.mk and objects.list tree into a fresh sibling
build directory within the STM32 project. Relative ../Core/Drivers/etc references resolve to
the unchanged actual sources. Original Debug files and source configuration were not edited.
Only this PowerShell process's PATH was prepended with the selected compiler/make directories.

Invocation after that local setup:

```powershell
& $makeExecutable -C 'C:/RaspberryPI/Robot_v2/Robot_v2/.baseline-debug-t001-20261101' -B -j2 all
```

Result: exit0, full forced rebuild and link,0 compiler warnings and0 error/undefined-reference
matches in the captured build log. `arm-none-eabi-size` output:

```text
text=57180  data=128  bss=23248  dec=80556  hex=13aac
```

These are baseline toolchain size results, not a verified future RTOS stack/heap margin or
feature resource budget. No target image was flashed or executed.

Local ignored evidence:

- [Build log](../../.baseline-debug-t001-20261101/build.log)
- ELF: Robot_v2/.baseline-debug-t001-20261101/Robot_v2.elf.
- ELF SHA256: 9276BF3EC1E05F8A1183E85B5B5C1B2C58AB9F364325CC9895E19E7CC772F2C0.

## Preservation verification

Aggregate SHA256 over Core/, Drivers/, Middlewares/, USB_HOST/, Robot_v2.ioc and .cproject
before/after this run:
`EE7560F1F11137C3E779B990F3419E4F3F1CD21FF1FAF17C6605B2361ED9AA26`.
Final hash comparison passed: all protected source/configuration bytes are unchanged. Git source/config diff is empty;
LEFT_MOTOR_TEST remains0. No MCU peripheral/flash connection was attempted.

## Feature acceptance still pending

| Requirements / outcomes | Status |
|-------------------------|--------|
| FR-001..FR-014 / SC-001..SC-008 | Not accepted; only current source baseline compiled, no new feature implemented |
| FR-015 / SC-009, all PD0-PD3 Low<=200ms after lost healthy progress | Not implemented/tested; IWDG32/79 remains a candidate |
| FR-016 / SC-010, actual PWM/EN skew<=1ms | Not implemented/measured; no mechanical simultaneity claimed |
| Left encoder / supply / reset pull-downs / module thermal envelope | Still unconfirmed physically |
| Host tests | Minimal harness smoke1/1 passes in T004; motor/encoder/protocol scenario suites remain unimplemented. pyserial still pending. |
| Flash/motor/physical tests | Not run |

T001 ends after this environment audit and baseline result. T002 and subsequent tasks are not
part of the requested task scope. T000 is completed only as its documentary prerequisite.


## T002: wiring documentation correction

Updated Robot_v2/BTS7960_WIRING.md, compared with main.h, main.c, Robot_v2.ioc and
contracts/hardware.md. Corrected both motor PWM/enable sides and four separate EN signals;
removed the old auto-start narrative and distinguished real 10kHz PWM from old digital-only
wording. Normal LEFT_MOTOR_TEST remains0; TIM6 remains the HAL time base.

Right TIM4 PB6/PB7 and ~1320 counts/output revolution are marked as maintainer-reported
checked baseline. Left TIM2 PA15/PB3 is explicitly planned, not implemented/connected/verified;
SWD PA13/PA14 must remain while JTAG/SWO use of PA15/PB3 is removed for the future encoder.
No encoder power voltage, module buffer compatibility or motor supply voltage is invented.

Existing Stop=DISABLED is distinguished from future persistent BRAKE. Documented reset EN
pull-downs, independent motor-power removal, current/thermal checks and the limits of dynamic
braking. Kept approved200ms all-EN disable/1ms physical skew as requirements awaiting tests;
IWDG32/79 remains a candidate. The historical Git-root README is left to T003.

Verification: expected motor mapping matched main.h/ioc; 10kHz arithmetic matched timer
prescaler/period configuration; local document links resolve. The hardware contract's stale
wiring status was updated to reflect T002 without claiming new physical acceptance. No code,
ioc, build setting, checklist marker or board connection was changed. No rebuild was needed
for this documentation-only task. Protected firmware hash is checked against the T001 record.

## T003: Git-root README correction

Updated C:/RaspberryPI/Robot_v2/README.md, not a substitute README inside the STM32 project.
The file is outside the writable workspace; it was written with the approved scoped Copy-Item
operation after preparing and checking a local draft. Draft and resulting README SHA256 matched:
ADD23DB222A6A9B56EB252532E549D9E38611978BA5D0736F3C5DDCD49B95B6B.

Current description now covers the STM32/Pi split, actual two-IBT-2 motor maps, user-reported
rotation and right encoder ~1320, planned/unverified left TIM2 PA15/PB3, unknown motor supply,
TIM6 and LEFT_MOTOR_TEST=0. Existing DISABLED and planned BRAKE/watchdog/protocol are explicitly
distinct. Baseline compilation uses the verified CubeIDE toolchain and is not called a flash
or a hardware acceptance test.

Retained historical context in a dedicated section: previous L298N pins/EN-jumpers/auto-run,
old PB4/JTAG issue, duplicate MOTOR_GPIO_Port issue and the earlier power-bank/reset report.
Old current/threshold/resistor assumptions are not presented as measured current hardware.
All README local Markdown links resolve relative to Git root, including wiring, review,
validation, spec/plan/tasks, constitution and quickstart. No new wiring/physics is inferred.

Updated stale README status references in the hardware contract, wiring guide, plan and review;
prior baseline/T002 entries remain historical records of their execution time. Only T003 was
newly checked complete. No rebuild/test suite needed for documentation; no firmware/config,
checklist marker, board operation or commit was changed by this task. Protected source hash
is verified against the existing baseline before reporting completion.

## T004: minimal host-only C11 harness

Created exactly five source/document files under Robot_v2/Tests/:
CMakeLists.txt, README.md, test_harness_smoke.c, support/fake_robot_hw.h and
support/fake_robot_hw.c. No production interfaces, HAL/RTOS mocks, encoder algorithms,
control/protocol implementation, new dependencies or dependency downloads were added.

FakeRobotHw contains explicit time, EN bits, encoder counters and pending/applied PWM state.
Three helpers reset state, advance unsigned fake time and commit pending PWM values. The fake
is not a cycle-accurate hardware simulation and cannot establish physical pin timing/health.
One smoke executable verifies usable test scaffolding, time rollover and independent stored
state. Its CHECK macro remains active in release builds; no assert/NDEBUG dependence.
CMake requires native C11 with extensions off and treats warnings as errors (/W4 /WX on MSVC,
-Wall -Wextra -Wpedantic -Werror otherwise). Cross-compiling is rejected intentionally.

Installed native compiler was found outside PATH through vswhere:
Visual Studio Build Tools2022, MSVC19.44.35221.0; tool directory
C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC/14.44.35207/bin/Hostx64/x64/.
No compiler was installed. CMake/CTest4.3.1 came from the already installed CubeIDE bundle:
C:/STM/CubeIDE/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cmake.win32_1.1.200.202605190741/tools/bin/.
CMake selected Windows SDK10.0.26100.0 and MSBuild17.14.23.

Actual commands from Git root C:/RaspberryPI/Robot_v2 (absolute bundled executables substituted
for cmake/ctest; PATH was not changed globally):

```powershell
cmake -S Robot_v2/Tests -B Robot_v2/Tests/build -G "Visual Studio 17 2022" -A x64
cmake --build Robot_v2/Tests/build --config Debug
ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure
```

All three commands exited0; CTest1/1 passed. Evidence remains locally in ignored
Robot_v2/Tests/build/Testing/Temporary/LastTest.log. Git check-ignore confirmed build cache and
host exe are ignored. No firmware rebuild was needed for this independent harness.
.cproject Debug and Release sourceEntries contain only USB_HOST, Core, Middlewares and Drivers;
Tests/ is not part of the firmware build, so no CubeIDE project modification was necessary.
Source/configuration aggregate hash is checked against the unchanged baseline before reporting.

Only T004 was newly completed; host encoder/motor/protocol tests and all physical acceptance
remain open. requirements checklist remained read-only16/16. No board/flash/motor operation,
commit, ROOT README edit or system installation was performed.
