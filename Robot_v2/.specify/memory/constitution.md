# Robot_v2 Constitution

## Core Principles

### I. Safe Motor States

Motor outputs MUST remain disabled during initialization and after reset. Once ready, an
explicit valid movement command MAY enable propulsion; an explicit valid normal STOP MUST
instead select a persistent electrical brake state with zero propulsion demand. STOP MAY be
accepted before the first movement command, but MUST NOT enable outputs before readiness.
The brake state MUST remain selected without automatic timeout, including through connection
loss, until a fresh valid movement command is accepted or a fatal fault/reset disables it.
The brake state MUST NOT be described as active position holding or guaranteed parking torque.

Initialization failures, reset, fatal runtime faults, and expiry of a movement command during
DRIVE MUST disable the bridges. Disable operations MUST lower bridge enable signals before
clearing PWM outputs. Entry to or exit from normal braking, and direction changes, MUST pass
through a disabled state with output changes committed before re-enabling. Opposite direction
inputs MUST NOT be driven simultaneously. Repeated STOP MUST preserve braking without a drive
pulse. Supervised test motion MUST be explicitly enabled, bounded in speed and duration, and
disabled in the normal build.

Fatal disable MUST NOT depend on the scheduler, diagnostics, or a functioning tick. Reset-time
disable behavior MUST be provided by the electrical design rather than assumed from firmware.
Brake suitability MUST be verified for the installed drivers, motors, supply and thermal/load
envelope before powered acceptance. These rules prevent unintended motion while distinguishing
normal braking from failure shutdown.

### II. Bounded Timing and Explicit Ownership

Each control or sampling task MUST define its period, units, maximum acceptable delay, and
behavior when that delay is exceeded. RTOS delays MUST account for the configured tick rate.
Control paths MUST NOT depend on unbounded waits, busy loops, or diagnostic I/O. Interrupt
handlers MUST remain bounded and use only interrupt-safe RTOS operations at permitted interrupt
priorities. Each motor output and peripheral MUST have an identified owner; other tasks MUST
use an explicit synchronization or messaging contract. Concurrent readers of multiword state
MUST use a coherent snapshot mechanism; volatile alone MUST NOT be treated as synchronization.
Encoder calculations MUST define sign, counter wrap handling, and maximum allowed count change
between samples. These contracts make control behavior reviewable despite concurrent execution.

### III. Consistent Hardware Contracts

Pins, alternate functions, timer channels, clocks, enable polarity, PWM units, and encoder
direction MUST agree across Robot_v2.ioc, initialization code, application code, and wiring
documentation. Hardware changes MUST update affected representations together and identify
required rewiring. Conflicting documentation MUST be marked unresolved until checked against
configuration and physical wiring. Firmware configuration alone MUST NOT be claimed as proof
of actual connections. PWM frequency and duty range MUST be derived from timer clocks,
prescalers, and reload values. Control voltage compatibility, common ground, separate motor
power, and reset-time enable pull-down assumptions MUST be documented and verified before
powered motion tests. This prevents software and wiring from silently describing different robots.

### IV. Regeneration-Safe Architecture

Custom code in CubeMX-generated files MUST stay inside the appropriate USER CODE regions.
Larger application functions MAY live in separate project-owned modules with explicit
interfaces. Hardware configuration changes MUST be represented in Robot_v2.ioc and reviewed
after regeneration. Drivers, middleware, and generated build files MUST NOT be edited as a
shortcut for application changes. Necessary vendor patches MUST document their reason,
upstream version, and regeneration or upgrade strategy. The STM32 C, HAL, and CMSIS-RTOS2 /
FreeRTOS foundation MUST be retained unless an approved design explains a replacement and
migration cost. New dependencies and abstractions MUST solve an identified requirement and
state their timing and memory costs. This keeps the firmware understandable and reproducible.

### V. Evidence-Based Verification

Behavior changes MUST define observable acceptance criteria before implementation. Motor and
encoder changes MUST cover relevant boundary cases: zero and maximum command, stop and restart,
direction changes, counter wrap in both directions, and failure behavior. Pure calculations
MUST be checked independently of powered hardware where practical. Timer routing, electrical
behavior, and movement MUST be verified on the target. Diagnostics MUST identify relevant
state and units without compromising control timing. Debugger values, UART messages, and LEDs
MAY provide evidence, but a state label alone MUST NOT be claimed as proof of physical motion
or a safe stop. Reports MUST distinguish static review, compilation, and observed hardware
results, and identify checks that were not run.

Changes to the inter-board interface MUST verify command validation, stale data, connection
loss, and independent restart of either board. Integration results MUST distinguish STM32-only,
Raspberry Pi-only, and whole-robot verification.

### VI. Two-Level Robot Architecture and Communication Contract

The mobile robot MUST separate low-level hardware control from high-level computation.
The STM32F407 Discovery board MUST own motor actuation, low-level sensor acquisition, encoder
acquisition, and time-critical control. The Raspberry Pi 5 MUST own operator interaction,
camera processing, artificial intelligence, navigation, mapping, and external connectivity.
High-level motion requests MUST pass through the STM32 control interface; Raspberry Pi software
MUST NOT bypass local motor limits or stop behavior. Linux scheduling, camera processing, AI,
and external connectivity MUST NOT be dependencies of time-critical motor safety.

The board-to-board interface MUST define command and telemetry formats, units, coordinate and
sign conventions, permitted ranges, update rates, protocol compatibility, and timeout behavior.
The STM32 MUST reject invalid, incompatible, or stale motion requests and enforce a defined
safe stop when valid commands cease. Connection loss, Raspberry Pi failure, or restart of either
board MUST NOT cause automatic resumption of motion without a fresh valid command. Sensor and
encoder telemetry MUST expose freshness and validity so navigation cannot silently rely on
obsolete measurements. Transport, message encoding, timeout values, and higher-level frameworks
MUST be selected in feature plans rather than inferred from initialized peripherals.
This boundary keeps physical control predictable while allowing high-level functions to evolve.

## Hardware and Resource Constraints

Robot_v2 (Robot V2) is the second variant of the mobile robot project. V2 identifies the robot
variant; the constitution version independently tracks revisions to its governance rules.
The robot has two main computing levels: an STM32F407 Discovery board for
motors, sensors, and encoders, and a Raspberry Pi 5 for operator interaction, camera, AI,
navigation, maps, and connectivity. This architecture is a project requirement supplied by
the maintainer; the inspected repository currently contains the STM32 firmware. Raspberry Pi
software and a working board-to-board protocol have not been established by this review.
Feature plans MUST identify which board owns each function and where its implementation lives.

The STM32 baseline is STM32F407VG firmware built with STM32CubeIDE and the GNU Arm toolchain, using
STM32 HAL, CMSIS-RTOS2 over FreeRTOS, and USB Host CDC. Initialized peripherals MUST NOT be
represented as completed application features or protocols without implementation evidence.

Current firmware assigns right motor PWM to TIM3 CH3/CH4 on PB0/PB1, enables to PD0/PD1;
left motor PWM to TIM1 CH1/CH2 on PE9/PE11, enables to PD2/PD3; and encoder inputs to TIM4
CH1/CH2 on PB6/PB7. This describes firmware, not verified physical wiring. BTS7960_WIRING.md
contains obsolete pin assignments and automatic startup behavior and MUST be reconciled before
being used as powered-test wiring guidance. The normal build sets LEFT_MOTOR_TEST to zero and
keeps both motors stopped.

TIM6 supplies the HAL time base; FreeRTOS is configured at 1 kHz. The motor task currently
samples a 16-bit encoder after a 10-tick delay. Clock, tick, timer allocation, and task-load
changes MUST reassess PWM rates, encoder sampling bounds, HAL timeouts, and interrupt priorities.
New control features MUST specify timing limits rather than assuming polling guarantees deadlines.

Firmware MUST fit the selected linker regions and task stacks. The flash linker script declares
1 MiB flash, 128 KiB main RAM, and 64 KiB CCM RAM; FreeRTOS configures a 15,360-byte heap.
Task, queue, buffer, and dependency additions MUST account for stack and heap use, handle
allocation failures, and respect peripheral memory-access constraints. Recurring control paths
MUST avoid dynamic allocation unless bounded behavior is demonstrated.

## Development Workflow and Quality Gates

1. Feature specifications MUST define desired behavior, safety outcomes, acceptance criteria,
   and hardware assumptions. Plans MUST identify affected peripherals, task ownership, timing,
   resource budgets, and compliance with the applicable principles.
2. Tasks MUST include necessary documentation and verification. Existing compliance gaps touched
   by a feature MUST be resolved or explicitly recorded with rationale and follow-up action.
   Unrelated gaps MUST NOT be represented as fixed by adopting this constitution.
3. Firmware changes MUST build for the configured STM32 target and toolchain. Review MUST inspect
   compiler diagnostics, relevant memory usage, and generated-code changes. If the toolchain
   is unavailable, the result MUST be reported as unbuilt rather than verified.
4. Hardware-affecting changes MUST first verify pin mapping and disabled outputs without allowing
   movement. Powered tests MUST be supervised, use a secured robot or unloaded drivetrain, and
   define an independent way to remove motor power. Results MUST record the build, test
   configuration, expected behavior, observations, and limitations.
5. Review MUST check safe startup and stop behavior, bounded timing, hardware consistency,
   regeneration preservation, and validation evidence. A successful build alone MUST NOT
   satisfy hardware acceptance criteria.

## Governance

This constitution governs project specifications, plans, implementation, and review. Initial
adoption does not certify that existing firmware satisfies every requirement. Known gaps MUST
remain visible in feature planning and review until resolved. In particular, CPU fault handlers
and configASSERT currently halt without explicitly disabling the motor enables, and thread
creation results are unchecked. These are future remediation items, not changes made here.

Amendments MUST explain the changed rule, rationale, effects on existing firmware and
specifications, and required migration. The project maintainer MUST approve amendments.
Versions follow semantic versioning: MAJOR for incompatible principle removals or redefinitions,
MINOR for new principles or materially expanded obligations, PATCH for non-semantic clarification.
Every amendment MUST update the last-amended date and record its version rationale. The original
ratification date MUST remain unchanged.

Every feature plan and change review MUST check applicable principles. Exceptions MUST identify
the affected rule, scope, risk, compensating measures, maintainer approval, and removal condition.
Permanent exceptions MUST be handled as amendments. Dependent Spec Kit templates and commands
read this document at runtime and MUST NOT be changed merely to duplicate its contents.

**Version**: 2.0.0 | **Ratified**: 2026-11-01 | **Last Amended**: 2026-11-01
