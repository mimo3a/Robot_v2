# Validation record: Robot V2 safe motor control

Record opened 2026-11-01 for T000/T001 and extended by the task-specific sections below.
Earlier sections describe their original execution boundary; later sections supersede
their historical open-status statements. Agent actions and user-reported observations
are attributed separately. Current task checkbox state is authoritative.

## Task evidence and status

| Task | Result | Evidence boundary |
|------|--------|-------------------|
| T000 | COMPLETE: existing baseline recorded below | Code/history inspection plus explicitly attributed prior user reports; no new physical acceptance |
| T001 | COMPLETE: roots, tool versions/dialect, ignore rules and baseline build verified | Isolated Debug rebuild exited0; no firmware source/config changes |
| T002 | COMPLETE: wiring documentation reconciled | Static code/ioc and contract cross-check only; no physical tests |
| T003 | COMPLETE: Git-root README corrected | Documentation and local-link checks only; no new physical acceptance |
| T004 | COMPLETE: minimal native C11 CMake/CTest harness | MSVC build succeeds; harness smoke1/1 passes; no firmware behavior tested |
| T005 | COMPLETE: encoder scenarios authored and compile-checked | RED stage:12 cases fail explicitly because the T007 implementation adapter is absent; no algorithm acceptance |
| T006 | COMPLETE: user-generated TIM2 configuration statically reviewed and target build confirmed | User-supplied CubeIDE build log:0 errors,0 warnings; no encoder operation or physical acceptance inferred |
| T007 | COMPLETE: portable per-instance encoder module and real test adapter | MSVC strict C11 build and14/14 CTest PASS; standalone Cortex-M4 GCC compile passed; no target integration/physical acceptance |
| T008 | COMPLETE: checked dual encoder start, periodic sampling and paired debugger snapshot | main.c ARM compile with -Wall -Werror passed;14/14 host tests pass; scheduling/wiring not measured |
| T009 | COMPLETE: host suite and full Debug rebuild of current generated sources |14/14 host PASS; firmware compile/link exit0 with no warning/error diagnostics; fresh CubeMX generation not performed |
| T010 | COMPLETE: user-confirmed manual checks without motor power | Left +1322/right -1320 per forward revolution; reverse directions and simultaneous independent counts confirmed; no maximum-rate or powered acceptance |
| T011–T049 | OPEN | No completion inferred from previous work or this compilation |

## T010: manual encoder evidence (complete by user confirmation)

The user invoked `T0010` (interpreted as T010) and supplied `left +1322 right -1320`.
In the ongoing one-full-wheel-forward-revolution procedure, this is recorded as:

| Wheel | Counter / pins | Reported raw delta per forward output-wheel revolution | Software polarity |
|-------|----------------|---------------------------------------------------------|-------------------|
| Left | TIM2 PA15/PB3,32-bit | +1322 | +1, consistent with reported forward count |
| Right | TIM4 PB6/PB7,16-bit | -1320 | -1, maps reported raw count to robot-forward positive |

Method: manual wheel rotation with debugger observation of encoderSnapshot.raw_left
and raw_right, as discussed with the user. One revolution per wheel is the context;
no repeated multi-revolution calibration, raw endpoints or uncertainty estimate was
provided. Treat1322 and1320 as separate approximate observations, not exact physical
constants. The earlier left +1320 report is refined by the latest +1322 observation.
Prior messages establish connection and counting of each encoder separately.

The user subsequently explicitly confirmed motor power physically removed, reverse
direction checks for both wheels, and independent counting during simultaneous rotation.
These procedure items are now recorded as user-confirmed, not agent-observed.

The user resolved the intervening wording discrepancy explicitly: left raw counter
increases for forward left-wheel rotation; right raw counter decreases for forward
right-wheel rotation. This confirms the earlier +1322/-1320 report and current
software polarities left +1/right -1. T010 is complete on the basis of the user's
manual observations and confirmations, not agent-operated hardware testing.
No agent board access,
flashing, motor run, firmware/.ioc edits or commit occurred in this documentation step.
Both maximum-rate bounds, supply/output electrical levels, runtime timing and powered
acceptance remain outside this manual result. Hardware/rate flags in main.c are unchanged.

## T009: host suite and full firmware rebuild

Used the existing CubeIDE-generated Debug makefiles, including robot_encoder.c in
Core/Src/subdir.mk and robot_encoder.o in objects.list. No manual build-file edits.
The sources include the user's TIM2 generation reviewed in T006 plus T007/T008
USER CODE integration. A fresh CubeMX generation was not run and .ioc was not
changed; this run proves build/link of current generated sources, not survival of
another generation. The separate regenerate/rebuild check remains under T042.

Toolchain: bundled STM32 ARM GCC13.3.1, GNU Make4.4.1; host CMake/CTest4.3.1,
MSVC19.44 /W4 /WX, Visual Studio2022 x64. No dependency installations.
Commands from STM32 project root, with the bundled compiler/make directory on
the process PATH (the older system GCC shim was not used):

```powershell
make -C Debug -B -j8 all
cmake -S Tests -B Tests/build -G "Visual Studio 17 2022" -A x64
cmake --build Tests/build --config Debug
ctest --test-dir Tests/build -C Debug --output-on-failure
arm-none-eabi-nm Debug/Robot_v2.elf
```

Full firmware rebuild exited0; log Tests/build/t009-firmware-build.log contains
zero warning/error diagnostic lines. Size: text59644, data128, bss23536,
total83308 bytes (0x1456c). Link succeeded within the existing linker memory
regions; this does not measure runtime heap/stack margins. ELF SHA256:
DEB224864BA55C5E94092FBC2A59363E5CB8ABC48C04FB112063BC3F3962533A.
nm confirms robot_encoder_init/sample/age_ms/is_stale, leftEncoder, rightEncoder,
encoderSnapshot and encoderSnapshotSequence are present in the linked ELF.
Host configure/build succeeded;14/14 tests passed (13 encoder +1 smoke).
No source/config edits, flashing, motor operation or commit were performed in T009.
LEFT_MOTOR_TEST remains0, TIM6 and existing motor maps are unchanged.

### User-reported manual observations received before T009

The user reported the encoders physically connected and independently counting
when their corresponding wheel was rotated. Following the requested one full
left-wheel forward revolution, the user reported `1320 +`: approximately1320
positive counts per output-wheel revolution, supporting the provisional left +1
sign. These are user reports, not agent-observed measurements. Raw start/end values,
repeat count, instrument/image identity and explicit test power/logic voltage
confirmation were not supplied. Right approximately1320 remains earlier baseline;
no new right-revolution result was supplied. Simultaneous independent rotation and
a complete both-direction procedure are not established by the messages.

T010 therefore remains open. Maximum decoded rate, encoder supply/output levels,
actual motor supply, timing under load and powered release gates remain unconfirmed.
No source verification flags were changed: left hardware false and both rate flags
false still produce conservative invalid continuity. The user report does not
justify asserting either rate bound or full physical acceptance.

## T008: dual timer integration and debugger publication

Changes are confined to USER CODE in main.c. Both counters are reset before checked
HAL_TIM_Encoder_Start calls (TIM2 and TIM4). A failed start or failed motorTask
creation enters existing Error_Handler. One motorTask owns both RobotEncoder instances;
the former right-only encoderCount/encoderDelta/encoderPosition globals are replaced
by encoderSnapshot. Initial capture establishes the baseline before periodic sampling.
The existing 1kHz RTOS tick is checked at task entry; osDelayUntil schedules nominal
10ms captures. A missed deadline samples the actual gap and resynchronizes without
invented catch-up samples; other delay errors enter Error_Handler.

Right polarity remains -1 and hardware_verified=true based on the prior user report.
Left polarity +1 is provisional, hardware_verified=false. Both rate_verified flags
remain false:100000 decoded counts/s is a design envelope, not measured evidence.
Thus neither position currently claims valid continuity; left capture_valid remains
false and right capture_valid may be true while continuity_valid remains false.
The left numeric position zero is an invalid placeholder, not measured stillness.
The module retains its >20ms gap invalidation and >100ms stale rules. No automatic
reinitialization hides lost continuity. Verification flags must not be enabled simply
to obtain nonzero position; physical evidence is still required.

TIM2/TIM4 register reads and the HAL millisecond timestamp are captured in a short
PRIMASK-preserving interrupt mask. Separate snapshot publication copies both module
states and ages under another bounded mask, with DMB and an odd/even sequence counter.
No UART I/O or RTOS wait occurs in either mask. This provides a software pair snapshot,
not simultaneous hardware latching or mechanical synchronization. No runtime task
reads these volatile multiword fields without a synchronization contract.

Debugger procedure (future board check, not performed): inspect encoderSnapshotSequence
before and after reading encoderSnapshot; accept only equal even sequence values.
If halted with an odd sequence, resume to finish publication and retry. raw_left and
raw_right are unsigned register observations even for unverified hardware; left/right
contain the associated reason, validity and position fields. captured_tick_ms and
sample_gap_ms show acquisition timing. Age/stale fields describe publication time;
they do not continue updating while the task/debugger is stopped. For later observation,
add unsigned now_ms-captured_tick_ms to the published age (or recalculate from each
valid sampled_tick_ms); an uninitialized encoder remains stale. A debugger halt may
cause a real >20ms gap on resume and must not be treated as an uninterrupted run.

Validation: bundled ARM GCC13.3.1 compiled current main.c with project includes,
gnu11/Cortex-M4/hard-float flags, -Wall -Werror, output Tests/build/main_t008.o:
exit0, no diagnostics. Static stack reports: Encoder_CaptureAndPublish56 bytes and
StartMotorTask32 bytes; these are not runtime stack-headroom measurements.
CTest14/14 passed (13 encoder scenarios + smoke); no new host algorithm was introduced.
Full CubeIDE link/regeneration checks remain T009. MSP was reviewed and left unchanged:
existing AF1 TIM2 PA15/PB3 and AF2 TIM4 PB6/PB7 already satisfy this integration.
IOC and MSP SHA256 remain respectively
32DAC84949D48F18AE4C4105F71108D78977117A90A12D99189F5E96E90E5ECB and
D79A96DAB7941A734CE675BA64929D792FAB97DDC39F4C88A2119C542FE941FF.
TIM6, PWM settings and LEFT_MOTOR_TEST=0 are preserved. No flashing, motor operation,
physical timing/wiring/sign/scale measurement, or commit was performed.

## T007: portable encoder module

Implemented Core/Inc/robot_encoder.h and Core/Src/robot_encoder.c without HAL,
RTOS, allocation or shared mutable state. Each caller-owned instance has unsigned
raw/previous counts (16-bit values masked in uint32 storage), independent polarity,
int64 delta/position, capture and continuity validity, reason and wrap-safe age.
First verified capture establishes zero-relative baseline. Exact half-range,
gap >20ms, unverified rate, failed/unverified capture, excessive observed rate
or position overflow latch invalid continuity until explicit init, preserving position.
Later successful captures may refresh capture validity/age without restoring continuity.
Stale means no baseline or age >100ms; failure does not refresh the last successful
capture timestamp. Zero pulses do not prove cable health or mechanical standstill.
Right1320 counts/output revolution is explicitly approximate metadata, unused in
count arithmetic; no left calibration or physical verification is assumed.

Tests now link the real production module through support/encoder_test_adapter.c.
The adapter has one embedded implementation per test instance and copies observation
fields; only the explicit accumulator-boundary injection writes position back.
The original12 scenarios pass; an additional case checks invalid width/polarity,
16-bit masking, initial freshness, failed-capture age, latched failure on recovery
and zero-duration count changes. No duplicate encoder algorithm exists in the adapter.

Commands from STM32 project root (installed bundled CMake/CTest4.3.1):

```powershell
cmake -S Tests -B Tests/build -G "Visual Studio 17 2022" -A x64 -U ROBOT_ENCODER_TEST_ADAPTER
cmake --build Tests/build --config Debug
ctest --test-dir Tests/build -C Debug --output-on-failure
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Wall -Wextra -Wpedantic -Werror -ICore/Inc -c Core/Src/robot_encoder.c -o Tests/build/robot_encoder_arm.o
```

Results: MSVC19.44 C11 /W4 /WX build succeeded;14/14 tests passed (13 encoder,
1 harness smoke). Bundled ARM GCC13.3.1 standalone compilation succeeded with
warnings treated as errors. This is not a full CubeIDE link or module-inclusion
check; T009 remains open pending T008 integration. No generated source, .ioc,
vendor code or Debug build file was edited. No flashing, motor run or commit.

## T006: TIM2 configuration and target compilation

On 2026-11-01, the user supplied the CubeIDE `make -j32 all` result ending at
16:06:13 (elapsed1.946s): `Robot_v2.elf` linked successfully,0 errors and0 warnings.
Reported size: text57516 bytes, data128 bytes, bss23320 bytes, total80964 bytes
(0x13c44). This is user-provided build evidence; the agent did not rerun the build.

The preceding static review confirmed TIM2 encoder TI12, PA15/PB3 AF1,
prescaler0 and ARR0xFFFFFFFF in generated initialization, with its initialization
called from main. TIM4 PB6/PB7 with ARR0xFFFF, TIM6, motor PWM settings,
SWD PA13/PA14 and LEFT_MOTOR_TEST=0 were preserved; SWV is disabled.
USER CODE blocks were compared against HEAD with line endings normalized:
47 blocks in main.c,40 in stm32f4xx_hal_msp.c and7 in main.h, none changed or missing.

The agent did not modify firmware or Robot_v2.ioc during this review/closure.
IOC SHA256 remains `32DAC84949D48F18AE4C4105F71108D78977117A90A12D99189F5E96E90E5ECB`.
Starting and sampling TIM2 remains T008. Left encoder wiring, direction and counts
per revolution remain unconfirmed physical work under T010. No flashing, motor run,
or physical acceptance test was performed or marked complete.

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
| Host tests | Smoke passes; T005 encoder scenarios compile but12 fail at the missing-implementation guard. Motor/protocol suites remain unimplemented; pyserial still pending. |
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

## T005: encoder scenario tests (RED stage, implementation not supplied)

Scope: authored Robot_v2/Tests/test_encoder.c, a test-only observation adapter header and an
explicit missing-adapter source; integrated twelve encoder cases in Robot_v2/Tests/CMakeLists.txt.
No production source/header, ioc or CubeIDE configuration was created or changed by this task.

At task start, the user already had uncommitted changes to Core/Inc/main.h, Core/Src/main.c,
Core/Src/stm32f4xx_hal_msp.c and Robot_v2.ioc. They were preserved, not reset or rewritten.
No T006 completion or physical encoder result is inferred from their presence.
Protected source/configuration SHA256 at T005 start:
B4199C0A523656312D67A112100058A0D0E92DD75056288763565728E36E574B.
The earlier EE7560... hash belongs to the older T001 baseline; it is not asserted as today's
source state. Compare T005 before/after to verify preservation of existing edits.

| Scenario | Literal requirements covered |
|----------|------------------------------|
| boot_zero | Initial flags/zero relative position; first raw sample is a baseline, not traveled distance |
| signed_wheels | Independent signs/positions and reset of one wheel without changing the other |
| wrap16 | Forward/reverse crossing65535/0 with signed3/-3 counts |
| wrap32 | Forward/reverse crossingUINT32_MAX/0 without narrowing to int16 |
| half_range | Exactly32768 /2147483648 delta is ambiguous, continuity invalid, position preserved |
| position_limits | ExactINT64_MAX/MIN allowed, next step rejected without overflow or position jump |
| gap_continuity |20ms accepted,21ms invalid; continuity stays invalid until explicit init |
| stale_boundary |100ms age fresh,101ms stale, including unsigned timestamp wrap |
| tick_wrap |10ms sampling interval spanning UINT32 wrap is not a giant gap |
| capture_failure | Failed capture invalidates only its wheel, independent wheel remains valid |
| unverified | Unverified/missing hardware or unproven rate bound does not produce valid position |
| rate_and_zero |100000 counts/s boundary accepted, excess rejected; zero delta conveys no cable/standstill guarantee |

Tests use only fixed expectations, not a copied/reference encoder algorithm. The test adapter
is separate from the yet-to-be-designed production API. Missing-adapter helper functions are
explicit no-ops with availability=false; the executable refuses to run scenario bodies through
them. T007 must connect the real encoder implementation, not replace these no-ops with a
second test-only algorithm. No false-positive stub pass is possible via the default adapter.

Build: bundled CMake4.3.1 --build Robot_v2/Tests/build --config Debug from Git root, using
MSVC19.44 with /W4 /WX and C11. Exit0; encoder test source and missing adapter compile/link.
CTest: bundled ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure returned
nonzero: harness_smoke1 passed, encoder12 failed. Every failure reported
"T007 encoder implementation adapter missing: intentional RED stage, not a passing encoder test."
This proves compile/discovery and an honest absent-implementation state, not executed algorithm
correctness. The full suite is intentionally NOT green. No WILL_FAIL, DISABLED or skip override.
Local ignored LastTest.log / LastTestsFailed.log capture the run; future runs may replace them.

T005 completion means test authorship/build/RED verification only. T007 implementation, T009
passing encoder suite, T010 hardware verification and all physical acceptance remain open.
Checklist remained read-only16/16; no firmware rebuild, flash, motor operation or commit was performed. The native host build above was run.

T005 final preservation check passed: source/config aggregate remained B4199C0A523656312D67A112100058A0D0E92DD75056288763565728E36E574B, matching this task start including the pre-existing user edits. Full-tree git diff --check reports whitespace in the pre-existing CubeMX/ioc changes; those files were not normalized or edited. The T005-owned-file diff/whitespace check passes.
