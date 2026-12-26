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
| T011 | COMPLETE: hardware/control interface headers | Strict C11 ARM compile-only check passed; declarations/contracts only, no STOP/BRAKE/fatal implementation or hardware acceptance |
| T012 | COMPLETE: STOP/control test scenarios authored and compile-checked |12 intentional RED at missing implementation-adapter guard; previous14 tests PASS; no control behavior accepted |
| T013 | COMPLETE: hardware staging scenarios and trace oracle authored |2 model checks PASS;8 implementation scenarios explicitly RED; no physical brake/skew acceptance |
| T014 | COMPLETE: shared hardware staging and STM32 port |15/15 hardware tests PASS; strict ARM compile and separate link PASS; not called by main, no physical brake/skew acceptance |
| T015 | COMPLETE: STOP/readiness and disabled-only main integration |9 control cases PASS;8 future cases RED; ARM compile/scratch link PASS; fresh headless CubeIDE build not established, physical acceptance open |
| T016 | COMPLETE (closed by owner 2026-12-13): raw G0 traces decoded and assessed, repeated with known image 9ad3a738... | Four runs: all paired PWM changes 7.0-7.5 us apart, EN pairs in the same sample (< 0.5 us), 0 us opposing drive; limit 1 ms PASS for measured stages. Fault run now ends in an IWDG reset 70 ms after the last EN edge. All 8 lines read High during MCU reset/before Resume: undriven pins seen by the analyzer; driver EN inputs have 26 kOhm pull-downs (all four measured). Fault-origin latency, target staging-overrun injection and analyzer threshold not measured. See measurements/t016-g0.md |
| T017 | COMPLETE: host suite verified; raw G0 traces analyzed 2026-12-13 | Host 77/77 PASS after T018-T020 additions; raw skew 8 us worst case (see T016 raw trace section); physical brake onset latency unverified |
| T018 | COMPLETE: fault/lease scenarios authored, all 7 GREEN | control_fault 7/7 PASS in host suite |
| T019 | COMPLETE: scheduler-independent fatal disable hooks installed | ARM compile pass; hooks in stm32f4xx_it.c / FreeRTOSConfig.h / main.c USER CODE |
| T020 | COMPLETE: lease/link/fatal transitions implemented and tested | Host 74/74 PASS including 8 previously RED control_stop cases |
| T021 | COMPLETE: IWDG parameters validated | LSI analysis documented in review.md; prescaler=32/reload=79 accepted |
| T022 | COMPLETE: IWDG implemented and confirmed feeding on board | CubeMX-generated MX_IWDG_Init after regeneration; USBH_Thread overflow fixed (512 words); LD4 blinks, no resets; timeout measurement open (T024) |
| T023 | COMPLETE (closed by owner 2026-12-13): fault-injection image prepared; board results under T024 | Fault-injection image (builder profile fi) with PE7 marker, 5 scenarios + G0 staging fault; host fault_inject 10/10, suite 87/87 PASS; normal/G0 images contain no fault-injection symbols |
| T024 | COMPLETE (closed by owner 2026-12-13): G0 fault-injection board runs recorded | Hang (freeze, IRQ-off, missing refresh): MCU reset 80.1-80.2 ms and EN driven Low <= 82.7 ms after the last healthy cycle (limit 200 ms); detected fatal: EN Low 0.5 us after the marker, PWM untouched (limit 100 ms); staging fault: no right PWM or EN after the marker; healthy DISABLED 5.000 s without reset. Reset reason confirmed IWDG (RCC CSR IWDGRSTF=1 after clearing). One board, room temperature; LSI min/max not measured |
| T025 | COMPLETE (closed by owner 2026-12-13): phase 4 software checkpoint | Clean host build 87/87 PASS at 267cc80; normal/G0/fault-injection images rebuilt PASS with identical SHA256; see section T025 |
| T026 | COMPLETE (desk calculation 2026-12-14) | review.md "D-RATE: UART budget": 10 Hz reserved 7900 B/s (computed maxima 7670) of 11520, fits 8000; 20 Hz 10000 B/s exceeds 8000 and a 50 ms period cannot hold a snapshot burst; ticket age independent of MOVE interval. No rate/lifetime/budget change; D-RATE stays an owner decision; latency not measured |
| T027 | COMPLETE (test-first, 2026-12-14): 13 link framing tests, intentional RED until T029 | Host suite 87 PASS + 13 RED. Tests checked against a throwaway reference parser (13/13 PASS) and 8 deliberate parser bugs (each caught). See section T027 |
| T028 | COMPLETE (2026-12-15): USART2 interrupt and RNG set by the owner in CubeMX; byte queues and HAL board port written; not started in firmware yet | CubeIDE build OK (owner), normal/G0/fi images PASS, host 95 PASS + 13 intentional RED (T027). No board test of UART yet. See section T028 |
| T029 | COMPLETE (2026-12-15): frame parser, CRC, boot ID from RNG | Host 109/109 PASS (13 T027 link_framing now GREEN); normal/G0/fi PASS. Parser not yet fed by the UART; boot ID made at start but not yet checked on the board. See section T029 |
| T030 | COMPLETE (2026-12-16): sessions, tickets, MOVE/STOP commit in robot_session.c + robot_control_move | Host 146/146 PASS (all 37 session/move cases green, 3 added in T030); ARM normal/g0/fi PASS with -Werror. Not yet called from main.c (T033). See section T030 |
| T031 | COMPLETE (2026-12-15): session and MOVE/STOP tests written first (RED until T030) | Host 109 PASS + 34 intentional RED (21 link_session, 13 control_move); /W4 /WX clean. Tests not yet run against any implementation. See section T031 |
| T032 | COMPLETE (2026-12-16, software only): direction/duty adapter, period check, same-direction duty change keeps EN high (owner decision) | Host 160/160 PASS; ARM normal/g0/fi PASS. Physical skew (D-SKEW) and real output traces not measured. See section T032 |
| T033 | COMPLETE (2026-12-16, software only): bench link wired into motorTask (robot_link_service.c); blocking status text removed; motorTask stack 2048 B | Host 169/169 PASS; ARM normal/g0/fi PASS. Nothing flashed; no UART traffic, STOP latency or lease measured on the board (T035). See section T033 |
| T034 | COMPLETE (2026-12-16, software only): Tools/motor_bench.py (status/open/move/stop/self-test), requirements.txt, link simulator Tests/link_sim.c | Host 170/170 PASS (13 Python tests, 2 of them against the real firmware link code in link_sim). Not run against a real board or COM port (T035). See section T034 |
| T035 | COMPLETE (2026-12-17): host link suites 60/60 (all 170 PASS); board link-check 9/9 PASS (round trip max 40.1 ms, burst 8/8, lease end closes session, reset gives new boot ID) | Electrical STOP/lease/fatal timing on pins not measured (SC-002); UART error and saturation behaviour on the board open. See section T035 |
| T036 | COMPLETE (2026-12-17): Tests/test_telemetry.c, 14 cases, interface Core/Inc/robot_telemetry.h | Tests first: red against the empty stub (11 of 14 fail), all 14 green against a throwaway sketch; registered DISABLED until T037/T038. See section T036 |
| T037 | COMPLETE (2026-12-17): Core/Src/robot_telemetry.c (snapshot + three lines), shared line builder robot_line.c, RobotControl.move_seen | Host 187/187 PASS (17 telemetry); ARM normal/g0/fi PASS. Not yet called in firmware (T038). See section T037 |
| T038 | COMPLETE (2026-12-17; board: status 10 sets/s, link-check 7/7 with telemetry): STATE/ENC L/ENC R every 100 ms from robot_link_service_cycle; ACK first, whole sets only, OFFER/OPENED budget 1000 B/s with telemetry room kept | Host 196/196 PASS; ARM normal/g0/fi PASS. Full board check T040. See section T038 |
| T039 | COMPLETE (2026-12-17, host only): passive `status` in Tools/motor_bench.py joins STATE/ENC L/ENC R by boot ID + snapshot ID, 200 ms unavailable rule, encoder quality, right scale ~1320, left unknown | Python 42/42 (20 new), host 196/196 PASS. Not yet run on the board (T040). See section T039 |
| T040 | COMPLETE (2026-12-24): telemetry check on the board without motor power, wheels turned by hand, 5 of 5 runs PASS; host 196/196, Python 47/47 | Left +1320/-1313, right -1304/+1309 counts, the other wheel 0 each time; both together +1325/-1314. Delta/position stay invalid until T046. Left scale ~1322 set in motor_bench.py. See section T040 |
| T041 | COMPLETE (owner decision 2026-12-24): limited G1 for the first motor runs approved | Rules in contracts/hardware.md, section G1: laboratory supply with current limit from 1 A, wheels in the air, one wheel, 10-20 % duty, at most 2 s, switch within reach. Document only: no motor was powered. Older dated notes (research, review, decision-proposal) still call G1 a proposal |
| T042 | COMPLETE (2026-12-24): full build from zero and regeneration check | Host 196/196, Python 52/52; normal/G0/fi PASS without warnings; all modules linked, 144 USER CODE blocks and all ST files unchanged. No board run in this task. See section T042 |
| T043 | COMPLETE (2026-12-24): all board measurements PASS; a firmware error (new frames refused as too old) was found, fixed and checked on the board; fixed data 7200 B, budget raised to 8 KiB by the owner | See section T043 |
| T044 | COMPLETE (2026-12-25): electrical check before motor power, owner measurements | Good enough for the limited first runs (G1) only. Two faults found and repaired: flux between left LPWM and L_EN, bad left driver module (replaced). Driver and encoder logic supply moved from 5V to 3V. No motor was powered. No fuse yet. See measurements/t044-electrical-check.md |
| T045 | COMPLETE (2026-12-26): first motor runs, one wheel at a time, limited rules G1, seen by the owner | Both wheels: direction, stop, BRAKE and DISABLED good. Logic analyzer: 20 % for 1.0 s in each direction, forward and backward never High together, driver off during a change of direction. Highest supply reading: right 0.017 A, left 0.024 A (no trace of the motor current). Two wiring faults repaired: left motor wires, right PB1 wire. This is not the full acceptance (G2). See measurements/t045-first-run.md |
| T046 | COMPLETE for what G1 allows (2026-12-26): time, memory and UART losses with a running motor, one wheel at a time, 20 % | Measure image: PASS on both wheels, longest work 1848 us, sample gap 10 ms, no UART loss. Without new MOVE the motor goes off by itself (seen on the PC after 550 to 587 ms). RESET while driving: motor off, no restart by itself. Encoder speed about 810 counts/s at 20 %, limit 100000: owner switched on RATE_VERIFIED for both wheels, checked on the board by hand. **Still open, moved to G2 (T047):** watchdog and fault tests with motor power, output skew with both motors running, speed and noise above 20 %. Host 210/210. See measurements/t046-powered-measure.md |
| T047–T049 | OPEN | T047 also takes the powered checks that T046 could not do under G1 |

## T016 target evidence received 2026-11-02 — PARTIAL, NOT CLOSED

The user reports two board G0 tests with motor power physically disconnected:
normal sequence and run_fault=1. The agent did not operate/flash the board. Exact
run timestamps, actual flashed ELF hash, instrument settings and load were not
supplied. The latest built G0 hash is ae4a313f83b7e1abbeb4f03439b582575a38a2f48a15293bf293e1847796ef87;
this is a build identifier, NOT confirmation that the identical image was used.

### A. Debugger values and independently viewed debugger screenshots

| Scenario | User report | What the available screenshot independently shows |
|----------|-------------|--------------------------------------------------|
| Normal | state2, step10, arm0, last_result=ROBOT_HW_OK, diagnostic.valid0 | LogicAnaliz/state_normal.jpg shows these values, plus run_fault0 |
| Injected fault | run_fault1, state5, step10 | LogicAnaliz/state_emargecy.png shows these values, arm0x47303031 and last_result=ROBOT_HW_OK; diagnostic is collapsed |

The normal state is consistent with DONE and no recorded commit-stage failure.
All other diagnostic fields are not measurements when valid=0; their zero values
do not indicate zero elapsed time, unconfirmed UIF or a failed LEFT wheel.
Fault state5 is FAULT_PENDING. last_result=OK in its screenshot may be the previous
returning apply; it does not prove normal completion of the non-returning fault
step or identify the instant at which the fault actually arose. No fault-latency
inference is made from a debugger label.

### B. User-reported waveform/screenshot observations (not raw-data verification)

Normal: PWM10kHz,20% and40% sections, BRAKE/reverse transitions, separate right-wheel
disable and final both-wheel disable were checked by the user on the analyzer.
All four EN remained Low from completion to the end of that recording.
Fault run: all four EN went Low and remained Low to recording end without re-enable.
These are user observations. No waveform screenshot was present in the reviewed
folder; the two available images are debugger views only. The agent has not yet
verified waveform ordering, duty/frequency, glitches or complete transition coverage.
The observed end-of-record Low interval is not an unlimited-duration guarantee.

### C. Quantitative measurement and its limits

The user reports approximately7us between first D0/D2 edges on ONE transition.
Record this as a user-measured approximate interval, not an exact independently
verified FR-016 result. Cursor timestamps, transition/step identity, selected sample
rate and uncertainty were not supplied. It remains to establish that those edges
are the relevant first complete new PWM periods or mode-establishing signals.
No exact tL/tR values or all-transition maximum have been verified. One approximate
interval below1000us does not prove <=1ms for every applicable stage/transition.

### D. Located originals — scenario mapping confirmed by user

Read-only inventory found C:/RaspberryPI/Robot_v2/LogicAnaliz files below. Each .sal
is a ZIP with digital-0.bin through digital-7.bin, meta.json and trigger-store.bin.
Contents have not been decoded/analyzed for acceptance; completeness and settings
are not established solely by the file inventory. The user confirmed the normal
pair Session11 motors/state_normal and the fault pair Session12_emagency/state_emargecy.
The files were renamed in the source folder; hashes match the earlier inventory.
The exact transition/cursor location for the approximately7us measurement remains
unidentified, as do selected sample rate, uncertainty and actual flashed ELF identity.

| File | SHA256 |
|------|--------|
| Session 11 motors.sal — normal |7187313ac4b9756b07e9e9578c6841ab4aba7eb9335849f518447a0fb3fa8c50 |
| Session 12_emagency.sal — fault (formerly Session 12.sal) |b40f2a0f21e2920124ce93b1d148544d96e2d82c26b00fc8a70cd803236b8a0f |
| state_normal.jpg — normal debugger (formerly state.jpg) |50d1dd2a856512b3e3f0cefb70c4aef5d2195876acc8434c35e723cda049cf02 |
| state_emargecy.png — fault debugger (formerly state_amargesy.png) |93eb554350cf41d019da43a8481b05266adf54479caf1e729db375b144df787c |

Earlier inventory also contained Session11.sal (SHA256
9f0fe300e574b515b925bc9930918c454703b15792d2053b2d5c7d4c924f5c86), now absent.
Its8 digital payloads were byte-identical to Session11 motors.sal; it was not an
independent run. Scenario mapping is now resolved, not a reason to request uploads again.

### E. Remaining verification and next step

T016 remains unchecked. With original-session mapping confirmed, inspect all8 channels and
metadata, identify every applicable transition and inhibit/commit/enable stage,
measure per-wheel tL/tR with uncertainty and report the worst case. Check EN-before-
PWM ordering, committed safe PWM before enable, no opposing outputs, repeated BRAKE
continuity, mixed-wheel behavior, and no re-enable in the fault recording. Explain
unobservable/unchanged stages rather than assigning fictitious zero times. Record
coverage/load, actual ELF identity and instrument settings; request supplementary
captures wherever the existing records do not cover a criterion.

Fault-origin-to-EN-off latency is NOT established: an independently identified fault
origin/marker and synchronized EN trace would be needed, especially because the
staging path already inhibits EN before commits. Do not treat an earlier normal
inhibit as a timed response to the later injected fault. This update does not add
instrumentation or firmware changes. Watchdog <=200ms and any powered-operation,
current/thermal/mechanical acceptance remain untested/unconfirmed.

Concrete next step: perform offline per-stage analysis of the two mapped originals,
locate the7us cursor/transition and determine capture settings/uncertainty. This update
changes documentation only; no firmware edit/build/flash, physical run or commit.

## G0 bounded UIF confirmation update 2026-11-02

User-provided snapshot: INIT RIGHT/TIM3, UIF_NOT_CONFIRMED, SR30 (0x1E, UIF clear),
CR1=1, commit40 cycles, stage1123 cycles vs168000-cycle budget. This establishes
absence at the first sample, not permanent hardware failure or deadline exhaustion.
The user explicitly requested bounded waiting within the remaining ORIGINAL1ms
stage budget, maintaining emergency disable and never restarting per wheel.

Primary-source check: ST's driver issue31 acknowledges the unreliable immediate
UIF check and records an internal bug; follow-up commit43edf38 changes HAL init flag
handling using URS. We did not copy that URS suppression (our contract requires UIF)
or modify vendor files. No fixed propagation delay in CPU cycles is asserted.
Sources: https://github.com/STMicroelectronics/stm32f4xx-hal-driver/issues/31 and
https://github.com/STMicroelectronics/stm32f4xx-hal-driver/commit/43edf38f6974481fea9692afc5afc06f060d6df7 .

Added shared robot_hw_wait_uif in production hardware code. Both STM32 and fake
ports issue/schedule one update then call the SAME wait algorithm. Original stage
start is passed from before both-wheel writes through both commits. Each sample
checks fatal latch and the DWT timing guard; even set UIF is rejected if observed
after the deadline. No IRQ mask or HAL/RTOS delay, no UG retry. Failure disables
all EN before publishing the sticky diagnostic. Clock-stall detection and a finite
read cap prevent an unbounded loop with a broken counter; live DWT budget remains
1000us/168000 cycles. No assertion of physical timing or independent hang recovery.

Extended first-failure diagnostic with first SR, poll count and wait outcome.
Last SR/uif_confirmed describe the last actual sample; commit_ok requires the
confirmation to be within the shared deadline. A late set flag is recorded with
commit_ok=0, while an absent flag remains UIF_NOT_CONFIRMED. Snapshot stays frozen.

Five new actual-algorithm tests pass: UIF delayed3/7us, never-set right UIF, left700us
leaving only300us for right400us, fatal injected at the third SR read, and a stalled
clock. Both recorded wheel-stage start values are asserted equal. Missing right
UIF times out after901 simulated polls when left already consumed100us. Existing
1000/1001us boundary and late-set-UIF diagnostic cases remain strict; late UI flag
is now correctly commit_ok=0 because the port itself enforces the shared deadline.
Strict native build passes:59 PASS,8 pre-existing future-control RED,67 total.
Log Tests/build/uif-wait-ctest.log. Hardware label now has30 passing cases.

Added compiler stack-usage output. Static deepest G0 wait chain is528 bytes BEFORE
exception/context overhead (32 task +56 probe poll +24 probe apply +144 hardware
apply +96 pair +64 port commit +64 shared wait +48 timing check). Old motorTask512B
was insufficient. Increased its USER CODE thread attribute to planned1024B for
normal and G0; startup allocation is checked as before. Runtime high-water/heap
measurement remains open. No timing check or budget was relaxed for stack capacity.

Fresh52-source normal and53-source G0 builds pass with zero warning/error diagnostics.
Builder verifies diagnostic presence and normal-image probe exclusion. Final images:

| Image | text/data/bss | SHA256 |
|-------|---------------|--------|
| normal |62020/128/23656 |9606aae1a417787b0661cc539c93653cf6683c070d2d03af8056e1317aac398c |
| G0 |64316/128/23696 |ae4a313f83b7e1abbeb4f03439b582575a38a2f48a15293bf293e1847796ef87 |

No board flashing/operation, .ioc/MSP/vendor changes or commit. No claim that the
target startup is now proven successful; user must run the updated G0 image.
T016 remains open pending physical traces. Narrow maintainer-authorized bounded-
polling exception is documented in research.md; general no-busy-loop rule remains.

## G0 startup diagnostic update 2026-11-02

User reports clean G0 startup passes config_valid and prepare_timing, then enters
fail_disabled from init after commit_pair fails. Exact cause is not established.
Added volatile robotHwCommitDiagnostic first-failure snapshot, retained in RAM until
reset and never cleared by normal init/failure cleanup. EN inhibit precedes snapshot
stores. valid is published last; read after halting on failure, not concurrently.

Records init/safe/drive/pre-enable stage, wheel, before/after/confirmation failure,
commit attempted/result, whether UIF was sampled and confirmed, captured SR/CR1,
stage DWT endpoints/elapsed cycles, commit duration, budget cycles and DWT CTRL.
Stage budget and commit port now return observations from their actual decision
samples. The first SR read after UG/DSB is saved exactly once and remains the UIF
criterion; no extra retry, delay, weakened condition or changed1000us/168000-cycle
limit. Diagnostic metadata writes add bounded overhead, not a new timing guarantee.
For UIF failure, the elapsed stage observation follows immediate EN inhibit;
the original UIF failure remains primary rather than reclassified after cleanup.

Four additional native cases pass: init UIF failure left with frozen snapshot across
a later failing init, UIF failure right, pre-commit budget failure without fabricated
UIF data, and post-commit budget failure with UIF confirmed and exact simulated cycle
counts. Full strict native build passes;54 tests PASS,8 existing future-control RED,
62 total (CTest exit8). Log Tests/build/g0-diagnostic-ctest.log. All prior guard,
fatal and G0 probe cases retain their outcomes.

Recompiled52 normal/53 G0 sources and linked both separate images with builder;
zero warning/error diagnostics. Both manifests verify diagnostic symbol presence;
normal still excludes probe state/functions. New images replace only generated output.

| Image | text/data/bss | SHA256 |
|-------|---------------|--------|
| normal |61684/128/23648 |29f83143e5540c77648b8db85d8f5b73ae5569acdfe3b10e25b722e6ea4b9c7a |
| G0 |63996/128/23680 |f26f9fc87a0ff90c0d4fdadfb64682fe740d02a347911c936b48586228b2fc56 |

No root-cause fix or physical acceptance is claimed until the target snapshot is
provided. T016 stays open. No .ioc, main, MSP, driver configuration or vendor changes
in this diagnostic update, no flashing, motor operation or commit. Readout details
are in Tests/target/G0_PAIR_PROBE.md.

## T016 continuation 2026-11-02: G0 image for user's analyzer

The user reported a24MHz/8-channel clone analyzer and agreed to preparation of a
separate G0 image. Actual thresholds/time-base accuracy remain unknown. No assumed
physical measurement. Added Tests/target/robot_g0_pair_probe.h/.c, a reproducible
build_g0_pair_probe.py and G0_PAIR_PROBE.md with pin map/capture instructions.
Normal main and STM32 port have compile-gated calls only; test source is outside
normal CubeIDE source roots. Normal code has no probe state/functions or automatic
outputs. All generated main regions remain unchanged; hooks are inside USER CODE.

G0 uses the existing motorTask as its sole output owner and actual hardware module.
Manual arm key0x47303031 is required after physical motor-power removal. One fixed
nominal1s sequence covers DISABLED, forward20/40%, BRAKE/repeated BRAKE, reverse20/30%,
mixed wheels, final DISABLED; no repetition or arbitrary demand input. Invalid
configuration, cleared arm or detected scheduling delay prevents/revokes the run.
The poll/elapsed-time guards assume progress, not independent watchdog protection.
Optional run_fault=1 (captured at arm) causes actual non-returning fatal disable
after first left safe commit at the final BRAKE request. That hook is compile-gated
out of the normal STM32 port. Test states are not production READY or command
acceptance states; normal control remains INIT_DISABLED. No powered release.

Six new native tests pass against actual probe/hardware code: unarmed/invalid
configuration, complete one-shot and repeated-BRAKE continuity, explicit abort,
late-poll timeout, uint32 tick wrap, final first-commit fatal injection. Host halt
interception only observes actual core fatal inhibit/latch. Full CTest exit8:
50 PASS and8 previously unsupported control RED,58 total. Native /W4 /WX build
passes. Log Tests/build/t016-g0-ctest.log. No skips or failure inversion.

Builder recompiles every resolved source, no cached Debug object reuse and no
manual generated makefile edits:52 normal/53 G0 sources using bundled GCC13.3.1.
Both logs have zero warning/error diagnostic lines. An initial Windows .s/.S
filename alias caused source discovery to reject a duplicate; actual-filename
enumeration fixed it and the complete final builds PASS. Per-image manifests
record status, compiler, source/header/.ioc hashes and ELF identifiers.

| Image | text/data/bss bytes | ELF SHA256 |
|-------|---------------------|------------|
| normal |61124/128/23592 |fa41ebadf7fe2497f4f4976a1272b017c58bc184ebb83687125becdc577e34d6 |
| G0 pair probe |63356/128/23624 |c0ed30aeeaa7134d4570046e3a186a9e5b5e7e44560f6a5411cf019bb13e6999 |

Outputs are under Tests/build/g0-pair-probe/{normal,g0}/, ignored build artifacts.
nm verifies g0Probe/poll present in G0 and all probe state/functions absent from
normal. Builder never flashes a board. These are fresh CLI builds with CubeIDE
tools, not evidence of CubeIDE GUI regeneration. No .ioc/MSP/vendor changes or
commit. T016 remains open: target waveform timing, DWT operation, instrument
uncertainty, actual capture method/load and test execution are all unverified.

## T016: partial implementation; physical timing NOT RUN

Clarified public/private hardware contracts: whole-pair validation/copy is distinct
from physical TIM1/TIM3 commit timing and from future control-owned session/ticket
semantic acceptance. A successful return is not a measurement certificate.
No request/limit/STOP policy was changed. The1ms limit remains on actual signals.

Identified an implementation gap: normal commits are interruptible and could be
separated by a long preemption. Added an internal1000us execution guard covering
each pair's writes/commits and the final pre-enable check. It aborts with EN low
and COMMIT_FAILED on detected overrun; it cannot undo a late edge or prove the
physical requirement. No IRQ mask was added across timer commits. Fatal path
still directly inhibits all four EN without timing checks or waiting for commits.

STM32 timing uses DWT.CYCCNT: enable/check a live counter during hardware init,
preserve its count, no SWO/TPIU/pin-mux configuration. At168MHz1000us=168000 cycles.
No HAL tick dependency or busy wait. Unsigned subtraction requires stages shorter
than one full counter wrap (~25.6s). Debugger halts/stopped counter and longer stalls
are not covered; missing watchdog acceptance is not concealed by this guard.
Fault with a bad timing source still disables without consulting that source.

Six new host cases pass against actual robot_hardware.c:1000us total stage allowed,
1001us stage fails disabled, simulated long preemption after first commit aborts
before second, timing-source failure, one-wrap arithmetic, and real fatal inhibit
despite unusable timing/commit. Fake commit latencies are configurable; these are
model tests, not measured MCU delays. Prior hardware/control/encoder cases remain
at their respective acceptance boundaries. Full native C11 /W4 /WX build passes;
CTest exit8:44 PASS,8 intentional future-control RED,52 total.
Log Tests/build/t016-ctest.log. Hardware label now has21 passing cases.

ARM GCC13.3.1 compiled the two changed hardware sources with C11/Cortex-M4/hard-float
and -Wall -Wextra -Wpedantic -Werror, exit0/no diagnostics. Scratch integrated link
used these two objects plus T015 main/control and existing unchanged Debug objects:
exit0/no diagnostics. Not a fresh CubeIDE/vendor rebuild or physical DWT validation.
No main/.ioc/MSP pin/PWM setting changes; TIM6/LEFT_MOTOR_TEST=0 retained.

Prepared measurements/t016-g0.md with actual pin/channel map, per-stage tL/tR
definitions, uncertainty rule, transition/fault matrix and explicit UNRUN fields.
No physical trace was supplied or collected. Instrument availability was requested;
no answer/evidence is assumed. Current normal firmware stays INIT_DISABLED and
cannot stimulate these cases; a reviewed G0 test profile or later validated command
path is additionally required. No new automatic probe, production MOVE shortcut,
test-image flashing, board operation, motor run or commit was performed.

T016 remains unchecked. To complete it, record real captures and method/image/
instrument/load identity, check each applicable stage against <=1000us including
uncertainty, and verify fatal PD0–PD3 inhibit without waiting for the second timer.
Host traces and internal cycle timestamps cannot close that physical requirement.
T017 and later tasks were not advanced. Extension hooks file absent.

## T015: STOP/readiness and main integration

Added Core/Src/robot_control.c. Init creates INIT_DISABLED after caller-checked
hardware init. set_ready accepts INIT/READY only, confirms a disabled pair and
never enables outputs. It cannot release BRAKE; fault rejects readiness/STOP.
Semantic owner-only STOP accepts READY/DRIVE/BRAKE/LINK_DISABLED, rejects INIT
or invalid state, applies both zero-demand BRAKE outputs and commits the control
state only after hardware success. There is no brake-expiry timer. Repeated STOP
uses T014's idempotent hardware path. Hardware failure best-effort reinitializes
disabled hardware (inhibit first, no enable or fatal-latch clear), records a sticky
FAULT_DISABLED context and returns error, never accepted BRAKE. Hardware latch
also yields fault-disabled state. No MOVE/link/session dispatcher was added.

main.c changes stay within USER CODE. motorTask checks robot_hw_init then initializes
its sole-owned motorControl. It deliberately does NOT call set_ready: production
protection/link startup requirements are incomplete. Normal startup thus stays
INIT_DISABLED, with no STOP/MOVE or diagnostic output writer. Legacy direct PWM
auto-test function/loop removed; LEFT_MOTOR_TEST remains0 and a nonzero build is
rejected to prevent bypassing the control owner. Motor_Stop/LeftMotor_Stop remain
pre-scheduler boot inhibit helpers only. UART text now says disabled rather than
stopped; diagnostics read no mutable control context. Existing coherent debugger
publication includes encoderSnapshot.control under the same sequence/critical
section. Encoder acquisition and TIM6/maps/.ioc are unchanged. Full fault hooks
and checked startup/control-cycle coverage still belong to T019/T020.

The host adapter calls actual robot_control.c and robot_hardware.c with T014 fake
peripherals. Fixture DRIVE setup uses hardware apply plus explicit test-context
seeding; it is not a production MOVE API. Propulsion count observes actual fake
enable trace events. No duplicate MOVE/link/priority model exists. Per-case
capability guards keep unsupported scenarios registered and failing visibly.
Four original T012 cases now pass: boot/readiness, STOP before MOVE, STOP from
fixture DRIVE and repeated STOP. Five new cases pass: pre-ready STOP rejection,
readiness preserving BRAKE, value-copy snapshot independence, commit failure,
and rejection after a real hardware fatal latch (host halt intercepted).
The original mixed STOP/MOVE-before-ready, persistent link/expiry BRAKE, fresh MOVE,
invalid MOVE/STOP dispatch, fatal batch priority, STOP batch priority, expiry batch
priority and invalid-STOP/valid-MOVE cases remain RED. This avoids claiming unbuilt
event dispatch, CRC/session validation or lease handling from semantic STOP tests.

Native C11 MSVC /W4 /WX build succeeded. Full CTest exit8:38 PASS,8 explicit missing-
capability RED,46 total. Log Tests/build/t015-ctest.log. No skip/WILL_FAIL inversion.
ARM GCC13.3.1 compiled main, robot_control, robot_hardware and robot_hw_stm32 using
the project's Cortex-M4/hard-float includes/flags plus -Wall -Wextra -Werror, exit0.
An existing unused StartDefaultTask argument triggered the stricter first attempt;
added (void)argument within USER CODE and final compile passes without diagnostics.

An attempted CubeIDE headless import/build produced no output and was interrupted;
it is NOT a successful CubeIDE rebuild or automatic source-discovery check.
Fallback scratch link replaces main.o and any matching new modules in existing
Debug/objects.list with four newly compiled objects, keeping other Debug objects.
Link exit0/no diagnostics; Tests/build/t015-integrated.elf size text60844,data128,
bss23592,total84564. nm confirms reachable hardware/control init and motorControl.
SHA256:928544F8D6B0D2356D48AB683CEDC076598DA331B640342126CF4C6EF6A2B6BB.
This validates actual main call linkage, not fresh compilation of unchanged vendor
sources. CubeIDE Refresh/Build and later regeneration-survival remain to verify.
Static stack figures StartMotorTask32B/Encoder_CaptureAndPublish56B are not runtime
headroom evidence. Byte comparison after removing USER CODE blocks confirms all
generated portions of main.c unchanged. No new firmware/Debug makefile edits.
No .ioc/MSP/vendor changes, flashing, motor operation or commit. No physical STOP,
BRAKE current/thermal, <=100ms onset or <=1ms skew acceptance. Hooks file absent.

## T014: DISABLED/BRAKE hardware implementation

Added Core/Src/robot_hardware.c (shared staging), Core/Src/robot_hw_stm32.c (fixed STM32
port) and Core/Inc/robot_hardware_port.h (private link-time boundary). No .ioc,
generated source, HAL/vendor or generated build-file edits. main.c still uses its
prior stop functions: activation of this layer belongs to T015.

Whole-pair validation precedes normal writes: range, mode, enable/brake/error flags.
No clamping or partial acceptance. Init/changes inhibit PD0–PD3 with one guarded
BSRR reset, stage zero PWM and confirm both updates before enabling. BRAKE has
zero demand/applied PWM and EN high. Identical requests return without an inhibit
pulse, preserving repeated BRAKE. Low-level signed conversion supports safe BRAKE
exit/direction tests, mixed disabled/drive wheels and +/-100% = ARR+1, never opposing
duty or reverse-drive braking. This is not the completed T032 production MOVE path.

Target port checks baseline clocks, AF/modes, TIM1/3 PSC/ARR, up-count PWM1 preload,
channel enables, TIM1 MOE/RCR, no update IRQ/DMA consumer or external slave clock,
and update permissions. TIM1 PE9/PE11, TIM3 PB0/PB1, PD0–PD3 and10kHz are preserved.
Commit clears UIF, issues EGR.UG, uses DSB and requires UIF observation; CCR readback
is not proof of shadow transfer. There is no polling loop or tick/scheduler wait.
Unconfirmed commit/config failure inhibits both and invalidates initialization.
UG resets counter phase without changing PSC/ARR; real waveform/skew is unmeasured.

Latch recheck and one BSRR enable write use a short PRIMASK-preserving critical
section; timer commits are outside it. Minimal non-returning fatal primitive inhibits
EN first, latches/records reason, then halts. Init cannot clear the latch. Full
startup/CPU/assert hook coverage remains T019; it is not closed by this primitive.

Tests link actual robot_hardware.c with hardware_test_adapter.c fake port operations.
Pending CCR and per-timer applied PWM are separate; fixed100us fake update latency
is modeled output-effect time, not measurement. Fault injection calls actual
robot_hw_fatal_disable; only final port halt is intercepted by host setjmp/longjmp,
after real core inhibit/latch. No duplicated staging algorithm or fabricated traces.
Fixture seed uses real apply, then clears setup traces. All10 T013 cases pass.
Five additional cases pass: uninterrupted repeated BRAKE, commit failure, config
failure, mixed/full-scale wheels, invalid flags/null pair. Fatal cases also prove
init cannot clear the latch. An MSVC fixture warning about a returned struct's array
was corrected by using a named local; final C11 /W4 /WX build has no warnings.

Full CTest exit8:29 PASS,12 existing control cases RED at missing adapter,41 total.
Log Tests/build/t014-ctest.log. Bundled ARM GCC13.3.1 compiled both new sources as
C11/Cortex-M4/hard-float with -Wall -Wextra -Wpedantic -Werror and HAL/CMSIS includes:
exit0/no diagnostics. Scratch link with existing Debug objects and the two new ARM
objects forced init/apply/fatal symbols to survive GC. No generated makefile edits.
Tests/build/robot_hw_t014.elf linked: text61884,data128,bss23560; nm confirms core
functions/target commit. SHA256:
45287065E420E18018303AFDCB2829DE85186FEE92A9E46F4A6F75879BC3A0A5.
This is link compatibility, not fresh CubeIDE discovery/regeneration or main calls.
Refresh/build inclusion remains to verify in T015.

IOC/main/MSP hashes unchanged from T009/T008:
32DAC84949D48F18AE4C4105F71108D78977117A90A12D99189F5E96E90E5ECB,
D2F10981B99AC9309F177E3453616F964D7239768E0DB2E4BF302EC07BE4F8AF,
D79A96DAB7941A734CE675BA64929D792FAB97DDC39F4C88A2119C542FE941FF.
LEFT_MOTOR_TEST=0/TIM6 preserved. No board access, flashing, motor run or commit.
No real current/thermal/braking, update latency or1ms physical skew acceptance;
T016/T017 and powered release gates remain open. Extension hooks file absent.

## T013: hardware brake/staging tests (test-first)

Added Tests/test_hw_brake.c and host-only support/hardware_test_adapter.h plus
the explicit missing adapter. The observation boundary records bounded event traces
with wheel, output-effect timestamp in microseconds and fake pending/applied PWM/EN
snapshots. Capacity overflow fails validation; timestamps describe model output
effects, not merely CCR writes. Left EN mask is PD2/3 (12), right PD0/1 (3).
No physical timing measurements or production hardware logic exists in the adapter.

Two executed model checks pass: pending CCR zero leaves previously applied PWM
unchanged until fake commit; trace-oracle boundaries accept1000us and reject1001us
across uint32 wrap. Deliberately unsafe observations (commit before inhibit,
opposing outputs, enable while pending/applied disagree, fatal with EN still high,
trace overflow) are rejected. These checks validate the harness/oracle only.

Eight compile-checked implementation scenarios remain RED at the explicit missing
adapter guard: entry to BRAKE (inhibit, safe low commit, enable), exit from BRAKE,
forward/reverse transition, fatal before enable, fatal between first/second timer
safe commits, <=1000us per-wheel inhibit/commit/enable stage skew, DISABLED inhibit
before writes, invalid pair with no output mutation. Assertions inspect intermediate
observations and final fake states; a pending zero alone cannot satisfy committed low.
For injected fatal after first safe commit, the model requires all EN Low in the
fatal event before waiting for the second timer, with no later enable.
Same-model-timestamp inhibit represents immediate priority handling, not a new
physical zero-latency requirement or a measured deadline.

CMake native C11 /W4 /WX build succeeded without warnings (MSVC19.44).
Full CTest exit8:16 PASS (14 prior +2 model),20 expected RED (12 control +8 hardware),
36 total. Log Tests/build/t013-ctest.log. No WILL_FAIL/skip/DISABLED inversion.
Future ROBOT_HARDWARE_TEST_ADAPTER must invoke real hardware code and capture fake
peripheral operations; no fabricated good traces or duplicated staging algorithm.
Actual adapter work begins T014; fatal handling is T019 and physical skew validation
remains T016/T017 and later powered checks. Scenario bodies not yet executed against
production are not acceptance evidence. No Core/.ioc/vendor/firmware-target changes,
board operation, flashing, motor run or commit. Extension hooks file absent.

## T012: STOP and control-state scenarios (test-first RED)

Added Tests/test_control_stop.c with12 named scenarios: boot disabled/readiness,
STOP and MOVE rejection before readiness, STOP before first MOVE, STOP from fixture
DRIVE,20 repeated STOPs without observed propulsion application, persistent BRAKE
through elapsed fake time/link loss/expiry/reconnect, rejection of stale MOVE and
exit on fresh MOVE, invalid input preserving control and fake outputs, fatal priority,
STOP priority over expiry/MOVE, expiry over MOVE, and invalid STOP not masking MOVE.
Assertions cover both wheel modes/demands/enable/brake/fault, applied fake PWM and
all four fake EN bits. Intermediate electrical timing/pulse traces belong to T013,
not an inference from final state or a propulsion-application counter.

Test-only support/control_test_adapter.h describes fixture state, semantic event
batches and an observed drive-application count. DRIVE seeding is restricted to
the host fixture: no production MOVE endpoint or firmware hook was added. Batch
valid/fresh flags express semantic preconditions; they do not test CRC/session/
ticket parsing or actual lease deadlines. Those checks remain later tasks.
The missing adapter contains no control algorithm and returns unavailable.
Each scenario fails visibly before its body with an explicit missing-adapter RED
message; there is no WILL_FAIL, DISABLED or skip-return-code inversion.

CMake adds control_stop_tests under strict C11 /W4 /WX (MSVC19.44), links only the
host fake and registers12 control_stop-labelled tests. Build succeeded without
warnings. Full CTest exit8:14 existing tests pass and12 new tests fail at the
missing-adapter guard,26 total. Log: Tests/build/t012-ctest.log (ignored output).
Scenario bodies are compile-checked, not yet runtime-validated against production.

Future ROBOT_CONTROL_TEST_ADAPTER must wrap actual production control code and
observe actual fake hardware calls; never implement a second state machine in the
adapter. STOP/readiness starts T015; priority/link/fresh-MOVE paths require later
T019/T020/T030/T032 implementation. A future test fatal boundary must observe real
fatal handling safely (e.g. isolated process/test hook), not replace it with a
returning reference algorithm. Partial support must remain visibly failing.
No Core source/header, .ioc, vendor file or firmware build target was changed in
T012. No board access, flashing, motor run or commit. Extension hooks file absent.

## T011: hardware and control interfaces

Added Core/Inc/robot_hardware.h and robot_control.h with no HAL/RTOS dependencies.
Defined LEFT/RIGHT, DISABLED/FORWARD/REVERSE/BRAKE, int16 signed demand -100..100,
separate enable/brake requests and per-wheel fault reason, paired actuator state,
and INIT_DISABLED/READY_DISABLED/DRIVE/BRAKE/LINK_DISABLED/FAULT_DISABLED.
The headers declare owner-only hardware init/pair apply, read-only fatal latch
query and non-returning priority fatal disable; there is no normal latch-clear API.
Control declarations cover init, readiness, semantic STOP and owner-side state copy.
RobotDriveDemand defines the future pair command representation; no unvalidated
production MOVE dispatcher is introduced in this task.

Contract comments specify whole-pair validation before writes, rejection without
clamping, zero-demand DISABLED versus explicit persistent BRAKE, inhibit/commit
before enable, atomic fatal rechecks, all four EN PD0–PD3 priority inhibit, and
physical stage skew <=1000us without waiting for pair synchronization on fatal.
One control task owns normal outputs; semantic STOP requires the later session/
sequence dispatcher validation. No transport/diagnostic writer or unsafe shortcut.
INIT/readiness never enable outputs; STOP rejects before ready or in fault and
remains BRAKE across link loss/expiry/reconnect. State copy requires owner context
and caller-provided synchronization before cross-task publication.

Validation: ignored scratch translation unit Tests/build/t011_headers.c includes
both headers (including repeat inclusion), creates their types and references the
declared ordinary functions. Static assertions check two wheels and zero-init
disabled states. Bundled ARM GCC13.3.1 compiled it with -std=c11 -mcpu=cortex-m4
-mthumb -Wall -Wextra -Wpedantic -Werror -ICore/Inc, exit0, no diagnostics.
Compile only: unresolved future functions are deliberately not linked or stubbed.
No behavioral tests are claimed for declarations. T012/T013 will supply STOP/
hardware scenarios before T014/T015 implementation; fatal implementation is T019.
No generated source, .ioc, motor output, firmware behavior or existing test target
was changed. No flashing, motor run or commit. Extension hooks file absent.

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

## T016: raw G0 trace analysis 2026-12-13

Input: the two user captures in Git-root LogicAnaliz/ (Session 11 = normal run,
Session 12 = fault run), 2 MS/s (0.5 us per sample, read from meta.json), all 8
channels. Channel wiring confirmed by the user: D0 PE9, D1 PE11, D2 PB0, D3 PB1,
D4 PD2, D5 PD3, D6 PD0, D7 PD1. File SHA256 values are in measurements/t016-g0.md.

Method: new script Robot_v2/Tools/sal_t016.py decodes the .sal files directly.
Self-check: decoded run lengths fill every stored block exactly on all channels of
both files. The script was run on both files; full per-step table in
measurements/t016-g0.md.

Results:
- Paired PWM changes (left TIM1 vs right TIM3, first pulse of the new width):
  Session 11: 7.0, 7.0, 7.0, 7.5, 7.0 us; Session 12: 7.0, 7.5, 7.5, 7.0, 7.0 us.
  Worst 7.5 us + 0.5 us resolution = 8 us, against a 1000 us limit.
- EN: left and right pairs switch in the same sample in every step (< 0.5 us).
- New PWM is on the pins 5-12 us before EN goes High; EN goes Low for 19-36 us
  before each mode change (designed inhibit -> commit -> enable order).
- Forward/reverse of one wheel never High together (0 us) in both runs.
- Repeated identical BRAKE: no edge on any channel.
- One-wheel step (left 20%, right DISABLED): shared inhibit, only left re-enabled.
- Fault run step 10: all four EN Low at 3.945292 s and Low for 6.1 s to capture end,
  no PWM afterwards, no re-enable.

Not covered: fault-origin-to-EN-Low latency (EN was already Low from the normal
inhibit before the fault hook ran), target staging-overrun injection, right-first
commit order, CPU load variation, powered operation. Flashed ELF hash and analyzer
threshold were not recorded. The T016 checkbox is left to the project owner.

Repeat 2026-12-13 with a known image (Sessions 21 normal / 22 fault): G0 image rebuilt
by build_g0_pair_probe.py (manifest PASS), SHA256 9ad3a73841982d6735ed2ca098ece34cb2d5e8b813f17b14a4f02098c5570d06,
with IWDG and the 512-word USBH stack. Flashed by the user through the "Robot_v2 G0
Probe" launch (program path = that file; download and verify complete); file hash
unchanged after the captures. Debugger "Suspend watchdog counters while halted" = Enable.
- Paired PWM differences 7.0-7.5 us in both runs; EN left/right in the same sample;
  EN pairs always together; 0 us forward/reverse overlap.
- Fault run: all EN Low at step 10 inhibit (4.524568 s); 70.2 ms later the IWDG resets
  the MCU (all lines High for 2.4-2.9 ms, then all Low to capture end). The halted
  fatal path stops IWDG refresh, as designed. After the reset g0Probe reads all zero.
- Observation: all 8 lines, including all EN, read High during MCU reset and before GPIO set-up
  (Session 21 start, Session 22 start and after the IWDG reset). Probably floating pins
  read as High by the analyzer. The user confirmed that the High lasted until Resume
  (MCU stopped before MX_GPIO_Init), and that the analyzer is the only load on these
  lines. Driver modules measured unpowered: all four EN inputs about 26 kOhm to GND and
  open to VCC (pull-down on the module), so an undriven EN stays Low at the driver.
  Optional final check: about 0 V on EN with module logic power on, before Resume.
- Tools/sal_t016.py now reports these start-up windows separately and excludes them
  from the overlap and EN-pair checks; the earlier Session 11/12 results are unchanged.

## T023: fault-injection test image (preparation) 2026-12-13

Why the previous draft was replaced: it skipped one IWDG refresh. The control cycle is
10 ms and the IWDG (prescaler 32, reload 79) needs at least about 54 ms without a
refresh, so the next normal refresh always came in time: no reset was possible.

What exists now:
- Tests/target/robot_fault_injection.{h,c}: scenarios 1 healthy DISABLED (5 s, must
  not reset), 2 motor-task freeze, 3 IRQ-off hang, 4 missing refresh (feeding stops for
  good), 5 detected fatal fault. 2-5 start while the G0 probe drives (EN High).
  Marker PE7 rises right after the last refresh (2-4) or right before the fatal call (5).
  The G0 probe staging fault (run_fault=1) also raises PE7 after the left commit.
- Tests/target/robot_fault_injection_stm32.c: PE7 output, task freeze (osDelay loop),
  IRQ-off spin. PE0 was not used: the Discovery accelerometer interrupt drives it.
- main.c (USER CODE, ROBOT_FAULT_INJECT=1 only): robot_fault_inject_cycle_end()
  replaces robot_hw_wdg_refresh(). Normal path unchanged.
- Host: Tests/test_fault_injection.c, 10 cases (label fault_inject). They check the
  order refresh -> PE7 -> hang, no refresh after the trigger, EN = 15 when the hang
  starts, and that after a detected or staging fault only the EN inhibit and the halt
  follow (no further timer commit, no enable). The fake port now counts watchdog
  refreshes; test_control_faults.c checks the count (fed in DISABLED/BRAKE, not after
  fatal). Host suite 87/87 PASS (MSVC, /W4 /WX).
- Builder profile fi: Tests/build/g0-pair-probe/fi/Robot_v2_FAULT_INJECT.elf, manifest
  PASS, SHA256 53f619c29104b3b7431f561f6b11ccecd8e1577957d0ab2b6071345916448496.
  Exclusion checks: normal image has no g0/fault-injection symbol, G0 image has no
  fault-injection symbol. Rebuilt in the same run: normal 9fe0cc34..., G0 48585b90...
  (the G0 file measured in T016, 9ad3a738..., was overwritten by this rebuild).
  Stack use of the new functions <= 16 bytes each (-fstack-usage).
- Launch "Robot_v2 Fault Inject" (copy of the G0 Probe launch, program path changed).
  Board procedure: Tests/target/FAULT_INJECTION.md. No .cproject configuration added.

Not done here (T024, needs the board): any timing. Real values of PE7 -> all EN Low
(<= 200 ms for 2-4, <= 100 ms for 5), healthy DISABLED without reset, LSI min/max.
32/79 stays a candidate until those measurements.

## T031: session and MOVE/STOP tests (test-first) 2026-12-15

Done before T030, as agreed with the owner (tests first). The T029 parser interface
(RobotLinkFrame) is frozen and used as the input type. The T030 interface is not written
yet, so the tests talk to it only through a new boundary:
- Tests/support/session_test_adapter.h: init with boot ID (NULL = RNG failed), ready,
  push checked frame (returns false when not taken), one control cycle at a time, inject
  fatal fault, link loss. Replies (OFFER, OPENED, GRANT, ACK, ERR) are values, not text.
  ERR is optional in the contract, so no test requires it; tests check "no ACK/GRANT/
  OPENED and nothing changed" instead.
- Tests/support/session_test_adapter_missing.c: RED placeholder (does nothing).
  CMake cache variable ROBOT_SESSION_TEST_ADAPTER; T030 adds session_test_adapter.c.
- Tests/support/session_test_steps.c/.h: shared steps (open_session, get_ticket,
  move_acked, test clock, reply search). Control and fake hardware come from the existing
  control test rig (ControlTestRig), so the hardware-failure switch is the same one.

Cases, test_link_sessions.c (21): handshake (no motor effect), RNG failure keeps link
closed, OPEN needs this boot ID + offered peer ID + offered ticket, open ticket one use,
open ticket 100 ms ok / 101 ms refused, newest offer only, new session number larger and
old session dead, old boot ID refused, movement ticket one use, 100/101 ms, newest grant
only, unseen ticket, MOVE delayed 101 ms in the queue, STOP cancels earlier tickets,
sequence (0 refused, repeat/lower refused, gaps ok), refused MOVE uses up neither ticket
nor sequence, only an accepted MOVE extends the 500 ms (refused MOVE/TICKET/HELLO do not),
new OPEN stops DRIVE / keeps BRAKE, after link loss motion needs a new session, MOVE split
across two control cycles through the real T029 parser (received_ms = LF time).

Cases, test_control_move.c (13): -100/0/+100 on each wheel and sign mixes with ACK fields,
MOVE 0 0 = both wheels off (also from BRAKE), lease counted from the accepting cycle not
from frame arrival (499 ms drive, 500 ms off), one wheel out of range refuses the whole
MOVE (other wheel unchanged, ticket and sequence not used up), hardware write failure ->
no ACK + FAULT_DISABLED, fatal fault before commit and while queued -> no ACK, no drive,
STOP brakes (also before any MOVE), STOP needs a new sequence, STOP wins over MOVE in the
same cycle in both orders (MOVE refused, its ticket invalid), wrong STOPs (old session,
old boot, repeated number) do not block a correct MOVE, STOP is taken when the MOVE queue
is full, only a fresh accepted MOVE leaves BRAKE (2 s of cycles, link loss, new session,
ticket, repeated STOP and refused MOVE keep it).

Choices the tests make where the contract is short (owner may change them):
- Link loss ends the session: a new OPEN is needed (contract: "A reconnect requires new
  OPEN, ticket and MOVE for motion").
- The MOVE queue between tasks is bounded (a push is refused within 20 frames); STOP has
  its own place and is always taken.
- Control checks -100..100 again even though the parser already does.
- MOVE 0 0 from BRAKE is a valid MOVE and turns the wheels off (contract: both-zero MOVE
  disables; a new valid MOVE may leave BRAKE).
- A new OPEN gives a larger session number (tasks.md: monotonic session).
Not covered here: uint64 session/sequence/ticket overflow (needs counter seeding; T030
must still refuse wrap), the 4 events per cycle limit, ERR codes.

Results: host build /W4 /WX clean; 109 old tests PASS; 34 new tests fail with the
intentional RED message. No firmware file changed, images not rebuilt.
Limit: the tests are compiled but have never run against a real implementation, so a
mistake in a test can only show up in T030. They are reviewed there before any test is
changed, and a test change must be explained in this file.

## T043: load measurement, host part 2026-12-24

New test image Measure (ROBOT_LOAD_MEASURE=1): the normal firmware plus counters in the variable
loadMeasure. New bench command load-check: 30 s of MOVE 10 -10 / -10 10 and STOP every 100 ms with
15 HELLO frames between them. Guide: Tests/target/LOAD_MEASURE.md.

- Host 206/206 PASS (10 new load_measure tests), Python 60/60 PASS (8 new).
- normal, g0, fi and lm build without warnings. The normal .bin is byte for byte the same as
  before T043. The normal ELF hash changed (5fc6b6fa9880...), because main.c has more lines.
  lm image SHA256: eec0cfe950af... (first board runs), 79b36770d045... (with line counters).
- load-check on the simulator for 30 s: 3 of 4. The OFFER limit check fails there, because
  simulator time runs faster than real time. This is not a result for the board.
- **Fixed data: 7200 bytes, over the plan.md budget of 4 KiB (4096). FAIL.** Counted with nm in the
  normal image, without stacks, HAL handles, the RTOS and libraries. Largest parts: linkService
  3112, rx_queue 2572 (2048 of it are the arrival times of 512 bytes), tx_queue 1036. All static
  RAM of the image is about 28 KB of the 128 KB main RAM, and it already includes the 15360-byte
  RTOS heap. The owner must decide: change the budget or make the buffers smaller.
- Watchdog (T024) and TIM1/TIM3 skew (T016) were measured before and are not repeated.

### T043 board run 2026-12-24 (owner, Measure image, COM3, motor power off)

loadMeasure after load-check and link-check: ROBOT_LM_PASS, 9580 cycles (95.8 s).

| Value | Measured | Limit |
|---|---|---|
| Cycle period | 9987 to 10012 us | goal 10000 us |
| Longest work in one cycle | 1748 us, 0 cycles over the limit | 2000 us |
| Encoder sample gap | 10 ms | 20 ms |
| Telemetry gap on the board / on the PC | 100 ms / 170 ms | 200 ms |
| RX overflows, UART errors, refused commands, dropped ACKs | 0 | 0 |
| RTOS heap, smallest free part | 12568 of 15360 B | 2048 B |
| Smallest free stack: IDLE / defaultTask / Tmr Svc | 82 % / 71 % / 84 % (420 of 512, 368 of 512, 864 of 1024 B) | 25 % |
| Smallest free stack: motorTask | 58 % (1208 of 2048 B, measured in the last run after the fix) | 25 % |

- load-check 4/4: 300 commands, slowest ACK 51.0 ms; 326 telemetry sets, none lost.
- link-check 7/7: round trip 22.6 / 26.7 / 42.6 ms (min / median / max); burst 8 of 8.
- Only about 13 % of the 2 ms work limit is left. Measure again before adding work to this cycle.
- **Open: 35 of 4500 HELLO frames are not explained.** 361 OFFER replies plus 4104 counted drops
  give 4465. The firmware has no counter for lines with a wrong CRC, so such a loss is not visible.
  No MOVE or STOP was lost. load-check now counts lost HELLO frames by the ticket numbers. On the
  simulator all 4500 arrive.
  Two more board runs confirmed the loss: 4448 and 4436 of 4500 taken (52 and 64 lost). All 300
  commands of each run got their ACK. The cause is not known yet. The Measure image now also counts
  bytes and lines and keeps the text of broken lines, to show whether bytes are lost or changed.
- An earlier run was not used: the serial port failed during it, and Serial Monitor then held COM3.

### T043: firmware error found and fixed 2026-12-24

**New HELLO, OPEN, MOVE and STOP frames could be refused as "too old".**

- Evidence from the board (image 79b36770d045...): load-check sent 4804 lines, the board received
  4805 lines (one more line of 51 bytes, not from this run's count), 0 broken lines, 0 UART errors.
  But only 4446 of 4500 HELLO frames were taken. So the frames were lost after the parser.
- Cause: the cycle reads its clock first and the UART a little later. When the last byte of a frame
  came after the next millisecond had started, received_ms was 1 ms later than now_ms. The
  unsigned subtraction gave 4294967295 ms, and the 100 ms age check in robot_session.c refused it.
- Effect: a refused MOVE or STOP gets no ACK. A refused STOP does not brake; without new MOVE frames
  the 500 ms lease still ends DRIVE. No MOVE or STOP was lost in the board runs, but nothing
  protected them.
- Fix: frame_is_too_old() in robot_session.c. A frame that ends up to 100 ms after the start of the
  cycle is new. The 100 ms limit for old frames did not change.
- Three new tests: HELLO, MOVE and STOP that end during the cycle, the same at the clock wrap, and
  100 / 101 ms old STOP. With the old code the first two FAIL, with the fix all PASS.
- After the fix: host 209/209, Python 60/60, all four images without warnings. New SHA256: normal
  7e6755bfb6ef..., lm 5c0e959d08d1....
- Fix verified on the board (owner, Measure image 5c0e959d08d1...): load-check 5/5, 4500 of 4500
  HELLO taken. 361 OFFER replies plus 4139 counted drops give exactly 4500. Slowest ACK 58.0 ms,
  longest telemetry gap on the PC 159 ms. Before the fix three counted runs lost 52, 64 and 54.
- loadMeasure of the same run: ROBOT_LM_PASS, 8357 cycles, longest work 1849 us, sample gap 10 ms,
  telemetry gap 100 ms, no UART errors, no broken lines, nothing refused. The board received exactly
  what was sent: 4804 lines, 248325 bytes. motorTask stack: 1208 of 2048 B never used (58 %).
- New normal image (SHA256 7e6755bfb6ef...) on the board: self-test 8/8, link-check 7/7,
  round trip 24.4 / 26.7 / 43.5 ms, burst 8 of 8.
- The work time has only about 8 % left to the 2 ms limit in this image (with the byte counters).
- Owner decision 2026-12-24: the fixed data budget in plan.md goes from 4 KiB to 8 KiB (8192 B).
  Measured 7200 B, so 992 B are left. The buffers stay as they are.
- T043 is complete.
- Longest work in this run: 1824 us. This image also counts bytes, so it is a little slower than the
  first one (1748 us).

## T042: full build and regeneration check 2026-12-24

Commit 6a49daa, clean working tree. Tools: CubeMX 6.16.0, FW_F4 V1.28.3, Arm GCC 13.3.1
(13.3.rel1.20250523), CMake 4.0.1, Ninja 1.13.1, MSVC 19.44.35221, Python 3.14.0.

- Host tests, new empty build folder: no warnings, 196/196 PASS. Python 52/52 PASS.
- Firmware from zero (build_g0_pair_probe.py): normal, g0 and fi PASS, no warnings. The SHA256
  values are the same as in the section about the move to CMake: f4a2b7c57dbc... (normal),
  ab83a441494f... (g0), 385304d885b4... (fi). Normal image: text 47476, data 16, bss 28016 B.
- Regeneration: done by the owner on commit 28d3435 the same day. Only .mxproject changed. No
  firmware source changed after that, and the image SHA256 is still the same.
- Sources: all .c files in Core/Src are compiled, each once, with one startup file. No test file
  is in the normal image. Functions of every robot module are in the image. The linker removed two
  that nobody calls: robot_control_copy_state and robot_link_board_dropped_frames.
- USER CODE: 144 blocks in Core/ are the same as in 842d059, the last CubeIDE commit. The only new
  file is freertos_debug.c. Drivers/, Middlewares/ and Core/Startup/ did not change.
- Debug/ (old CubeIDE output, ignored by git) was not touched. The CMake build is in build/Debug/.

Errors: none. Not run in this task: the board (the same normal image passed self-test 8/8 the
same day) and GitHub CI for the commits after pull request 1. CI runs only for pull requests
and pushes to main.

## G1 limits in the bench tool 2026-12-24

motor_bench.py move now refuses more than 20 % per wheel or 2000 ms before it opens the port.
--above-g1-limits switches this off; the hard limits (100 %, 10000 ms) stay. 5 new Python tests,
52 in total, all PASS; host 196/196 PASS. Rule-break check: 5 changes, all caught (no sign
handling, right wheel ignored, 20 % refused, wrong time limit, check removed). Tried on the link
simulator only, not on the board. Firmware not changed.

## Firmware build moved from CubeIDE to CMake 2026-12-24

Base commit 842d059, branch build/cmake-ci. Robot logic (.c/.h) was not changed. The only new
firmware file is Core/Src/freertos_debug.c: one constant that the debugger needs.

CubeMX 6.16.0 (owner): Toolchain changed to CMake, code generated. git diff showed only
TargetToolchain and UnderRoot in the .ioc, plus .mxproject. Core/, Drivers/ and Middlewares/
did not change. The new startup file has the same code as the old one. Flash, RAM, CCMRAM,
heap and stack sizes in STM32F407XX_FLASH.ld are the same as before.

Built on Windows (GCC 13.3.1 from the STM32Cube extension), no warnings:
- Debug, G0, FaultInject with build_g0_pair_probe.py --profile all: PASS.
  normal f4a2b7c57dbc1056a47ca5ccbceb24374a5020668d7271da42390a1bd9ba54e4
  g0 ab83a441494f7e5c41ef8afe1fcdb56528dc634a594bd1e12604a2a78dcaff57
  fi 385304d885b426a00827eba91bab355c3a5bcade56273c24b343179276af2195
- Release with build.ps1: builds. Do not use it on the board, its timing was never measured.
- Normal image: text 47476 B, the CubeIDE image had 47464 B. nm shows the same symbols with
  the same sizes. Only uxTopUsedPriority (4 B) is new.

Tests: host 196/196 PASS with CMake from the VS Code extension. On a copy with an unused
function added, both the builder and the CI build commands failed, as they must.

Board check by the owner, 2026-12-24, build/Debug/Robot_v2.elf:
- F5 in VS Code flashed the board and stopped in main (main.c line 257, screenshot).
  Device name STM32F407VG works. Two files were needed first: .settings/bundles.store.json
  and .settings/bundles-lock.store.json (list of ST debug tools, taken from Garden_mono).
- motor_bench.py --port COM3 self-test --no-motor-power: 8 of 8 PASS, same as before.
  The board was left in BRAKE.
- Owner report: the breakpoint in motorTask (main.c line 896) stops the program, motorTask is
  visible in the STM32Cube RTOS view, and LD4 blinks after the RESET button.

Second CubeMX generation (owner, 2026-12-24, on top of commit 28d3435): only .mxproject changed,
one block moved to another place. CMakeLists.txt, CMakePresets.json and USER CODE stayed the
same. All four presets were built again without warnings. The normal, g0 and fi images have
the same SHA256 as above.

GitHub CI, first run (2026-12-24, pull request 1, commit 0c319d7, run 51571755556): all green.
Debug, G0 and FaultInject built without warnings, no test code in the normal image, C tests
196/196, Python tests 47/47. The pull request was merged into 001-safe-motor-control.

Not checked yet: that a broken commit really turns CI red on GitHub. All board measurements above this date were made with
CubeIDE builds. Do not count them as measurements of the CMake build.

## T040: telemetry check 2026-12-17, board run 2026-12-24

Host part: suite 196/196 PASS (telemetry 17, link_service 21, bench tool 1 = Python 47/47).
Findings from the firmware code (Core/Src/robot_encoder.c, Core/Src/main.c):
- LEFT_ENCODER_HARDWARE_VERIFIED=false: robot_encoder_sample() returns before it stores the
  raw value, so ENC L always shows raw 0, capture 0, UNVERIFIED_HARDWARE. The left wheel can
  not be checked through telemetry until this flag is true. T010 already confirmed the left
  encoder by hand with the debugger (+1322 per forward turn).
- RIGHT/LEFT_ENCODER_RATE_VERIFIED=false: continuity is lost at the first sample and stays
  lost (continuity_lost is never cleared), so delta and position are never valid. Raw values
  are still stored. Hand rotation is therefore checked with raw values; delta/position wait
  for the rate proof (T046).
- The encoder flags are used only by the encoder module and telemetry; motor control does
  not read them.
Bench tool: `status` now ends with "Raw counter change while listening" per wheel: sum of
signed steps between sets with a valid capture (left 32-bit, right 16-bit wrap handled);
"unknown" with fewer than 2 valid sets, "INTERRUPTED" when a set without capture came in
between. Right also shows ~rev at ~1320; left "scale not set". 5 new Python tests; rule-break
check 6 changes, all caught (no wrap, wrong right width, no interrupt mark, no unknown, left
uses right scale, capture flag ignored).
Left encoder flag (owner decision 2026-12-17, based on T010): Core/Src/main.c USER CODE PD
LEFT_ENCODER_HARDWARE_VERIFIED false -> true, comment rewritten. Both RATE_VERIFIED stay false
(T046). Effect: ENC L stores raw values and shows capture 1, continuity 0, RATE_BOUND (as the
right wheel). Motor control does not read these flags. ARM builds (build_g0_pair_probe.py
--profile all): normal 27f5c2ad544e..., g0 d4ebead98880..., fi 2b4057d4995061... all PASS.
Host tests do not compile main.c (unchanged 196/196). The board must be rebuilt and flashed
with the normal image (CubeIDE 'Robot_v2 Debug') before the hand-rotation run.

Board run 2026-12-24 (owner, motor power disconnected, CMake Debug image). Command:
motor_bench.py --port COM3 status --listen-ms 30000 --print-every 20, one turn by hand each time.

| Run | Left raw change | Right raw change | Expected |
|-----|-----------------|------------------|----------|
| Left forward | +1320 | 0 | about +1322 / 0 |
| Left back | -1313 | 0 | about -1322 / 0 |
| Right forward | 0 | -1304 | 0 / about -1320 |
| Right back | 0 | +1309 | 0 / about +1320 |
| Both forward | +1325 | -1314 | about +1322 / -1320 |

Signs are correct and the wheels do not affect each other. The largest difference is 16 counts
(about 4 degrees of the wheel), which is normal for turning by hand.
Delays: the reported longest time between complete sets was 112-126 ms (limit 200 ms), no missing
snapshot IDs, no restarts, no unavailable status. One broken line at the start of a run is
normal: the tool starts to listen in the middle of a line.
Status unavailable: seen for real once. The board sent nothing for 3 s and the tool reported
STATUS UNAVAILABLE and no movement values. The cause was not proven. Probably the program was not
running after a debug session. After the board started again, 30 s of listening with five port
openings showed one boot ID and no gap above 0.13 s.
Delta and position stay CONTINUITY_INVALID (RATE_BOUND) until the rate proof in T046.
Because telemetry confirmed the left wheel, motor_bench.py now uses its own left scale ~1322.

## T039: passive status in the bench tool 2026-12-17

Tools/motor_bench.py, command `status` (and `stop --observe-ms`):
- Passive: sends nothing, so it never opens, takes over or replaces a session. It can watch
  while another peer drives.
- Joins STATE, ENC L and ENC R into one set only when boot ID and snapshot ID are the same.
  A line of another snapshot throws the unfinished set away (counted "incomplete"). Lines
  with wrong fields are counted and never used.
- 200 ms (local clock) without a complete set: prints "STATUS UNAVAILABLE" once per outage
  and "Status available again" after the next set. Exit code 1 when this happened or no set
  came. Summary: complete/incomplete sets, bad lines, missing snapshot IDs (wrap
  4294967295 -> 0 is not a gap), board restarts (new boot ID), longest gap.
- Encoder quality per wheel: NO_SAMPLE (age 4294967295), CAPTURE_INVALID, STALE (age
  > 100 ms), CONTINUITY_INVALID, OK. Only OK shows delta, position and turns; all others
  show "movement unknown", never 0.
- Scale: right ~1320 counts per output turn (T010, approximate) gives "~N.NN rev"; left
  always "rev unknown" (not measured on its own; the right value is not used for it).
- STATE line: session "none" for 0, command age "none" for 4294967295. The legend says
  that STATE/modes are the requested electrical output and BRAKE does not prove standstill.
- `--print-every N` (1..100) prints only every N-th set, for long hand-rotation runs.
- While waiting for replies, STATE/ENC can go to an optional TelemetryMonitor
  (BenchLink.telemetry_monitor); used by the simulator test.
Tests (Tools/test_motor_bench.py, 20 new, 42 total): 10 sets/s shown and nothing written to
the port; different snapshot IDs and same ID with a new boot ID not joined; missing line ->
set thrown away, 1 missing ID; 200 ms gap -> unavailable once and available again;
150 ms gap still available; silence from start -> unavailable; --print-every; bad
--print-every refused; right OK shows -2640 counts = ~-2.00 rev; left OK shows "rev
unknown"; NO_SAMPLE, CAPTURE_INVALID, STALE (101 ms), CONTINUITY_INVALID (RATE_BOUND, as on
the board today) all "movement unknown"; 100 ms still fresh; wrong fields refused; ID wrap
no gap; real firmware telemetry from link_sim gives complete sets with DRIVE and the open
session, simulator encoders NO_SAMPLE.
Rule-break check, 10 changes, all caught: no snapshot-ID split (3), delta shown for any
quality (5), stale limit 1000 ms (1), unavailable after 500 ms (1), left uses right scale
(1), no recovery (1), continuity ignored (1), no ID wrap (1), print-every ignored (1),
capture flag not strictly 0/1 (1). Tool restored (mutations only in a scratch copy).
Results: Python 42/42; host 196/196 PASS (C code unchanged).
Not done here: run on the board with wheels turned by hand (T040).

## T038: telemetry every 100 ms 2026-12-17

robot_link_service_cycle() now takes both encoders (read only) and has a step 5 after the
replies: every 100 ms (first set at once) take a snapshot with robot_telemetry_take() and
send STATE, ENC L, ENC R. Order inside one 10 ms cycle: errors, receive, session cycle
(STOP, lease, MOVE), replies, telemetry. So the ACK of a command always goes out before the
set of the same cycle, and the set already shows the new state.
Rules:
- whole sets only: the set is sent only if the TX queue has room for all of it (new board
  function robot_link_board_tx_free()); otherwise it waits for the next 10 ms cycle
  (counted in telemetry_waits) and keeps its snapshot ID. IDs go 0, 1, 2 ... and wrap.
- telemetry also without a session (passive watching, T039); no boot ID -> no telemetry.
- ACK: sent whenever it fits, no budget (the peer needs it to drive).
- OFFER and OPENED ("extra" replies): at most 1000 bytes per 1-second window, and only if
  after them room for one full set (480 B) stays free; otherwise dropped and counted in
  extra_replies_dropped. The peer just sends HELLO/OPEN again. A HELLO flood can therefore
  not push out ACKs or telemetry.
Plan deviation: T038 names robot_link.c; the sending lives in robot_link_service.c, which
already owns the replies and the TX queue use. Snapshot taken in motorTask only (see T037).
Budget: measured in the host test with MOVE every 100 ms and 10 sets per second: 3320 bytes
in one second (limit 6900 normal, 7900 total, UART 11520). Longest set 468 B -> at most
4680 B/s telemetry; ACK at 10 Hz well under 2100 B/s; extra <= 1000 B/s.
Fake UART board: keeps replies and "all lines" (with telemetry) separately, counts sent
bytes and can limit TX room. link_sim prints all lines (telemetry included).
Tools/motor_bench.py: while waiting for a reply, STATE/ENC lines are counted, not printed.
Tests: 9 new link service cases: 10 sets per second with right order, IDs and CRC;
telemetry without session (session 0); no boot ID -> nothing; ACK before STATE in the same
cycle and STATE shows DRIVE; too little room -> no line, next cycle full set with the same
ID; HELLO flood -> OFFER bytes <= 1000, drops counted, telemetry still every 100 ms; OFFER
waits when it would take the telemetry room; 2 s of 10 Hz MOVE -> <= 6900 B in the second
second, 10 ACK and 10 sets; ACK goes out with only 300 B room.
Rule-break check, 11 changes, all caught: telemetry before replies (1), period 50 ms (3),
no room check (1), ID not increased (1), ID increased while waiting (1), telemetry without
boot ID (1), no extra budget (1), no telemetry reserve (1), ACK budgeted (bench tool tests;
then the new C case ack_not_limited also catches it), budget never counted (1), only the
first line sent (4). Sources restored and compared.
Results: host 196/196 PASS; ARM normal f2bdde1ff085..., g0 c42df05c223e..., fi c67d3bb943d7...
all PASS. RAM: bss 28016 B (+656 B for the snapshot and its text in linkService).
Stack: telemetry path about 420 B (cycle 40 + send_telemetry 64 + format_set 48 +
write_state_line 80 + add_signed 48 + add_digits 64 + ...); the MOVE path (about 770 B)
stays the deepest; motorTask has 2048 B.
Note: Tests/build/.../robot_bench_stm32.o/.su are stale files from 2026-12-14 (no source,
not linked into any image).
Board run by the owner 2026-12-17 (motor power off, normal image, COM3 CP2102):
- `status --listen-ms 1000`: 30 valid lines, 0 broken; 10 complete sets, snapshot IDs
  200..209 without gaps, each STATE, ENC L, ENC R. STATE: session 0, READY_DISABLED, NONE,
  0 0, DISABLED DISABLED, last_seq 0, command_age 4294967295 (no MOVE yet) - as expected.
  ENC L: raw 0, age 4294967295, capture 0, continuity 0, UNVERIFIED_HARDWARE (left encoder
  hardware not verified, so no sample is accepted). ENC R: raw 0, delta 0, age 0, capture 1,
  continuity 0, RATE_BOUND (right rate bound not verified, so continuity stays invalid).
  Both match the documented encoder evidence state; wheels were not turned.
- `link-check --no-motor-power` with telemetry running: 7 of 7 PASS; round trip min 15.9,
  median 26.7, max 44.1 ms (T035 without telemetry: max 40.1 ms); burst 8/8; lease end
  closes the session.
Still open for T040: wheels turned by hand (signs, deltas), DRIVE/BRAKE seen in STATE during
MOVE, 200 ms "status unavailable" rule in the bench tool (T039).

## T037: telemetry snapshot code 2026-12-17

Core/Src/robot_telemetry.c (portable, no HAL):
- robot_telemetry_take(): plain value copy of control state and reason, both wheels'
  requested percent and mode, session and last sequence (0/0 when the session is closed),
  command age, both encoder records (raw, delta, position, age, capture/continuity flags,
  reason) and the link error counters (RX overflows, UART errors, refused frames, dropped
  replies; kept in the snapshot, not in the three lines).
- robot_telemetry_format_set(): STATE, ENC L, ENC R with CRC; 0 when there is no boot ID
  or a line does not fit, so a part of a set is never sent.
Synchronisation decision: no lock. Control, session, link counters and both encoders are
all changed only by motorTask, and the snapshot will be taken by motorTask itself (T038), so
nothing can change them during the copy and no 64-bit value can tear. Formatting reads only
the copy. The header states this rule; a snapshot from another task or an interrupt would
need a lock first. Positions since boot and the continuity flag stay separate fields.
Plan deviation: the snapshot API lives in robot_telemetry.c/.h, not in robot_control.c,
because it combines control, session, link and encoders; robot_control only got the flag
move_seen (true after the first MOVE above 0; command age = now - lease_accepted_ms).
A separate last_move_ms field was tried first and removed: it always equalled
lease_accepted_ms (a rule-break test could not tell them apart).
Shared line builder Core/Src/robot_line.c (+ .h): the T033 reply code moved there from
robot_link_service.c (same output; all link service and bench tests still pass), plus a
signed int64 writer that handles INT64_MIN. The T036 stub Tests/support/telemetry_stub.c
is deleted; the telemetry cases are no longer DISABLED.
Tests: test_telemetry.c now 17 cases (+ MOVE at tick 0 still counts, counters copied, line
builder gives 0 and writes nothing past its room when a line does not fit).
Rule-break check, 13 changes: closed session keeps numbers (1 test), wheels swapped (1),
counters not copied (1), delta written unsigned (2), right line says L (1), no boot ID check
(1), reason missing in STATE (3), INT64_MIN wrong (4), move_seen never set (3), MOVE 0 0
restarts age (1), no "line full" check (1, after the new test), age from lease time (removed
field, see above). Sources restored and compared.
Results: host 187/187 PASS; ARM normal 5bcf285aca2f..., g0 c460f498e6c3..., fi 56a30c72e913...
all PASS (-Wextra -Werror for robot_line.c and robot_telemetry.c). Stack (-fstack-usage):
robot_telemetry_format_set 48 + write_state_line 80 + robot_line_add_signed 48 +
add_digits 64 + add_char 16, about 260 B deepest; take 32 + copy_wheel 24.
Not done here (T038): calling take/format every 100 ms in motorTask, TX budget and priority,
board check. CubeIDE: run Project -> Build once so Debug/ knows the two new .c files.

## T036: telemetry tests (written before the code) 2026-12-17

New interface Core/Inc/robot_telemetry.h (portable, no HAL):
- robot_telemetry_take(): copies control state, session (0 when closed), last sequence,
  command age and both encoder records into one RobotTelemetrySnapshot value at now_ms.
- robot_telemetry_format_set(): writes the three lines STATE, ENC L, ENC R (contract
  order, each with *CRC and LF) into one buffer; NULL boot ID gives 0 bytes and writes
  nothing, so a part of a set is never produced.
Longest possible set: STATE 168 + ENC 150 + ENC 150 = 468 bytes (all widest values:
uint64 session/sequence, INT64_MIN delta/position, READY_DISABLED, CPU_FAULT, DISABLED,
UNVERIFIED_HARDWARE); with one optional CR per line 471 <= 480. Each line <= 256.
Longest ACK: well under 210 bytes with CR.

Tests/test_telemetry.c (label telemetry, 14 cases): STATE fields in order; ENC L/R
independent values and signs; CRC and 256-byte bound per line; same boot ID and snapshot ID
on all three lines, including 4294967295 and 0 after the wrap; largest set = 468 bytes;
INT64_MIN/INT64_MAX written in full; no boot ID -> nothing written; ACK <= 210 bytes;
take copies all values (real control, session and encoder code); a taken snapshot does not
change when control/session/encoders change later; closed session -> 0/0; command_age
"none" (4294967295) until a MOVE above 0, then counted from it, MOVE 0 0 does not restart it;
a 101 ms old sample shows age 101 and keeps its validity flags (the peer decides "stale");
BRAKE in STATE while ENC still shows the wheels' real delta (BRAKE is not standstill).
Red first: against Tests/support/telemetry_stub.c 11 of 14 fail; the 3 that pass are
true for an empty stub too (no boot ID -> nothing, closed session -> 0, ACK bound of the
existing T033 code). Against a throwaway sketch (scratchpad only, not in the project) all
14 pass, so the expectations can be met. The cases are registered with DISABLED TRUE, so
CTest shows "Not Run (Disabled)" instead of failing; T037/T038 replace the stub with
Core/Src/robot_telemetry.c and remove DISABLED.
Not here: "status unavailable after 200 ms without a complete set" is a rule for the bench
computer (T039, Python); no torn 64-bit values between tasks needs the board lock (T037)
and a board check (T040). command_age needs a new "last nonzero MOVE" record in
RobotControl (T037); lease_accepted_ms alone cannot tell "never" from "at tick 0".
Host: 170 tests PASS, 14 telemetry Not Run (Disabled).

## T035: link checks on the board 2026-12-17

Host part done: all 170 CTest cases PASS; the link suites (labels framing, session, move,
link_service, bench_tool) are 60 of them. Bench tool tests: 19 Python tests (link_sim used
for round trip, burst and self-test).

New bench command `link-check --no-motor-power [--with-reset]` (Tools/motor_bench.py):
1. Round trip: 50 x MOVE 0 0 -> ACK, timed on the PC (includes the USB-UART adapter).
   PASS if every MOVE got an ACK and the slowest took <= 100 ms (FR-004; the board applies
   the command in the same cycle in which it sends the ACK).
2. Burst: 8 MOVE 0 0 sent at once. The board may refuse some (4 inbox places per 10 ms
   cycle, 512-byte RX queue). PASS if each ACK is for a number that was sent, numbers only
   rise, the state is READY_DISABLED, and the link answers afterwards.
3. Lease: MOVE 10 0 -> DRIVE (left wheel; EN and PWM switch on, so the motor power must be
   off); after 400 ms a new MOVE is still taken (DRIVE); after 700 ms of silence the old
   session takes no MOVE (lease ended, session closed, no automatic restart); a new session
   is needed and its MOVE 0 0 gives READY_DISABLED.
4. With --with-reset: the owner presses RESET; the old session takes no MOVE and the new
   OFFER has a new boot ID.
Always ends with STOP (BRAKE).
Rule-break check of the new code: lease end not checked, no final STOP, new boot ID not
checked, missing ACKs allowed, burst numbers not checked - all 5 caught (two needed new
broken-board tests: same boot ID after reset, one skipped ACK, ACK for a number not sent).
In link_sim only round trip and burst can run, because simulator time moves only per line.

Board run by the owner 2026-12-17: motor power off, normal image ("Robot_v2 Debug"),
COM3 = CP2102 USB-UART adapter, 115200 baud.
`motor_bench.py --port COM3 link-check --no-motor-power --with-reset`: 9 of 9 PASS.
- Round trip MOVE 0 0 -> ACK, 50 times, measured on the PC: min 15.2 ms, median 26.4 ms,
  max 40.1 ms, 0 missing (limit 100 ms). The time includes the USB adapter (USB frames)
  and the wait for the next 10 ms board cycle; the board itself does not set it apart.
- Burst of 8 MOVE 0 0: ACK for all 8 (51..58), rising, READY_DISABLED; link fine after.
  At 115200 baud 8 frames (about 760 bytes) take about 66 ms on the wire, so they spread
  over about 7 board cycles and the 4-per-cycle inbox limit was not reached. That limit is
  shown only by the host test service_fifth_frame_refused, not on the board.
- Lease: MOVE 10 0 -> DRIVE; after 400 ms still DRIVE; after 700 ms of silence the old
  session takes no MOVE (lease ended, session closed, no automatic restart); new session
  MOVE 0 0 -> READY_DISABLED.
- Reset (owner pressed RESET): old session takes no MOVE; new boot ID.
- Ended with STOP -> ACK BRAKE.
Access limits recorded: only one peer at a time can hold the session (a new OPEN ends the
old one); the board accepts link frames only on USART2 PA2/PA3; the link stays closed in the
G0 Probe and Fault Inject test images; status/telemetry output does not exist yet (T036-T038).
T035 COMPLETE for the link part. Still open elsewhere (SC-002, electrical, needs a logic
analyser or scope): STOP -> brake start <= 100 ms, fatal -> disable <= 100 ms, lease end ->
EN low <= 600 ms on the pins; behaviour under real UART errors and USB saturation (SC-007);
motorTask stack high-water mark.
Not covered by link-check (needs a logic analyser or scope on the pins): STOP -> brake start
<= 100 ms, fatal -> disable <= 100 ms, lease end -> EN low <= 600 ms measured electrically
(SC-002); link-check sees the lease end only as the closed session, between 400 and 700 ms.

## T034: bench tool on the PC 2026-12-16

Tools/motor_bench.py (Python 3, pyserial only for a real port; Tools/requirements.txt).
Commands: status (listen only, never sends, so it never takes a session), open, move
(--left/--right -100..100, --duration-ms 1..10000, MOVE every 100 ms, always ends with STOP,
also after Ctrl+C or an error), stop (--observe-ms), self-test (refused without
--no-motor-power; sends only MOVE 0 0). Arguments are checked before the port is opened.
Safety rules: only the newest command is sent; the tool waits for the ACK of one MOVE
(at most 100 ms) before the next, so MOVE frames never pile up. Each MOVE/STOP takes a new,
higher sequence number, also when no ACK came. After 3 MOVE frames in a row without ACK the
tool gives up and sends STOP. Late ACKs of older numbers are printed and ignored. After STOP
the tool prints that the wheels stay braked and that an ACK does not prove standstill.
Received lines are checked like the firmware does (LF, optional CR, *CRC 8 uppercase hex,
ASCII, single spaces, at most 256 bytes); longer lines are thrown away up to their LF.
self-test (8 checks): open session; wrong CRC gets no ACK; MOVE 0 0 -> READY_DISABLED;
repeated sequence refused; wrong boot ID refused; STOP -> BRAKE; MOVE older than STOP
refused; new OPEN gives a higher session.

Tests/link_sim.c: a PC program built from the real firmware link code
(robot_link_service.c, robot_session.c, robot_link.c, robot_control.c, robot_hardware.c)
with the fake UART board and fake motor hardware. One input line = one 10 ms cycle, so time
does not run in real time and the lease is not checked there. The tool reaches it with
--sim PATH. Fake UART board: the receive buffer restarts at the front when it is empty, so a
long simulator run never fills it.

Tests: Tools/test_motor_bench.py, CTest bench_tool_tests (label bench_tool; CTest passes the
simulator path in ROBOT_LINK_SIM). 11 unit tests with a small fake board in Python (CRC check
value CBF43926, frame round trip, CR LF, bad frames, line reader, open, 10 Hz MOVE + final STOP
with rising numbers, giving up after 3 missed ACKs, status sends nothing, bad arguments
refused before the port opens) + 2 tests against link_sim (self-test 8/8 PASS; MOVE 30 -30 ->
DRIVE, MOVE 0 0 -> READY_DISABLED, STOP -> BRAKE). Deliberately broken tool code was caught:
no final STOP (2 tests), sequence number reused (3), no give-up after missed ACKs (1), CRC not
checked (1), status sends HELLO (1), move range not checked (1).
Results: host 170/170 PASS. Manual run against link_sim: self-test 8 of 8 PASS; move 10/0 for
250 ms gave 3 MOVE ACK DRIVE then STOP ACK BRAKE.

First board try 2026-12-17 (owner, COM3 = CP2102 adapter): self-test FAIL, no OFFER.
Cause found by reading the board over ST-LINK without halting it: the board ran the
Fault Inject test image (flash equal to Tests/build/g0-pair-probe/fi except 8 bytes), which
is built on the G0 probe image and keeps the link closed on purpose. USART2 had received
'V' (0x56) with overrun set and RX interrupt off, so the wiring PA3 <- adapter TX works.
Fix: flash the normal image (CubeIDE launch "Robot_v2 Debug"). The tool's no-OFFER message
now names this cause first.
Second board try 2026-12-17 (owner, motor power off, COM3 = CP2102 adapter, wiring
adapter TX -> PA3, RX <- PA2): normal image flashed with the CubeIDE launch "Robot_v2 Debug".
Board flash read back over ST-LINK without halting: equal to Debug/Robot_v2.elf (built
2026-12-17 19:18, objcopy SHA256 c1f6a9d4637d...) except 8 bytes at 0x08000188..0x0800018F,
the unused gap between the vector table and .text (0x00 in the file, 0xFF in erased flash).
`motor_bench.py --port COM3 self-test --no-motor-power`: 8 of 8 PASS (HELLO/OFFER/OPEN/OPENED;
wrong CRC no ACK; MOVE 0 0 -> READY_DISABLED; repeated sequence no ACK; wrong boot ID no ACK;
STOP -> BRAKE; MOVE older than STOP no ACK; new OPEN gives higher session). This is the first
real UART round trip with the firmware link. It shows protocol behaviour only: no speed above
0 was sent, and nothing was measured on pins or with a scope.
Still open for T035: MOVE with speed above 0 and EN/PWM checked on pins (motor power off),
STOP -> BRAKE start <=100 ms and lease end -> EN low <=600 ms measured with a logic analyser
or scope, bursts and real UART errors, motorTask stack high-water mark.
Not done (T035, board, motor power off): run against the real board through a USB-UART
adapter (3.3 V, TX -> PA3, RX <- PA2, common ground); real timing of ACKs; status shows no
frames yet because the firmware sends no telemetry (T036-T038).

## T033: bench link in the firmware 2026-12-16

New portable module Core/Src/robot_link_service.c (+ .h), no HAL. motorTask calls
robot_link_service_cycle() once per 10 ms cycle, in place of robot_control_tick(). One call:
1. compares the board UART error and RX overflow counters with the last values; a change
   reports a link loss (session ends, DRIVE off, BRAKE kept);
2. reads every waiting received byte (bounded by the 512-byte RX queue) through the T029
   parser and pushes complete frames into the session inbox (full inbox: frame refused and
   counted in frames_refused);
3. runs robot_session_cycle() (STOP first, fatal check and 500 ms lease via
   robot_control_tick inside, then HELLO/OPEN/MOVE);
4. writes each reply (OFFER, OPENED, ACK with state name) as `V1 ... *CRC8HEX\n` and puts it
   into the TX queue; the UART sends by interrupt (robot_link_stm32.c, unchanged). A reply
   that does not fit is dropped and counted (replies_dropped); the peer then sees no ACK.
Inbox writer and reader are the same task (motorTask), so they never run at the same time
(the T030 note is satisfied). Numbers are written without snprintf (newlib-nano has no
64-bit printf by default).

main.c (USER CODE blocks only): link opens in motorTask after control is ready, only if the
boot ID is ready and robot_link_board_start() succeeds; otherwise the session code gets NULL
and stays closed (no session, no MOVE; the lease check still runs). In the G0 probe image the
link stays closed so the probe is the only output owner. The old blocking
HAL_UART_Transmit("Motor: ...") in defaultTask and the motorState variable are removed;
defaultTask only blinks LD4. LEFT_MOTOR_TEST stays 0.
Stack: motorTask raised from 1024 to 2048 bytes. Deepest chain (from -fstack-usage) is MOVE
from the link down to the timer commit, about 770 B, plus up to 104 B for an FPU interrupt
frame. RX path about 600 B. FreeRTOS heap 15360 B, all tasks about 4.7 KB. New static RAM for
linkService about 2.5 KB (bss 27360 B normal image).

Tests (Tests/test_link_service.c, label link_service, 12 cases, real parser/session/control
with fake UART board support/fake_link_board.c and fake motor hardware): HELLO -> OFFER line
with valid CRC; open + MOVE (ACK DRIVE) + STOP (ACK BRAKE) + MOVE 0 0 (ACK READY_DISABLED);
bad CRC ignored; frame split over two cycles; UART error and RX overflow end DRIVE and close the
session; errors from before the start do not break the first session; lease runs out after
500 ms without MOVE; no boot ID = no reply; full TX queue counts a dropped reply; fifth normal
frame in one cycle refused and counted; uint64 maximum and 0 written in full. All passed on
the first run. Deliberately broken code was caught: UART errors ignored (1 test), RX overflow
ignored (1), CRC over one byte less (3), number digits reversed (1), refused frame not counted
(1), dropped reply not counted (1). A start-time copy of the error counters was not caught; it
was found to be unnecessary (no session can be open in the first cycle) and removed.
Results: host 169/169 PASS; ARM normal 063197d6d4b4..., g0 e316b949a35e..., fi 91129e7ab310...
all PASS (-Wextra -Werror for robot_link_service.c). After this change the CubeIDE Debug build
must be run once so Debug/objects.list knows robot_link_service.o.

Not measured (T035, board, motor power off): real UART round trip HELLO..ACK, STOP to BRAKE
start <=100 ms (software: next 10 ms cycle), lease end -> EN low <=600 ms, behaviour under
bursts and real UART errors, stack high-water mark of motorTask.

## Movement tickets removed (owner decision) 2026-12-16

Decision: TICKET/GRANT before every MOVE is removed. It was a project-specific step, not an
industry standard (ODrive, RoboClaw, VESC, ros2_control use command + timeout). The one-time
open ticket (HELLO -> OFFER -> OPEN, 100 ms) stays. New MOVE: `V1 MOVE <boot_id> <session>
<seq> <left> <right>`. Still protecting motion: session + boot ID, strictly increasing
sequence (a MOVE sent before a STOP has a lower number and is refused after it), STOP wins
over every MOVE of the same cycle, inbox age <=100 ms, 500 ms lease, closed session after
lease end / link loss / STOP overflow. Accepted trade-off: a MOVE delayed inside the peer
before reaching the UART is not detected and may drive for at most one 500 ms lease; the peer
must send only its newest demand (contract).

Changed: contracts/motor-link.md (new section "Owner decision 2026-12-16: no movement
tickets"), spec.md, data-model.md, research.md, plan.md, quickstart.md, tasks.md (T034/T035/
T036/T038 wording; T030/T031 kept as done, with a note). Code: robot_link.h/.c (no TICKET
command, MOVE has 7 fields, MAX_FIELDS 7, field renamed open_ticket), robot_session.h/.c (no
GRANT reply, no movement ticket state, open-ticket names only). Tests: test_link_framing.c
(MOVE without ticket; TICKET and old 8-field MOVE refused; uint64 checks moved to STOP),
test_link_sessions.c (removed ticket_used_once, ticket_lifetime, new_grant_replaces_old,
unseen_ticket_refused, stop_cancels_tickets; added move_needs_open_session,
repeated_move_refused, stop_refuses_older_move; closed-session checks now send a MOVE),
test_control_move.c (removed stop_wins_over_guessed_ticket; only_fresh_move_leaves_brake now
uses a MOVE numbered below the STOP), test support files.

Results: host 157/157 PASS (was 160; 8 ticket cases removed, 3 added, framing cases kept).
Deliberately broken code was caught: STOP not taking its number (2 tests fail), MOVE ignoring
the sequence (5), STOP not winning in the same cycle (2), no inbox age check (1), parser
accepting the old 8-field MOVE (1). "No open session needed" alone is still refused by the
session-number check; 3 closed-session tests fail when that check is broken. Code restored
after each check. ARM normal 3a1d0a1b5b73..., g0 5b7cfd526587..., fi 02640075659c... all PASS.
Stack: robot_session_cycle 176 B, handle_move/handle_stop 48 B each.
Not measured: real MOVE->ACK round trip on the board (T035).

## T032: direction and duty adapter 2026-12-16

Most of the adapter already existed from T014/T016 (robot_hw_apply_pair): whole-pair check,
EN low -> zero PWM committed -> new PWM committed -> EN high, one active input per driver,
duty = period * |percent| / 100 with 100 % = ARR + 1. T032 adds a dedicated test suite and
closes one gap.

Gap found: a timer period below 100 counts would turn 1 % into 0 counts. Then EN goes high
with both PWM inputs at 0, which is BRAKE on the BTS7960, not driving. The real setup
(ARR = 99, 100 counts, checked by robot_hw_port_config_valid) cannot reach this, but the
portable code must not brake silently. Change in Core/Src/robot_hardware.c:
- period_usable(): period must be 100..65535 counts (1 % >= 1 count; ARR + 1 fits the
  16-bit compare register). Otherwise the change fails with both EN low (fail_disabled),
  like the old "period 0 or > 65535" check.
- duty_counts() and en_pins_of() helpers; the forward/reverse write is a plain if/else.
  No other behavior change.

New tests (Tests/test_hw_drive.c, label hw_drive, 10 cases, real robot_hardware.c with the
fake port): independent signs (L+/R- and L-/R+), zero wheel off (EN low, 0/0), every
percent -100..100 gives exactly |percent| counts on the right input (period 100),
period 168: 100 % = 168 (ARR + 1), 50 % = 84, 1 % = 1; period 99 refused (was RED before
the fix); period 65536 refused; same-direction duty change goes through EN low first;
one wheel turns round while the other keeps its value; same pair again gives no EN pulse;
drive -> both zero = all EN low. Every case also walks through all recorded steps: never
both inputs of one driver above 0, outputs written/committed only while that wheel's EN is
low, applied = written when EN goes high.
Test support: HardwareTestRig.period_counts (default 100) so the fake port can report
other periods.

Results: host 156/156 PASS (/W4 /WX). ARM normal 89adf267f946..., g0 17976428e2420...,
fi 1eb520852a7f... all PASS (-Wextra -Werror). Stack: robot_hw_apply_pair 136 B.

Meaning of "nonblocking committed-output transition" here: apply never waits without a
bound (UIF wait inside the 1000 us stage guard, no RTOS/UART waits).

Owner decision 2026-12-16: a new duty in the SAME direction keeps the drivers on.
Before, every changed pair dropped EN for one short stage (up to 10 short EN-low gaps per
second at 10 Hz MOVE). Now:
- Duty-only path (change_duty_only): used when every wheel either stays exactly the same
  or keeps FORWARD->FORWARD / REVERSE->REVERSE. It writes the new duty to the active input,
  writes 0 to the other input again, then commits with the same forced update + bounded
  UIF wait as before (commit_pair). EN stays high. Commit failure or fatal fault -> both EN
  low (fail_disabled), as before. Safe because the active input never changes while EN is
  high, the inactive input stays 0, and timer preload makes the new duty active only at
  the update event. The forced update starts a new PWM period early (one shorter period).
- Everything else keeps the safe order (EN low -> zero committed -> new committed -> EN
  high): start from off, turning round, BRAKE entry/exit, going to off, and any pair where
  one wheel needs it (then both EN go low).
Tests (test_hw_drive.c, now 14 cases): same_direction_keeps_enable (no inhibit, EN high in
every step), duty_change_commit_failure, duty_change_fatal_fault, mixed_change_uses_safe_order,
start_from_off_uses_safe_order; one_wheel_turns_round now also requires an inhibit. The
step checker was changed: while a wheel's EN stays high its active input must not change
(written or applied); both inputs never on. Before the code change
same_direction_keeps_enable failed (RED), as expected. Deliberately broken code was caught:
turning round with EN on (16 tests fail), starting from off with EN on (10), duty path
without commit (5). Code restored after the check.
Contract updated: contracts/hardware.md, electrical state contract.
Results: host 160/160 PASS; ARM normal e24a82299f5c..., g0 5e0c4122c1cb..., fi 2ef70ff06f41...
all PASS. Stack: robot_hw_apply_pair 136 B, change_duty_only 40 B.
Still to measure on the board (G0, motor power off): no EN gap on a same-direction duty
change; PWM shows the new duty from the next period; no output on the inactive input.

Not proven: physical skew between the wheels (D-SKEW <= 1 ms) and the real EN/PWM
waveforms. Software pair acceptance is not a simultaneous physical update. Needs G0 traces.

## T030: sessions, tickets and MOVE/STOP commit 2026-12-16

Code (portable, no HAL):
- Core/Src/robot_control.c: new robot_control_move(control, demand, now_ms). Checks fatal
  latch, FAULT_DISABLED, INIT_DISABLED, both wheels -100..100 (one bad wheel refuses
  both), writes both wheels in one robot_hw_apply_pair call, and only then publishes the
  new state. Both zero -> READY_DISABLED, no lease. Otherwise DRIVE with lease from now_ms
  (the accepting cycle). Allowed from READY_DISABLED, LINK_DISABLED, BRAKE, DRIVE.
- Core/Inc/robot_session.h, Core/Src/robot_session.c (new): session state owned by the
  control task, the inbox between communication side and control, and one cycle function.
  tasks.md names robot_control.c for this work; it is a separate file so that
  robot_control.c stays short. It is still control-owned: only the control task calls
  robot_session_cycle(), and only it calls robot_control_stop()/robot_control_move().

How one cycle works (robot_session_cycle):
1. Tickets older than 100 ms are thrown away (every cycle, so they cannot come back after
   the millisecond clock wraps).
2. STOP frames waiting at the start of the cycle (own 4 places). A valid STOP: brake,
   movement ticket cancelled, sequence taken, ACK; every MOVE of this cycle is refused.
   A wrong STOP changes nothing.
3. Link loss reports and STOP overflow: end the session; DRIVE -> LINK_DISABLED, BRAKE stays.
4. robot_control_tick: fatal check and 500 ms lease. Lease end also ends the session
   (data-model.md, state table).
5. Normal frames waiting at the start of the cycle (4 places): HELLO -> OFFER,
   OPEN -> OPENED, TICKET -> GRANT, MOVE -> ACK.
Every frame is checked completely before anything changes. Checks: frame waited
<= 100 ms; boot ID; open session and session number; sequence > last accepted (so 0 is
refused, gaps allowed); ticket valid, equal and <= 100 ms old. Only after
robot_control_move/stop returned ACCEPTED: ticket used up, sequence taken, ACK made.

Counters: session and ticket numbers start at 1 and only go up. At the largest uint64
value no more sessions/tickets are given (restart needed). An accepted sequence equal to
the largest uint64 value ends the session. One ticket counter is shared by open tickets
and movement tickets, so no number is ever given twice in one start.

Decisions taken here (contract is short; owner may change them):
- STOP has 4 own places. A 5th STOP before a cycle cannot be stored; it is counted, and the
  next cycle ends the session and turns DRIVE off (BRAKE stays). Reason: we cannot know
  whether the lost STOP was valid, so we take the safe side, like the RX overflow rule.
- The 100 ms frame age applies to all frames, STOP included. With the 10 ms cycle and the
  watchdog (54-150 ms) a 100 ms delay means the control task was stuck anyway.
- After a valid STOP, every MOVE of the same cycle is refused, even one with a ticket from
  a TICKET handled later in that cycle. (Ticket numbers go up by one, so they can be guessed.)
- ERR replies are not sent yet (optional in the contract). Refused frames get no reply.
- Replies are values (RobotSessionReply). Turning them into text lines is T033.

Test changes in T030 (only added, no T031 case changed):
- test_control_move.c: stop_wins_over_guessed_ticket (STOP, TICKET, MOVE with guessed
  ticket in one cycle -> MOVE refused).
- test_link_sessions.c: lease_end_closes_session, stop_overflow_ends_drive.
- support/session_test_adapter.c (new real adapter, now the CMake default);
  support/control_test_adapter.c/.h: observe() made public as control_test_observe().
Why: a check that deliberately broke each rule one at a time showed three rules that no
test caught (STOP priority over a MOVE with a guessed ticket, session end at lease end,
STOP overflow). Each new test fails when its rule is broken. The other broken rules
(ticket lifetime 100/101 ms, sequence must grow, STOP cancels ticket, link loss ends
session, OPEN peer check, ticket used once) were each caught by existing T031 tests.

Results:
- Host: 146/146 PASS (/W4 /WX), including 23 link_session and 14 control_move cases.
- ARM: normal 3c11f9a07831..., g0 a0907afc60f8..., fi 53ca568a6d68... all PASS;
  robot_session.c compiled with -Wextra -Werror. Image sizes unchanged because main.c
  does not call the new code yet.
- Stack (-fstack-usage): robot_session_cycle 176 B, each handler <= 48 B. The caller's
  reply array (8 replies, about 830 B) must also fit: T033 should keep it static or give
  the control task enough stack.

Limits / open for T033:
- Not connected to the firmware: main.c still uses its old loop; no frame reaches
  robot_session_cycle on the board yet.
- The inbox is safe only when push and cycle never run at the same time. T033 must
  guarantee this (same task, or one short critical section around both).
- uint64 overflow paths (session, ticket, sequence at the largest value) are written but
  not tested (would need a way to set the counters in tests).

## T029: frame parser, CRC and boot ID 2026-12-15

Code (portable, Core/Src/robot_link.c, no HAL):
- robot_link_crc32: CRC-32/ISO-HDLC, bit by bit (no table, 0 bytes of flash table).
- robot_link_parse_byte: one byte at a time with its arrival time. Line kept without LF,
  at most 255 bytes (256 with LF); one more byte -> skip to the next LF. Pause > 50 ms
  inside a line drops the partial line (ms clock wrap safe). On LF the line is checked in
  steps: one CR before LF removed; only printable ASCII; '*' + 8 uppercase hex CRC; CRC of
  the body matches; fields split at single spaces (no empty fields, at most 8); "V1";
  command name and field count; each field (32 uppercase hex IDs, uint64 with overflow
  check, percent -100..100 canonical). The frame is filled in a scratch copy and copied
  out only when everything is valid, with received_ms = LF time. The parser never touches
  session, ticket, sequence or lease state; that stays in robot_control.c (T030).
- Decision taken here (contract silent): uint64 fields refuse leading zeros ("07", "00");
  "0" is fine. Reason: one spelling per number, same rule as the percent fields. Added as
  a test in link_uint64_bounds. The owner can still change it.
- robot_link_format_id: 4 words -> 32 uppercase hex digits.

Board (Core/Src/robot_link_stm32.c, HAL only): robot_link_board_make_boot_id() takes four
HAL_RNG_GenerateRandomNumber values. On an RNG error it returns false and an all-zero ID.
main.c USER CODE 2 calls it once at start: bootId / bootIdReady (debugger-visible).
bootIdReady = false only keeps the bench link closed; it does not stop the board. The
generated MX_RNG_Init still calls Error_Handler if HAL_RNG_Init fails; on the F4 that call
only enables the RNG clock and the RNGEN bit and does not wait for the RNG, so real RNG
faults (seed or clock error) show up later in HAL_RNG_GenerateRandomNumber, which is
handled. Generated code was not changed.

Tests: Tests/support/link_test_adapter.c (copies between test and real types, no parsing;
always copies the frame back, so a parser that changed the frame on a rejected byte would
be seen) is now the default adapter; the RED placeholder stays selectable via
ROBOT_LINK_TEST_ADAPTER. New case link_buffer_boot_id_text.

Results: host 109/109 PASS (87 old, 13 link_framing, 9 link_buffer). Images: normal
09e76402..., G0 d0fff253..., fi 7ff3c5a3... all PASS. Stack: check_line 232 B, deepest
parser call chain about 350 B; the task that will run the parser (T033) needs room for it.
Not done: the UART does not feed the parser yet (no task started); the boot ID is not yet
read out on the board.

## T028: link transport and RNG 2026-12-15

CubeMX part (done by the owner in STM32CubeIDE, per AGENTS.md; no hand edit of .ioc):
USART2 global interrupt enabled, preemption priority 6, "Uses FreeRTOS functions" on
(FreeRTOS max syscall priority is 5), "Generate IRQ handler" and "Call HAL handler" on.
RNG activated, no RNG interrupt (one random boot ID at start). USART2 stays 115200 8N1.
Generated: USART2_IRQHandler -> HAL_UART_IRQHandler in stm32f4xx_it.c (the only USART2
handler), NVIC priority 6 in HAL_UART_MspInit, MX_RNG_Init in main.c, RNG clock in
HAL_RNG_MspInit, HAL_RNG_MODULE_ENABLED, HAL RNG driver files. USER CODE blocks unchanged.
The 48 MHz clock that RNG needs already existed (PLLQ 7, used by USB).
Note for T029: the generated MX_RNG_Init calls Error_Handler on failure. The spec says an
RNG failure must only close link/drive readiness; T029 handles that in USER CODE.

Code part:
- Core/Inc/robot_link.h, Core/Src/robot_link.c (portable, no HAL): RX queue 512 bytes, each
  byte with its arrival time in ms (needed for the 50 ms gap rule); TX queue 1024 bytes,
  whole frames only (all or nothing, 1..256 bytes). One writer and one reader per queue,
  free-running uint32 counters, no lock. Loss counters: RX overflow, dropped TX frames.
  ROBOT_LINK_EVENTS_PER_CYCLE = 4 defined; the limit is applied in T029/T030.
- Core/Inc/robot_link_stm32.h, Core/Src/robot_link_stm32.c (board port, HAL only):
  HAL_UART_Receive_IT one byte at a time, HAL_UART_RxCpltCallback stores byte + HAL_GetTick
  and asks for the next byte; HAL_UART_Transmit_IT in 64-byte pieces from the TX queue,
  next piece from HAL_UART_TxCpltCallback; HAL_UART_ErrorCallback counts the error and
  restarts reception (HAL stops it after an overrun). The task-side send check runs with
  only USART2_IRQn blocked. Stack use per function <= 48 bytes.
- Nothing calls robot_link_board_start() yet, so the UART does not receive or send through
  this code; the old blocking status text in StartDefaultTask is unchanged and is removed
  when the link is connected (T029/T033).
- Tests/test_link_buffers.c: 8 cases (order with times, 512-byte full + overflow count,
  wrap round the buffer, uint32 counter wrap, TX order in pieces, all-or-nothing, bad
  length 0/257 and exact 256, TX wrap). Builder adds robot_link*.c with -Wextra -Werror.

Results: CubeIDE Debug build OK (owner). build_g0_pair_probe.py --profile all: normal
d60bd678..., G0 54df039d..., fi 427a626b... all PASS. Host: 95 PASS (87 old + 8 new),
13 link_framing intentional RED until T029.
Not done: no board test of USART2 or RNG output yet (first with the bench link, T034).

## T027: link framing tests (test-first) 2026-12-14

New files: Tests/test_link_framing.c, Tests/support/link_test_adapter.h (test boundary,
not the production API), Tests/support/link_test_adapter_missing.c (RED placeholder,
same pattern as the encoder and control adapters). CMake cache variable
ROBOT_LINK_TEST_ADAPTER selects the adapter; T029 adds the real one. No firmware change.
The other agent's unreviewed draft (branch wip/agent-link) was read but not copied.

13 cases, label link_framing: crc_check_value (CBF43926, empty input, two literal frames
with CRC from Python zlib), valid_commands (HELLO/OPEN/TICKET/MOVE/STOP fields),
line_endings (LF, CR LF; CR only right before LF), crc_errors (changed body/CRC digit,
lowercase, 7/9 digits, missing '*'), exact_spaces, uint64_bounds (max accepted, max+1 and
21 digits rejected, no signs), percent_bounds (-100..100 canonical; +1, -0, 01, 101
rejected), id_format (exactly 32 uppercase hex), fields_and_names (version, command,
MCU-only commands, field count), non_ascii_bytes (with a matching CRC), fragmentation
(byte by byte; two frames in one chunk; received_ms = LF time), line_length (>256 bytes
discarded through LF, no restart inside a long line), interbyte_gap (50 ms kept,
51 ms drops the partial frame, across the millisecond wrap). A rejected frame must leave
the output unchanged, and the next good frame must still be accepted. No RNG used.

Run (clean build, MSVC x64 /W4 /WX): build OK; 87 existing PASS, 13 link_framing FAIL
on purpose ("adapter missing: intentional RED stage").

Check of the tests themselves (outside the project, scratch folder): a throwaway
reference parser written from contracts/motor-link.md passes 13/13. Each of 8 deliberate
bugs in it makes at least one test fail: gap >= 50 instead of > 50, lowercase hex
accepted, "-0" accepted, uint64 overflow not checked, restart inside an overlength line,
no CRC check, wrong received_ms, output changed by a rejected frame. Removing the
printable-ASCII check changes nothing visible, because every field has strict rules
(hex digits, decimal digits, fixed words) that reject such bytes anyway. The reference
parser is not part of the project and is not the T029 implementation.
The test file was rewritten in a simpler step-by-step style on the owner's request
(same 13 cases) and re-checked as above.

Open questions for the owner (contract is silent; tests do not decide them):
- Leading zeros in uint64 fields ("007"): allowed or rejected? Percent forbids them.
- A valid frame of exactly 256 bytes cannot be built from canonical fields (longest
  peer frame MOVE is 124 bytes), so the exact 256/257 acceptance boundary is not tested;
  only "longer than 256 is discarded" is.

## T025: phase 4 software checkpoint 2026-12-13

Source: commit 267cc80 (working tree clean before the run).

Host tests, clean build (new build folder, MSVC Visual Studio 17 2022 x64, /W4 /WX):
87/87 PASS.

| Label | Tests | Covers |
|-------|-------|--------|
| control_fault | 10/10 | lease 500 ms expiry, BRAKE survives expiry and link loss, link loss from DRIVE, tick wrap, fault check on tick, re-init, watchdog fed in DISABLED/BRAKE and not after fatal |
| control_stop | 17/17 | STOP before/after MOVE, persistent BRAKE, priorities fatal > stop > expiry, invalid input keeps state, latched fault rejected |
| hw_brake | 30/30 | staged pair update, fatal before enable / between commits, stage overrun disables, UIF (timer update flag) deadlines |
| fault_inject | 10/10 | T023 scenarios: order refresh -> PE7 -> hang, no refresh after trigger, detected and staging fault stop before the next commit |
| g0_probe | 6/6 | G0 stimulus sequence, abort, timeout, fault |
| encoder | 13/13 | encoder arithmetic (unchanged area, regression only) |
| harness_smoke | 1/1 | test harness |

ARM images (CubeIDE GCC 13.3.1, Tests/target/build_g0_pair_probe.py --profile all):
normal 9fe0cc34..., G0 48585b90..., fault-injection 53f619c2... - all PASS and byte-identical
to the T023 build, so the board runs in T024 used exactly this source. Symbol checks:
no test code in the normal image, no fault-injection code in the G0 image.

Phase 4 evidence summary:
- Detected fatal fault -> all EN Low: host tests and board (0.5 us, one run).
- Lost control progress -> IWDG reset -> EN Low: board 80.1-80.2 ms (driver sees Low at
  reset via 26 kOhm pull-downs), restarted firmware drives EN Low by 82.7 ms; limit 200 ms.
- Emergency inhibit does not wait for TIM1/TIM3: host trace and board (PWM kept running).
- Watchdog fed only at the end of a healthy cycle, never after fatal: host + board
  (healthy DISABLED 5 s, 1880 refreshes, no reset). Reset reason IWDG confirmed.

Still open (do not claim): 20-run statistics (SC-002, SC-009), LSI worst case on the
board (only the T021 calculation), other boards/temperature, powered load, a fresh
headless CubeIDE project build. These do not block the independent parser/host work of
phase 5 (T026-T032). MOVE dispatch (T033) still requires T029-T032 first.

## T024: G0 fault-injection board runs 2026-12-13

Image: Tests/build/g0-pair-probe/fi/Robot_v2_FAULT_INJECT.elf, SHA256
53f619c29104b3b7431f561f6b11ccecd8e1577957d0ab2b6071345916448496 (T023 build, file
unchanged at analysis time), flashed by the user with the "Robot_v2 Fault Inject"
launch. Motor power disconnected. Analyzer 2 MS/s (0.5 us); wiring as in
Tests/target/FAULT_INJECTION.md (D1 = PE7 marker instead of PE11). Board reset before
each run. Analysis: Robot_v2/Tools/sal_t024.py (new), reset windows from sal_t016.py.

| Capture (LogicAnaliz/) | Scenario | Result |
|------------------------|----------|--------|
| Sesion31Healthy.sal | 1 healthy DISABLED | PE7 High 3.765048-8.764714 s = 5.000 s; no reset, EN Low throughout. Debugger after run: state 5 (DONE), refresh_count 1880 = cycle 1880 |
| Session 32 fi-freeze.sal | 2 task freeze | EN High at marker; MCU reset 80.193 ms after marker; EN driven Low again 82.639 ms after marker |
| Session 33 fi-irqoff.sal | 3 IRQ-off | EN High at marker; reset 80.126 ms; EN Low 82.573 ms |
| Session 34 fi-norefresh.sal | 4 missing refresh | EN High at marker; reset 80.220 ms; EN Low 82.667 ms |
| Session 35 fi-fatal.sal | 5 detected fatal | EN High at marker; all EN Low 0.5 us after marker (one sample). Both PWM lines kept running (700 pulses each) until the IWDG reset 70.088 ms later: the disable did not touch or wait for TIM1/TIM3 |
| Session 36 fi-staging.sal | G0 run_fault=1 | EN already Low from the step 10 inhibit (8 us before the marker); after the marker no right PWM pulse and no EN enable; reset 70.228 ms later |

File SHA256: Sesion31Healthy 4c0e706f9daed29e119bad974c196177275b9b5deb86506245a8b8534308da13,
32 4ade1bb0492eff19c89cf675265d1fcf50fdba6a6c8e3b8e4bcf7fac4c772b20,
33 54bf846e738d009b54b42e895e95ac218d633ac823b1c7390a88ecc530f7de3d,
34 35efd8c69fc0d74564061054c166100819e44211cc5a081d27e92bded7eba2f0,
35 00aebcb2fd6b66063e6a4782ac02b98eae2a330492b27de524ee82c61c83e54d,
36 a60074e3e702b22a717f85bb235e2d4722185756e0101437b546cac4ff3d9af2.
(The first attempts of 32-34 were made without a board reset after run 31, so nothing
was armed; they were re-recorded with a reset. Each scenario runs once per reset.)

How the hang numbers are read: the marker rises right after the last healthy cycle's
refresh. During the reset the pins float and the analyzer shows them High, so the
"EN Low" time is when the restarted firmware drives EN Low (about 2.4 ms after the
reset). The driver modules see Low already at the reset (26 kOhm pull-downs measured
on all four EN inputs), so the real disable is at the reset time, 80.1-80.2 ms.
Both values are far below 200 ms (FR-015/SC-009) and the fatal value far below 100 ms
(FR-008/SC-002 single run, not the 20 runs SC-002 asks for).

Derived: IWDG timeout on this board about 80.2 ms (fatal runs: 70 ms after a fault
that came about 10 ms after the last refresh). With prescaler 32 / reload 79 that is
an LSI (low-speed internal oscillator) of about 31.9 kHz, near the 32 kHz nominal.
Reset reason (user check, same image, scenario 2 task freeze, no analyzer): RCC CSR
read in the debugger SFR view. Before the run the flags were cleared with RMVF:
CSR = 0x00000003 (only LSION/LSIRDY). After the run and the reset:
CSR = 0x24000003, i.e. bit 29 (IWDGRSTF, named WDGRSTF in the CubeIDE register view) = 1
and bit 26 (PINRSTF, named PADRSTF) = 1; WWDG, software, power-on, brown-out and
low-power flags = 0. PINRSTF is expected together with an IWDG reset, because an
internal reset also pulls the NRST pin Low. So the reset was caused by the IWDG.
Note: the firmware never clears these flags, so they collect across resets until RMVF
or power-off; clear them before each check.

Not covered: LSI min/max over temperature and other boards (T021 worst case 151 ms),
powered load and the 20-repeat statistics of SC-002/SC-009.
32/79 is supported by this measurement but its worst-case margin still rests on the
T021 calculation.

## T017: host state/adapter suite verification

Scope: verify host control/hardware/fault suite results after T014/T015 implementation; record
brake onset and skew evidence or UNRUN as required by the task.

Host suite result (CMake reconfigure + build + ctest from Git root, 2026-12-12):

```powershell
cmake -S Robot_v2/Tests -B Robot_v2/Tests/build -G "Visual Studio 17 2022" -A x64
cmake --build Robot_v2/Tests/build --config Debug
ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure
```

100% tests passed, 0 tests failed out of 74

| Label          | Tests | Result |
|----------------|-------|--------|
| control_stop   | 17    | PASS   |
| control_fault  | 7     | PASS   |
| hw_brake       | 30    | PASS   |
| encoder        | 13    | PASS   |
| g0_probe       | 6     | PASS   |
| (harness_smoke)| 1     | PASS   |

The hw_brake suite (30 cases) confirms: CCR=0 is NOT proof of committed low; stage skew model
rejects EN enable when pending CCR!=0; pair_stage_skew passes within <=1 ms model budget; fatal
inhibit fires PD0-PD3 immediately without waiting for a second timer stage. Fake hardware traces,
not real oscilloscope measurements.

G0 EN/PWM waveform traces and physical skew measurement: UNRUN. Physical board with logic
analyzer required (T016 gate). Full <=1 ms skew acceptance remains open pending T016 completion.

Brake onset <=100 ms: verified in host adapter (control_stop cases confirm STOP→BRAKE in one
cycle; timing is software-model, not measured signal latency). Physical brake onset on hardware
remains open.

T017 is complete for host-verifiable evidence. Physical skew measurement belongs to T016.

Update 2026-12-13: raw .sal traces decoded and assessed (see "T016: raw G0 trace
analysis 2026-12-13" section). Worst measured |tL-tR| = 8 us; all measured transitions
PASS against <=1 ms. Fault-origin latency and staging overrun on target remain open.
Host suite reached 77/77 PASS after additional control_fault cases added in T018-T020.

## T018: fault test suite (RED→GREEN)

Scope: authored Robot_v2/Tests/test_control_faults.c with 7 fault/lease/link scenarios;
registered in Robot_v2/Tests/CMakeLists.txt as control_fault label; cases gate on
control_test_case_available() so absent implementations give honest RED, not false pass.

Files created/modified:
- Robot_v2/Tests/test_control_faults.c (new, 7 test cases)
- Robot_v2/Tests/CMakeLists.txt (added control_fault_tests target + 7 test registrations)

| Scenario | Contract verified |
|----------|------------------|
| move_lease_expires | DRIVE + 501ms tick → LINK_DISABLED, reason=TIMEOUT |
| brake_survives_expiry | BRAKE + 501ms tick → still BRAKE (lease expiry ignored) |
| brake_survives_link_loss | BRAKE + link_loss event → still BRAKE |
| link_loss_from_drive | DRIVE + link_loss → LINK_DISABLED, reason=LINK |
| tick_wrap_lease | lease at UINT32_MAX-10, tick at 501 → unsigned wrap expires correctly |
| fault_check_on_tick | hw fatal triggered → next tick gives FAULT_DISABLED, is_disabled() |
| control_reinit_clears_state | robot_control_init() after DRIVE → INIT_DISABLED, lease reset |

All 7 cases pass in the host suite (see T017 table above, control_fault=7). Cases were RED
(intentional, gated by control_test_case_available()) until T020 implementation added tick/link
transitions and enabled the cases in the supported[] list.

## T019: scheduler-independent fatal disable hooks

Scope: added scheduler-independent non-returning fatal disable hooks to firmware USER CODE
sections. robot_hw_fatal_disable() is _Noreturn; it inhibits all EN PD0-PD3 first (while GPIO
clock is available), then latches the fault reason. Host tests intercept the halt via
robot_hw_port_halt() through hardware_test_adapter.c (setjmp/longjmp path), so the non-
returning path is exercised in the fault test suite without the MCU halting the host process.

Changes to firmware USER CODE sections only (CubeIDE regeneration safe):

Robot_v2/Core/Src/stm32f4xx_it.c:
- Added #include "robot_hardware.h" in USER CODE Includes
- Added robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT) before while(1) in NMI_Handler,
  HardFault_Handler, MemManage_Handler, BusFault_Handler, UsageFault_Handler

Robot_v2/Core/Inc/FreeRTOSConfig.h:
- Replaced configASSERT(x) with extern wrapper (vApplicationAssertFailed) to avoid including
  robot_hardware.h in the config header; avoids header dependency cycle
- Added configCHECK_FOR_STACK_OVERFLOW 2 and configUSE_MALLOC_FAILED_HOOK 1

Robot_v2/Core/Src/main.c (USER CODE 4 section):
- Updated Error_Handler to call robot_hw_fatal_disable(ROBOT_FAULT_RESOURCE) with GPIO
  fallback for pre-init case (direct register write if HAL clock not yet configured)
- Added vApplicationAssertFailed() → robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT)
- Added vApplicationStackOverflowHook() → robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT)
- Added vApplicationMallocFailedHook() → robot_hw_fatal_disable(ROBOT_FAULT_RESOURCE)

Coverage: CPU faults (NMI/HardFault/MemManage/BusFault/UsageFault), FreeRTOS asserts, stack
overflow, malloc failure, and startup resource errors all route through robot_hw_fatal_disable.
The existing Error_Handler is no longer the only path; it has been superseded.

Host build with /W4 /WX: compiles cleanly; no firmware rebuild or flash performed.

## T020: lease/link/fatal transitions in robot_control.c + main.c integration

Scope: implemented robot_control_tick() and robot_control_link_event() in robot_control.c;
connected checked startup and periodic 10ms tick in main.c; updated control test adapter with
full batch dispatch enabling all 8 previously-RED test_control_stop.c priority cases.

Changes:
Robot_v2/Core/Inc/robot_control.h:
- Added uint32_t lease_accepted_ms to RobotControl struct (HAL_GetTick snapshot for DRIVE)
- Added RobotLinkEvent enum: ROBOT_LINK_EVENT_LOSS, ROBOT_LINK_EVENT_RECONNECT
- Added declarations: robot_control_tick() and robot_control_link_event()

Robot_v2/Core/Src/robot_control.c:
- robot_control_tick(): checks fatal latch (→ FAULT_DISABLED), then if DRIVE and
  unsigned age = now_ms - lease_accepted_ms >= 500ms → applies disabled pair,
  sets LINK_DISABLED, reason=TIMEOUT. Unsigned subtraction handles HAL_GetTick() wraparound.
- robot_control_link_event(): checks fatal latch; on LOSS from DRIVE → applies disabled pair,
  sets LINK_DISABLED, reason=LINK. BRAKE/READY_DISABLED are unaffected by LOSS.

Robot_v2/Core/Src/main.c (USER CODE sections):
- After robot_control_init(), calls robot_control_set_ready() with checked result
- In StartMotorTask periodic loop, calls robot_control_tick(&motorControl, HAL_GetTick())
  after Encoder_CaptureAndPublish()

Robot_v2/Tests/support/control_test_adapter.c:
- Rewrote control_test_cycle() with full priority order: fatal > expiry tick > link events
  > validated STOP > validated MOVE dispatch (range/validity/state checks)
- Added control_test_seed_drive() lease_accepted_ms assignment
- Implemented control_test_tick(), control_test_link_loss(), control_test_link_reconnect()
- Expanded control_test_case_available() to include all T020 and T018 fault case names

Previously-RED test_control_stop.c cases now GREEN after adapter update:
reject_before_ready, persistent_brake, fresh_move_exits_brake, invalid_preserves_state,
fatal_wins, stop_wins, expiry_wins, invalid_stop_does_not_mask_move (8 cases).

Final host suite: 74/74 PASS (was 59 PASS / 8 RED / 67 total before T020).
control_fault=7, control_stop=17, hw_brake=30, encoder=13, g0_probe=6, harness_smoke=1.

Production MOVE dispatch via UART/ticket/session remains closed (T026-T033).
No firmware rebuild, flash, motor operation or commit performed for T020.

## T021: IWDG parameter validation

Recorded in Robot_v2/specs/001-safe-motor-control/review.md, section
"D-WDG: IWDG parameter validation (T021, 2026-12-12)".

Summary of validated parameters:
- STM32F407 LSI range: 17-47 kHz (typ. 32 kHz)
- Prescaler=32 (PR=3), Reload=79
- Timeout range: 54.47 ms (min, LSI=47 kHz) to 150.59 ms (max, LSI=17 kHz)
- Worst-case path to PD0-PD3 Low: 150.59 ms + ~2 ms startup = ~152.6 ms ≤ 200 ms ✓
- Minimum timeout (54.47 ms) provides ≥4× margin over 12 ms worst-case cycle ✓
- Prescaler=32, reload=79 accepted as final validated parameter set for T022
- Measurement of actual post-reset EN timing remains a T024 obligation

## T022 board validation — first run 2026-12-13

### A. First flash: USBH_Thread stack overflow

The board was flashed with the Debug build containing IWDG (prescaler=32 / reload=79).
On the first run firmware stopped inside `robot_hw_port_halt` via `vApplicationStackOverflowHook`.
The overflowing task was `USBH_Thread`; its stack was configured at 128 words (512 bytes).

This is the FreeRTOS USB Host task created by `MX_USB_HOST_Init()` inside `StartDefaultTask`.
128 words was insufficient once `configCHECK_FOR_STACK_OVERFLOW 2` (added in T019) became active.
The overflow hook correctly called `robot_hw_fatal_disable(ROBOT_FAULT_RESOURCE)` and inhibited
all four EN (PD0–PD3). This confirms the hook reaches `robot_hw_fatal_disable` on a real target.

### B. Fix: USBH_PROCESS_STACK_SIZE increased via CubeMX

`USBH_PROCESS_STACK_SIZE` was increased to 512 words (2048 bytes) via CubeMX and code was
regenerated. After regeneration `MX_IWDG_Init` is emitted by CubeMX in the generated
peripherals block; the manual USER CODE declaration in PFP, the manual call in USER CODE 2,
and the manual implementation in USER CODE 4 were removed from main.c to eliminate the
redefinition (see change on 2026-12-13). No other USER CODE blocks were affected.

### C. Result after reflash

- LD4 blinks — motorTask periodic loop is executing.
- No watchdog resets observed — `robot_hw_wdg_refresh()` is feeding IWDG at the end of each
  healthy control cycle, within the minimum 54.47 ms window.

### D. What this confirms

- IWDG prescaler=32 / reload=79 does not cause spurious resets under normal RTOS operation.
- `robot_hw_wdg_refresh()` feeds the watchdog correctly on a real target.
- `configCHECK_FOR_STACK_OVERFLOW 2` works: it detected and reported the USBH_Thread overflow.
- `robot_hw_fatal_disable` is reachable from `vApplicationStackOverflowHook` on target.

### E. What remains open (T024)

Actual IWDG expiry time and time from last healthy cycle to all EN Low have not been measured.
The <=200 ms D-WDG requirement (FR-015 / SC-009) is not yet physically confirmed.

Required measurements for T024:
- Freeze the IWDG feed (fault injection or task freeze) and capture time to MCU reset.
- Capture time from reset to EN Low (all four PD0–PD3), including pull-down settling.
- Total path must be ≤200 ms for worst-case LSI (17 kHz → 150.59 ms + ~2 ms = ~152.6 ms).
- Verify minimum timeout (LSI 47 kHz → 54.47 ms) provides enough room for one 10 ms cycle.
- Record instrument identity, capture settings and actual flashed ELF hash.

## T022: IWDG implementation

IWDG implemented with validated prescaler=32/reload=79 (T021 decision).

Files modified:
- Robot_v2/Robot_v2.ioc: Added IWDG entry (Mcu.IP13=IWDG, IPNb=14, PR=32, RL=79)
- Robot_v2/Core/Inc/robot_hardware_port.h: Added robot_hw_port_wdg_refresh() declaration
- Robot_v2/Core/Src/robot_hw_stm32.c: Implemented robot_hw_port_wdg_refresh() via
  HAL_IWDG_Refresh(&hiwdg); hiwdg accessed via extern declaration
- Robot_v2/Core/Inc/robot_hardware.h: Added robot_hw_wdg_refresh() public declaration
- Robot_v2/Core/Src/robot_hardware.c: Added robot_hw_wdg_refresh() — checks fault
  latch, calls port refresh only if no latch
- Robot_v2/Core/Src/main.c:
  - Added IWDG_HandleTypeDef hiwdg (private variables section)
  - Added static void MX_IWDG_Init() declaration and implementation (USER CODE 4)
  - Called MX_IWDG_Init() at end of USER CODE 2, after all other peripheral inits
    and before osKernelInitialize(), minimizing pre-RTOS watchdog window
  - Added robot_hw_wdg_refresh() at end of StartMotorTask cycle body, after
    robot_control_tick() and G0 probe, before loop iteration repeats
- Robot_v2/Tests/support/hardware_test_adapter.c: Added no-op port stub for host tests

Discipline:
- IWDG starts after all hardware peripherals (PWM timers, encoders) are initialized
- First refresh arrives ~12-15 ms after IWDG start (startup + 1 RTOS cycle), well
  within the minimum 54.47 ms timeout
- Refresh only at end of fully completed healthy control cycle (DISABLED/BRAKE/DRIVE)
- Never from ISR, timer interrupt, or unconditional path
- Fault latch check in robot_hw_wdg_refresh() prevents refresh after fatal events
- TIM6 and LEFT_MOTOR_TEST=0 preserved; no encoder/UART dependencies changed

Host suite remains 74/74 PASS after T022 changes (robot_hw_port_wdg_refresh is a
no-op in host tests; robot_hw_wdg_refresh compiles and links cleanly).

Firmware rebuild and measurement of actual IWDG timeout / post-reset EN timing remain
open (T024 obligation). Debug-mode behavior: IWDG counts freely in production.
Whether CubeIDE/OpenOCD sets DBG_IWDG_STOP automatically during debug sessions has
NOT been verified on this board. Do not assume the watchdog freezes under the debugger
until it is confirmed (e.g. by observing that a halted debug session does not reset).

T005 final preservation check passed: source/config aggregate remained B4199C0A523656312D67A112100058A0D0E92DD75056288763565728E36E574B, matching this task start including the pre-existing user edits. Full-tree git diff --check reports whitespace in the pre-existing CubeMX/ioc changes; those files were not normalized or edited. The T005-owned-file diff/whitespace check passes.

## Unused board peripherals removed (CubeMX) 2026-12-16

Decision by the owner: the normal firmware starts only what the motor-control spec needs.
USB Host, I2S3 (audio codec CS43L22) and SPI1 (accelerometer LIS3DSH) were turned off in
STM32CubeMX by the owner, and the code was generated again.

Why:
- The spec and the link contract use only USART2. Nothing in the application code used
  USB, I2S3 or SPI1.
- USB Host ran its own FreeRTOS task (USBH_Thread). Its stack overflow already stopped the
  whole firmware once (see "T022 board validation", part A).
- A failed I2S3 or SPI1 setup called Error_Handler() and stopped the start of the board.

What CubeMX changed (checked with git diff):
- main.c: MX_I2S3_Init, MX_SPI1_Init and MX_USB_HOST_Init are gone. hi2s3 and hspi1 are gone.
  No USER CODE block changed.
- stm32f4xx_it.c/.h: OTG_FS_IRQHandler is gone.
- stm32f4xx_hal_conf.h: I2S, SPI and HCD (USB host) HAL modules are off.
- The USB_HOST folder, the USB Host library and the HAL I2S/SPI/HCD/USB driver files were deleted.
- Not changed: SystemClock_Config, the 48 MHz PLLQ clock that RNG needs, RNG, IWDG
  (prescaler 32, reload 79), USART2, TIM1-TIM4, motor EN pins PD0-PD3, PE3, PE1, PC0, PD5.

Second CubeMX pass (same day): the owner set the leftover labelled pins PA4-PA7, PC7, PC10,
PC12, PC3 and PB10 to Reset_State. MX_GPIO_Init no longer sets them up, so they stay in their
reset state (input, no pull resistor) and drive nothing.

Note on PE3 (CS, chip select of the on-board accelerometer): CubeMX sets it as an output and
drives it Low at start, as before this change. Low selects the accelerometer's SPI mode. With
SPI1 off this does nothing harmful to the MCU. If an external module is later connected to the
same SPI1 pins, PE3 must be driven High so the on-board sensor stays silent.

Project files changed by the agent:
- Tests/target/build_g0_pair_probe.py: removed the USB_HOST and USB Host library include
  paths and the USB_HOST source root.
- Tests/target/G0_PAIR_PROBE.md: source root list updated.

Checks:
- ARM images after the second pass: normal 37bbf42d4496..., g0 a67499d5943b...,
  fi 6b47f97f6bae... - all PASS. Normal image: text 36800 B, bss 24896 B.
- Host tests: 109/109 PASS (the 34 T031 tests stay RED until T030, as planned).
- Board (owner, 2026-12-16, commit 7326067, motor power disconnected): LD4 blinks after
  flashing, so the motor task loop runs. A missing watchdog reset was not checked separately.
