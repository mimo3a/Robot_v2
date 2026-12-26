# Tasks: безопасное управление Robot V2 — пересмотр по существующей базе

**Ветка**: `001-safe-motor-control`
**Вход**: Robot_v2/specs/001-safe-motor-control/{spec.md,plan.md,review.md,research.md,data-model.md,contracts/,quickstart.md}.
**Корень всех файловых путей задач**: `C:/RaspberryPI/Robot_v2` (Git root).
**Проект STM32**: `Robot_v2/`. Tests, Tools и specs остаются в этом подкаталоге.
**Статус**: T000–T015 выполнены с доказательствами в validation.md. T016 открыта: пользователь сообщил два G0-теста и приблизительно7мкс на одном переходе; все стадии и исходные записи ещё не проверены полностью. Host suite:59 PASS (9 control +30 hardware +13 encoder +smoke +6 G0),8 control-сценариев RED до MOVE/link/priority реализации, итого67. Обычный и G0 образы полностью скомпилированы/слинкованы отдельным builder; отсутствие test-символов в normal проверено. Headless CubeIDE не подтверждена. Остальные 34 задачи открыты. Повторная генерация CubeMX не выполнялась; regeneration-survival проверка остаётся T042. ID переупорядочены относительно
предыдущих T001–T048; старые ссылки на ID из обсуждений не являются текущими зависимостями.
**Tests**: сохраняются проверки, требуемые spec/constitution; никакого запуска на этом этапе.

## Формат

`- [ ] Tnnn [P?] [USn?] конкретное действие с Git-root-relative путём`.
[P] — только независимые файлы после указанных предпосылок, не автоматический запуск агентов.
Сведения о прежних испытаниях — baseline, не основание поставить галочку большой новой задаче.

## Фаза 1 — База, корни и документация

Цель: сохранить работающее и убрать ошибочные предположения до следующего подключения.

- [X] T000 Составить реестр исходной базы в Robot_v2/specs/001-safe-motor-control/validation.md: коммиты 4958b85/f8b2e5f, обе проверенные по сообщению пользователя стороны двигателей, TIM3 PB0/PB1 EN PD0/PD1, TIM1 PE9/PE11 EN PD2/PD3, 10 кГц по расчёту, TIM4 PB6/PB7 и программный знак/~1320 справа, план TIM2 PA15/PB3 слева, TIM6 и LEFT_MOTOR_TEST=0; отдельно указать источники кода/пользователя и неподтверждённое питание, не подменяя baseline новой приёмкой.
- [X] T001 Проверить среду и фактические пути от Git root; записать версии инструментов, dialect, baseline build или точную недоступность в Robot_v2/specs/001-safe-motor-control/validation.md; не создавать одноимённые папки исходников/тестов/инструментов в неправильном корне и не перемещать Robot_v2/.specify/feature.json, чей feature_directory остаётся project-local.
- [X] T002 Исправить Robot_v2/BTS7960_WIRING.md по ioc и подтверждённой базе: обе стороны PWM/EN, правый encoder tested, левый planned, без старого автостарта, с различием существующего DISABLED и будущего BRAKE, SWD/trace конфликтом и неизвестным фактическим напряжением; не объявлять неподтверждённые провода подключёнными.
- [X] T003 [P] Исправить README.md в Git root: исторические L298N/pins/автостарт/12 V не выдавать за Robot V2 baseline, дать ссылки на Robot_v2/BTS7960_WIRING.md и Robot_v2/specs/001-safe-motor-control/review.md; сохранить полезную историю как историю. Путь вне папки STM32 не подменять файлом Robot_v2/README.md.
- [X] T004 Создать переносимый C11 CMake/CTest harness в Robot_v2/Tests/CMakeLists.txt и fake timer/GPIO/time в Robot_v2/Tests/support/fake_robot_hw.c; команды выполнять от Git root, прошивку продолжать собирать через CubeIDE, до завершения нового протокола не требовать RNG/handshake для host и G0.

## Фаза 2 — Ранний левый энкодер (US4, P2, аппаратный диагностический инкремент)

Цель: подготовить второй encoder до сложного link foundation. Независимая проверка — ручное
вращение без силового питания, просмотр debugger; UART/RNG не нужны.

- [X] T005 [P] [US4] Написать Robot_v2/Tests/test_encoder.c: 16-/32-bit modular delta в обе стороны, half-range ambiguity, независимые знаки, int64 position/overflow, boot zero, gap >20 ms, stale >100 ms, missing/unverified flags; явно проверить, что отсутствие импульсов не доказывает ни исправный кабель, ни неподвижность.
- [X] T006 [US4] Добавить только TIM2 encoder PA15 CH1/PB3 CH2 AF1, prescaler 0, ARR 0xFFFFFFFF в Robot_v2/Robot_v2.ioc; сохранить TIM4 PB6/PB7 ARR 0xFFFF, TIM6, существующие PWM и LEFT_MOTOR_TEST=0; SWD PA13/PA14 сохранить, JTAG/SWO на PA15/PB3 отключить, затем регенерировать с сохранением USER CODE без добавления протокола/RNG как предпосылки.
- [X] T007 [US4] Реализовать Robot_v2/Core/Inc/robot_encoder.h и Robot_v2/Core/Src/robot_encoder.c: raw/previous unsigned соответствующей ширины, delta и position int64, отдельная полярность/достоверность/возраст каждого колеса, invalid continuity после превышения gap; ~1320 справа оставить approximate metadata, не переносить налево.
- [X] T008 [US4] Подключить чтение обоих счётчиков и согласованные debugger snapshots в USER CODE Robot_v2/Core/Src/main.c и Robot_v2/Core/Src/stm32f4xx_hal_msp.c: 10 ms nominal sample, gap <=20 ms и плановый envelope <=100000 decoded counts/s с будущим физическим доказательством; не выдавать недоказанную continuity за valid.
- [X] T009 [US4] Выполнить host encoder suite и доступную сборку после регенерации; записать результаты и оставшиеся неопределённости в Robot_v2/specs/001-safe-motor-control/validation.md. Сборка не означает подтверждение подключения левого encoder.
- [X] T010 [US4] При доступной плате без моторного питания вручную проверить PA15/PB3 слева, PB6/PB7 справа, знак каждого и независимое одновременное вращение; отдельно измерить левый counts/output revolution и воспроизвести ~1320 справа; записать метод/обороты/результат в Robot_v2/specs/001-safe-motor-control/validation.md. Без платы задача остаётся открытой; независимую host/G0 подготовку можно продолжать.

## Фаза 3 — Аппаратный слой и нормальный STOP (US1, P1)

Цель: переиспользовать существующий PWM, различить DISABLED/BRAKE и контролируемый commit.
Независимая проверка — fake traces, EN/PWM с физически снятым силовым питанием.

- [X] T011 [US1] Определить интерфейсы Robot_v2/Core/Inc/robot_hardware.h и Robot_v2/Core/Inc/robot_control.h: INIT_DISABLED/READY_DISABLED/DRIVE/BRAKE/LINK_DISABLED/FAULT_DISABLED, LEFT/RIGHT, режимы DISABLED/FORWARD/REVERSE/BRAKE, signed demand -100..100 и отдельные enable/brake/ошибка; нормальные выходы имеют одного владельца, fatal latch — приоритетный override.
- [X] T012 [P] [US1] Добавить Robot_v2/Tests/test_control_stop.c: boot disabled, reject before ready, STOP до первого MOVE после ready, repeated/persistent BRAKE, fresh MOVE из BRAKE, invalid input без изменения состояния, fatal > STOP > expiry > MOVE; DRIVE для теста задавать только fake harness, не незащищённой production-командой.
- [X] T013 [P] [US1] Добавить Robot_v2/Tests/test_hw_brake.c с различием pending/applied CCR: inhibit перед сменой выходов, commit low до EN, безопасный выход из BRAKE, отсутствие opposing drive и fatal перед re-enable; проверить, что CCR=0 само по себе не доказывает committed low; добавить модель <=1 ms physical-stage skew для парных обновлений и немедленного PD0–PD3 inhibit при fault без ожидания второй timer stage.
- [X] T014 [US1] Реализовать DISABLED и BRAKE в Robot_v2/Core/Src/robot_hardware.c по contracts/hardware.md, сохранив текущие TIM1/TIM3 PWM и распиновку: disabled EN low, normal brake оба inputs low после commit и EN high, без reverse-drive braking; любые re-enable проверяют fatal latch.
- [X] T015 [US1] Реализовать STOP/readiness в Robot_v2/Core/Src/robot_control.c; отдельный zero-demand BRAKE без автоматического timeout, reset/fatal дают DISABLED; интегрировать USER CODE Robot_v2/Core/Src/main.c без движения в normal build, LEFT_MOTOR_TEST оставить 0, диагностические действия не делать владельцами PWM.
- [X] T016 [US1] Разделить software atomic pair acceptance и физические timer commits в Robot_v2/Core/Inc/robot_hardware.h и Robot_v2/specs/001-safe-motor-control/contracts/hardware.md; реализовать и измерить утверждённый physical PWM/EN skew <=1 ms по FR-016 на реальных сигналах, не только timestamps CCR, без обещания механической одновременности; аварийный inhibit всех PD0–PD3 не ждёт timer sync; не обещать одинаковые фронты без доказательств.

  T016 progress 2026-12-13: raw .sal files decoded by Robot_v2/Tools/sal_t016.py.
  Worst paired PWM skew across both runs: 7.5 us + 0.5 us sample resolution = 8 us.
  EN pairs switch in the same sample on every step (< 0.5 us, one BSRR write).
  New PWM is on the pins 5-12 us before EN goes High. Forward/reverse of one wheel
  never High together (0 us overlap). Repeated identical BRAKE produces no edge.
  All measured stages PASS against the 1 ms limit; full per-step table and transition
  coverage in Robot_v2/specs/001-safe-motor-control/measurements/t016-g0.md.
  Still open: fault-origin-to-EN-Low latency (in Session 12 EN was already Low from
  the normal inhibit before the fault hook fired; that trace cannot show the fault
  moment — see T023 design note below), injected staging overrun on target, flashed
  ELF identity, analyzer logic threshold.
  T016 closed 2026-12-13 by the project owner. Repeat captures (Sessions 21/22) with
  the rebuilt G0 image SHA256 9ad3a738... gave the same 7.0-7.5 us paired PWM skew.
  The High level on all lines before Resume/after reset is undriven pins seen by the
  analyzer; driver EN inputs have 26 kOhm pull-downs (all four measured).
  Carried to T023/T024 (not shown by these traces): "emergency inhibit does not wait
  for timer sync" on target (code/host evidence only so far), fault-origin-to-EN-Low
  latency, staging-overrun injection on target. Analyzer threshold stays unrecorded.
- [X] T017 [US1] Проверить host state/adapter suite и доступные G0 EN/PWM/reset traces; записать <=100 ms brake onset и фактический skew либо unrun в Robot_v2/specs/001-safe-motor-control/validation.md. До измерительного подтверждения согласованного1 ms лимита полную приёмку не закрывать.

## Фаза 4 — Защита и независимое восстановление (US3, P1)

Цель: fatal/timeout раньше production MOVE; отдельно решить зависание control. G0 проверки
не зависят от UART/RNG. D-WDG утверждён как цель200 ms до фактического Low всех PD0–PD3; параметры32/79 остаются кандидатом до проверки LSI/startup/maximum shutdown.

- [X] T018 [P] [US3] Добавить Robot_v2/Tests/test_control_faults.c: movement lease 500 ms, disable <=600 ms, link error <=100 ms после обнаружения, tick wrap, persistent BRAKE при link loss, fault latch без normal clear и restart disabled; не подменять тест зависшего control выполнением timeout-кода.
- [X] T019 [US3] Реализовать scheduler-independent non-returning fatal disable в Robot_v2/Core/Src/robot_hardware.c с хуками USER CODE Robot_v2/Core/Src/main.c, Robot_v2/Core/Src/stm32f4xx_it.c и Robot_v2/Core/Inc/FreeRTOSConfig.h: EN PD0..PD3 low первыми при доступном clock, без ожиданий/RTOS/locks, затем best-effort debugger reason; охватить CPU/assert/startup/resource ошибки, а не считать существующий Error_Handler полным решением.
- [X] T020 [US3] Подключить checked startup ресурсов и единственный периодический 10 ms control owner в Robot_v2/Core/Src/main.c; реализовать lease/link/fatal transitions в Robot_v2/Core/Src/robot_control.c, сохраняя inhibited startup и BRAKE при обычной потере link; production MOVE пока закрыт.
- [X] T021 [US3] Проверить проектный выбор IWDG по согласованному FR-015 в Robot_v2/specs/001-safe-motor-control/review.md: все EN PD0–PD3 Low <=200 ms от последнего завершённого исправного control cycle, включая штатный DISABLED; учесть весь timeout/reset/output delay, external pull-downs и отсутствие feed без прогресса. Prescaler32/reload79 — кандидат; рассчитать применимые LSI min/max, startup/refresh minimum, максимальное отключение и debug/reset behavior до выбора параметров, без ослабления100 ms после detected fatal fault.
- [X] T022 [US3] После доказанного выбора параметров T021 реализовать IWDG в Robot_v2/Robot_v2.ioc, Robot_v2/Core/Src/main.c и Robot_v2/Core/Src/robot_hardware.c по FR-015: refresh в конце того же исправного завершённого control cycle, включая DISABLED, без ISR/стороннего unconditional feed; запуск до DRIVE/BRAKE, reset держит PD0–PD3 Low внешними pull-downs, normal debug не freeze watchdog, TIM6/LEFT_MOTOR_TEST=0 сохранить. Не подставлять32/79 без проверки и не считать этот пункт выполненным от согласования требования.
- [X] T023 [US3] Подготовить host и G0 fault-инъекции task freeze, IRQ-off, missing refresh, исправного DISABLED и fault-during-staging в Robot_v2/Tests/test_control_faults.c, Robot_v2/Tests/target/robot_fault_injection.c и test-конфигурации Robot_v2/.cproject; доказать normal-build exclusion hooks, измерять все PD0–PD3 Low <=200 ms от последнего исправного цикла с полным IWDG/reset delay, emergency inhibit не ждёт второй timer stage;32/79 остаётся кандидатом до actual min/max checks.

  T023 design note 2026-12-13: to measure fault-origin-to-EN-Low latency the test
  image must assert a spare GPIO pin High at the exact fault origin, so the analyzer
  can see it on the same time base as the four EN pins. A suitable pin is a free LED
  (e.g. LD3 PD13 or LD6 PD15) with motor power physically removed. The pin goes High
  just before robot_hw_fatal_disable() is called, and returns Low only after MCU reset
  (the reset itself clears GPIO outputs). The analyzer captures: origin pin (rising
  edge = tFAULT) and all four EN pins (latest falling edge of each pair = tEN_LOW).
  Required: |tEN_LOW - tFAULT| <=100 ms for a detected fatal fault (FR-008/SC-002).
  For the IWDG hang path the feed simply stops; tFAULT is the last IWDG refresh, and
  the full path to EN Low must be <=200 ms (FR-015/SC-009). These are two separate
  measurement scenarios. The existing Session 12 capture cannot serve for either: EN
  was already Low from the normal inhibit before run_fault fired.
  The GPIO marker belongs in the test image only; it must be compile-gated out of the
  normal build (same guard as ROBOT_G0_PAIR_PROBE / ROBOT_FAULT_INJECT).
  Rebuild the G0 probe ELF after the 2026-12-13 IWDG and USBH stack changes before
  any new board capture.

  T023 progress 2026-12-13 (preparation done; board measurement open, so the checkbox
  stays open until the owner decides):
  - Marker pin: PE7, not an LED on GPIOD and not PE0. PE0 is driven by the Discovery
    accelerometer interrupt output; PE7 is free and keeps the marker off the EN port.
  - Robot_v2/Tests/target/robot_fault_injection.c rewritten. The old draft skipped ONE
    refresh, which can never trigger the IWDG (cycle 10 ms, timeout >= about 54 ms).
    Scenarios now: 1 healthy DISABLED (5 s, must not reset), 2 task freeze, 3 IRQ-off,
    4 missing refresh (feeding stops for good), 5 detected fatal fault while driving.
    Hang scenarios start while the G0 probe drives (EN High); PE7 rises right after the
    last refresh, or right before the fatal call. Fault-during-staging uses the G0
    probe run_fault=1, which now also raises PE7 after the left commit.
  - STM32 port: Robot_v2/Tests/target/robot_fault_injection_stm32.c. main.c calls
    robot_fault_inject_cycle_end() instead of robot_hw_wdg_refresh() in this image only.
  - Host: Robot_v2/Tests/test_fault_injection.c, 10 cases (label fault_inject); the
    fake port now counts real watchdog refreshes and test_control_faults.c checks them.
    Host suite 87/87 PASS.
  - Test configuration: builder profile `fi` (Robot_v2/Tests/target/build_g0_pair_probe.py)
    and launch "Robot_v2 Fault Inject" instead of a new .cproject configuration (the
    .cproject was not changed). Normal and G0 images are checked to contain no
    fault-injection symbol. fi image PASS.
  - Board procedure: Robot_v2/Tests/target/FAULT_INJECTION.md. Measurement is T024.
  Board runs 2026-12-13 (see validation.md "T024: G0 fault-injection board runs"):
  hang scenarios reset at 80.1-80.2 ms, EN driven Low <= 82.7 ms after the last healthy
  cycle; detected fatal: EN Low 0.5 us; healthy DISABLED 5 s without reset.
  Reset reason confirmed as IWDG (RCC CSR IWDGRSTF=1 after clearing with RMVF).
  T023 and T024 closed by the project owner 2026-12-13. Still open for later acceptance:
  one board and one run per scenario (SC-002/SC-009 ask for 20), LSI worst case only by
  the T021 calculation, no powered-load run.

- [X] T024 [US3] Выполнить host fault suite и доступные G0 fatal probes; при реализованном D-WDG — отдельные reset/hang проверки; записать время до EN low, reset reason, отличие detected-fault и hang-recovery границ, либо blocker в Robot_v2/specs/001-safe-motor-control/validation.md.
- [X] T025 [US3] Принять software checkpoint в Robot_v2/specs/001-safe-motor-control/validation.md: прежние fault/lease тесты должны пройти до MOVE integration; D-WDG уже утверждён, но реализация/измерения остаются открытым gate для заявлений о полном hang recovery, а не поводом блокировать независимые parser/host задачи или отметить IWDG выполненным.

## Фаза 5 — Неблокирующий интерфейс и парные команды (US2, P2)

Цель: готовый стендовый протокол после ранних hardware checks. Сохраняются действующие
10 Hz и lease 500 ms, пока D-RATE не согласован. Билеты для движения (TICKET/GRANT) убраны
решением владельца 2026-12-16 (contracts/motor-link.md); T030/T031 ниже описаны как были выполнены,
код и тесты после этого изменены. Production dispatch открывается
только после защиты и готового полного software path; это не разрешение силового запуска.

- [X] T026 [US2] Оценить D-RATE в Robot_v2/specs/001-safe-motor-control/review.md: 10/20 Hz MOVE с 10 Hz telemetry, 115200 8N1, wire maxima и burst round-trip; показать 6900+1000=7900 B/s против 4800+4200+1000=10000 B/s, а также независимость ticket age от интервала предыдущего MOVE. Не менять частоту/lifetime/budget без согласованного обновления spec/plan/contracts/tasks.
- [X] T027 [P] [US2] Добавить Robot_v2/Tests/test_link_framing.c: CRC-32/ISO-HDLC check CBF43926 для 123456789, LF/optional CR, line <=256 B, exact spaces, uint64 overflow, signed percent -100..100, 32 uppercase hex boot/peer ID, invalid fields/fragmentation и interbyte gap >50 ms; tests не требуют hardware RNG.
- [X] T028 [US2] Настроить поздний link transport/RNG в Robot_v2/Robot_v2.ioc и USER CODE Robot_v2/Core/Src/main.c, добавить Robot_v2/Core/Inc/robot_link.h: USART2 PA2/PA3 115200 8N1 IRQ, bounded RX512/TX1024, <=4 normal events/cycle, ISR priorities согласно FreeRTOS; энкодерные G0 checks не переводить в зависимость от этой задачи.
- [X] T029 [US2] Реализовать framing/CRC и immutable timestamped events в Robot_v2/Core/Src/robot_link.c; семантические session/ticket/sequence/lease принадлежат только Robot_v2/Core/Src/robot_control.c; RNG nonce 128 bit выдавать при startup, ошибки RNG закрывают только готовность production interface/drive, не объявляют невозможными независимые motor-power-off diagnostics.
- [X] T030 [US2] Реализовать control-owned OPEN/tickets/commit в Robot_v2/Core/Src/robot_control.c: uint64 monotonic session/ticket/sequence без silent wrap, one-use MCU ticket <=100 ms, frame queue age <=100 ms, atomic pair+ticket+sequence+lease и ACK только после commit; invalid/old input не продлевает lease, STOP имеет отдельный bounded slot и приоритет, session replacement не снимает BRAKE.
- [X] T031 [P] [US2] Добавить Robot_v2/Tests/test_link_sessions.c и Robot_v2/Tests/test_control_move.c: old boot/session, consumed/expired/unseen-delayed tickets, STOP/MOVE batch, parser/control interleavings и fault-before-commit, -100/0/+100 и invalid pair, оба zero DISABLED, выход из BRAKE только fresh MOVE, отсутствие premature ACK/частичного acceptance; invalid STOP не должен подавлять корректный MOVE.
- [X] T032 [US2] Завершить направление/duty адаптер в Robot_v2/Core/Src/robot_hardware.c и Robot_v2/Tests/test_hw_drive.c: independent signs, zero inactive direction, ARR+1 для true100% где представимо, nonblocking committed-output transition и no overlap; software pair acceptance не означает physical simultaneous update, skew проверять по D-SKEW.
- [X] T033 [US2] Интегрировать MOVE dispatch в Robot_v2/Core/Src/main.c только после полного T029–T032 и software checkpoint T025; response/начало brake <=100 ms, lease500/disable600, normal LEFT_MOTOR_TEST=0, без raw blocking printf на link; отсутствие силового допуска не обходить тестовой production-командой.
- [X] T034 [US2] Реализовать Robot_v2/Tools/motor_bench.py и Robot_v2/Tools/requirements.txt: passive status без захвата сеанса, OPEN/ACK, move с явной duration и обновлением 10 Hz, STOP/observe и bounded errors; отправлять только самую новую команду, не копить очередь MOVE; self-test/fault hooks только в безопасной test-конфигурации.
- [X] T035 [US2] Выполнить host framing/session/move suites и доступные G0 UART/output probes; записать отсутствие automatic restart, реальные MOVE->ACK round-trip/queue bounds и ограничения доступа в Robot_v2/specs/001-safe-motor-control/validation.md; документация о наличии протокола не заменяет эти тесты.

## Фаза 6 — Телеметрия и достоверность (US4, P2, завершение)

Цель: объединить уже независимо проверяемые encoder в согласованную bounded обратную связь.

- [X] T036 [P] [US4] Добавить Robot_v2/Tests/test_telemetry.c: coherent int64 snapshots, independent wheels/signs, uint32 snapID+boot grouping, <=256 B/line, <=480 B/snapshot и <=210 B ACK including optional CR, stale >100 ms sample и missing complete set >200 ms; различать электрический BRAKE и физическую неподвижность.
- [X] T037 [US4] Реализовать immutable snapshot API в Robot_v2/Core/Src/robot_control.c и Robot_v2/Core/Inc/robot_control.h: оба actuator/encoder records, state/reason/session/seq/command age, RX/TX errors, bounded synchronization без torn64 и без UART-formatting внутри critical section; позицииboot0 и invalid continuity сохраняются отдельно.
- [X] T038 [US4] Реализовать STATE/ENC-L/ENC-R каждые100 ms в Robot_v2/Core/Src/robot_link.c: в текущем v1 normal<=6900 B/s, aux<=1000, total<=7900<8000<11520; приоритет complete snapshot/ACK, bounded auxiliary bursts; fatal halt не обещает UART, <=200 ms действует при работающих control/communication/link.
- [X] T039 [US4] Завершить passive status и отображение units/quality в Robot_v2/Tools/motor_bench.py, не заменяя активный session для наблюдения; не соединять разные snapID и не превращать missing/invalid encoder в нулевое движение; показывать измеренный правый масштаб и неизвестный левый отдельно.
- [X] T040 [US4] Запустить host telemetry suite и G0 проверку на плате (`motor_bench.py status`, колёса вручную, питание моторов снято): знаки, delta, оба колеса отдельно и вместе, задержки, случаи status unavailable. Левый энкодер уже проверен вручную в T010 (+1322 на оборот, правый -1320): если телеметрия это подтверждает, владелец разрешает поставить LEFT_ENCODER_HARDWARE_VERIFIED=true в Robot_v2/Core/Src/main.c (USER CODE), записать левый масштаб ~1322 отдельно от правого ~1320 в data-model.md, contracts/motor-link.md и motor_bench.py (вместо "rev unknown"). Правый масштаб на левый не переносить. Результаты в Robot_v2/specs/001-safe-motor-control/validation.md.

## Фаза 7 — Допуски и измерения до/после моторного питания

- [X] T041 Короткое решение D-GATE (владелец) в Robot_v2/specs/001-safe-motor-control/contracts/hardware.md и spec.md: порядок первого включения моторов G1 — лабораторный блок питания с ограничением тока, колёса в воздухе, одно колесо, предел duty и длительности, выключатель питания под рукой, без режимов, зависящих от энкодера. G1 только для первых запусков T045; общая приёмка обоих колёс остаётся полным G2.
- [X] T042 Выполнить полный host suite, доступный Debug build и regeneration/rebuild; проверить источники/USER CODE/module inclusion без ручного изменения Robot_v2/Debug/ и vendor sources; записать версии, ошибки и unrun в Robot_v2/specs/001-safe-motor-control/validation.md.
- [X] T043 До подачи моторного питания измерить на плате то, что ещё не измерено: период цикла 10 ms, время итерации (цель <=2 ms), разрыв выборки энкодера (<=20 ms), обратная связь <=200 ms, пачки UART и бюджеты кадров; >=25% запаса стека, >=2 KiB свободной кучи, фиксированные данные <=8 KiB (было 4 KiB, решение владельца 2026-12-24). Watchdog (T024) и сдвиг TIM1/TIM3 D-SKEW (T016) уже измерены на G0: не повторять, только сослаться. Результаты в Robot_v2/specs/001-safe-motor-control/validation.md.
- [X] T044 Выполнить применимый электрический допуск G2 либо явно утверждённый G1 из Robot_v2/specs/001-safe-motor-control/contracts/hardware.md: измеренное напряжение, motor/module ratings и буферы, reset EN pull-downs, common ground/logic levels, независимое снятие питания, secured unloaded drivetrain и токовые ограничения; без доказательств оставить задачу открытой и не запускать моторы.
- [X] T045 Только после допуска T044 провести предусмотренные им ограниченные single-wheel проверки actual DISABLED/BRAKE/direction/duty на ток-ограниченном питании, без подмены BRAKE reverse-drive; записать фактические current/output traces и роль G1/G2 в Robot_v2/specs/001-safe-motor-control/validation.md, не объявлять ограниченный G1 общей приёмкой.
- [ ] T046 Во время запусков T045 и после них (тот же стенд, без отдельной сессии) повторить замеры T043 с работающими моторами и нагрузкой связи: помехи, разрывы выборки, сроки STOP/fault/expiry, watchdog/hang, физический сдвиг, потери UART, стек/куча. Проверить предел скорости энкодера (100000 counts/s, разрыв <=20 ms) и только при доказательстве разрешить владельцу поставить LEFT/RIGHT_ENCODER_RATE_VERIFIED=true в Robot_v2/Core/Src/main.c (без этого позиция колёс всегда невалидна). Сравнение с T043 в Robot_v2/specs/001-safe-motor-control/validation.md; результаты G0 на powered режим не переносить.
- [ ] T047 Только при полном G2, подтверждённых D-WDG 200 ms/D-SKEW 1 ms и обоих рабочих энкодерах выполнить SC-001..SC-010 из Robot_v2/specs/001-safe-motor-control/quickstart.md. Повторы (20 стартов/сбросов, 20 смен направления на колесо, 20 наблюдений BRAKE >=60 s) — это числа из spec.md: запускать сценарием motor_bench.py, а не вручную; BRAKE наблюдать на обоих колёсах одновременно. Уменьшить числа можно только отдельным решением владельца с правкой spec.md. Каждый непроведённый пункт остаётся открытым в validation.md.
- [ ] T048 Простая проверка нагрева в пределах допуска: ток и температура драйверов BTS7960 и моторов при повторных торможениях с типичной скорости и при BRAKE под типичной нагрузкой робота, на реальном питании. Прекратить тест при превышении паспортных пределов. Записать запас или блокер в Robot_v2/specs/001-safe-motor-control/validation.md. Полная тепловая квалификация вне этой фичи: 60 s не доказывают бесконечную пригодность.
- [ ] T049 Повторно сверить Robot_v2/BTS7960_WIRING.md и README.md с конечным ioc и evidence; обновить Robot_v2/specs/001-safe-motor-control/quickstart.md, plan.md и validation.md реальными командами/решениями/результатами, проверить FR/SC coverage и согласованность constitution/spec/contracts; не закрывать conditional/physical задачи без доказательств, не создавать коммиты/merge/deploy.

## После этой фичи — подготовка к ROS 2 (не задачи 001)

Нужно для драйвера ros2_control на Raspberry Pi 5; оформить отдельной фичей после T049:
- регулятор скорости колёс (ПИД по энкодерам) на STM32: ROS задаёт скорость колёс в рад/с, а MOVE сейчас задаёт процент ШИМ без обратной связи;
- телеметрия 20–50 Hz для одометрии (сейчас 10 Hz) и, для этого, более быстрый UART (например 460800) или более короткие строки;
- время STM32 (ms) в каждом снимке, чтобы скорость считалась по времени платы, а не по времени приёма на Pi;
- согласовать ритм MOVE драйвера ROS с протоколом (сейчас 10 Hz, lease 500 ms).

## Dependencies & Execution Order

T000–T004 -> ранний US4 T005–T009 -> US1 T011–T017 -> US3 T018–T025 ->
US2 T026–T035 -> завершение US4 T036–T040 -> T041–T049.
T010 — ранняя физическая ручная проверка; при отсутствии платы остаётся открытой, не блокируя
fake arithmetic/adapter/parser работу. Она обязательна для full G2, а не для G0 host.
T021 выбирает и обосновывает параметры уже утверждённого watchdog требования; T022/T023 требуют такого обоснования, а не нового согласования200 ms цели. Это не запрещает независимую parser/host работу. Успешное согласование D-WDG/D-SKEW не является их аппаратной приёмкой.
T026 не меняет v1 автоматически: в software используется текущий согласованный контракт.
T041 не разрешает G1 сам по себе — результатом должно быть явное решение с общей синхронизацией.
T043 — non-powered baseline; T046 — powered повторение вместе с T045 после T044. T047 требует G2,
оба encoder и согласованные решения. T048 может идти после initial brake checks T045 в
пределах допуска; не требует заранее поставить «полная приёмка» в T047. T049 собирает всё.

## Independent Test Criteria / MVP

| Инкремент | Самостоятельная ценность и проверка |
|-----------|-----------------------------------|
| Ранний US4 | Подготовленный TIM2 и два независимых raw/delta/position через debugger; ручное вращение без силового питания и без link/RNG |
| US1 | Сохранённый disabled boot, STOP/BRAKE и committed PWM traces на fake/G0 |
| US3 | Fatal/expiry отключение на fake/G0; watchdog/hang <=200 ms до PD0–PD3 Low, измерения после реализации |
| US2 | Парные signed команды, framing/session/sequence/priority и output traces без силового питания |
| Полный US4 | Coherent telemetry, validity/age обоих колёс, не выводящая standstill из duty/нулевых импульсов |

Ближайший практический MVP: T000–T010 с реально доступным оборудованием для T010;
сейчас это план, а не инструкция подключать/прошивать/вращать на этом этапе разговора.

## Parallel Execution Examples

После T001: T003 (README) можно вести параллельно с T002 (wiring); файлы разные.
После T004/T011: тесты US1 T012/T013 — отдельные файлы, общий harness уже готов.
US3 T018 использует отдельный test file; не менять одновременно shared control/hw/main.
После T026: T027 framing tests независимы от будущего RNG target configuration; T031 только
после interface freeze T029/T030. После encoder/API freeze T036 telemetry tests независимы
от форматирования peer. Никаких заявлений о независимости задач, правящих один shared файл.

## Implementation Strategy

Сначала сохранить факты и исправить wiring документацию, затем encoder G0, потом безопасный
hardware adapter и защиты, только затем production link. D-WDG200 ms/D-SKEW1 ms утверждены и внесены в spec/plan/contracts; их реализация/приёмка остаются открытыми. D-RATE/D-GATE сначала явно согласуются, потом реализуются; не интерпретировать task checkbox
как согласование новых требований. В обычной сборке LEFT_MOTOR_TEST всегда 0.
Завершение host/документации не выдавать за физическую приёмку. Каждый checkpoint содержит
точные результаты либо blocker; baseline-сборка T001 выполнена изолированно; платы/моторных испытаний не было. Результаты — в validation.md.
