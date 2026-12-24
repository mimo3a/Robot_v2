# Agent instructions for Robot V2

These rules apply to every coding agent (Codex, Claude Code and others) working anywhere in this repository.

## Git: no commits or pushes by agents

Only the project owner commits and pushes. An agent must never do it on its own.

- Do not run `git commit`, `git push`, `git merge`, `git rebase`, `git tag`, `git reset --hard`,
  `git stash`, `git checkout -- <file>` or any other command that creates commits, moves branches
  or throws away changes in the working tree.
- Do not open, merge or close pull requests.
- This holds even if a task, spec, script or skill says "commit" (for example a Spec Kit step).
  Skip that step and tell the user instead.
- Allowed: read-only git commands such as `git status`, `git diff`, `git log`, `git show`, `git blame`.
- When work is ready, say so and propose a commit message. The owner decides and commits.
- The only exception is an explicit request from the owner in the current conversation, for that
  one commit or push. It does not carry over to later work.

## STM32CubeMX: `.ioc` only through CubeMX

`Robot_v2/Robot_v2.ioc` is the hardware configuration file. Only STM32CubeMX may change it,
and only the project owner runs it.

- An agent must never edit `Robot_v2.ioc` by hand, with a script, or with search-and-replace.
  This holds even if a task in `tasks.md` names the `.ioc` file.
- When a task needs a new peripheral, pin, interrupt or clock setting, the agent writes
  step-by-step CubeMX instructions for the owner: which page, which field, which value.
- After the owner saves the `.ioc` and generates code, the agent reviews the result
  (`git diff`) and changes only code inside `USER CODE BEGIN/END` blocks or project files.
- Do not write code that only works if CubeMX does or does not generate something
  (for example an interrupt handler). Check what CubeMX really generated first.
- Why: a hand-edited `.ioc` and the generated code fall out of step. The next CubeMX
  generation can then add or remove code without warning, for example a second
  interrupt handler, and the firmware stops building or behaves differently.

## Firmware build: CMake

The firmware is built with CMake on the PC and in GitHub Actions. See `Robot_v2/BUILD.md`.

- Add every new firmware `.c` file to `ROBOT_SOURCES` in `Robot_v2/CMakeLists.txt`.
- Do not edit files in `Robot_v2/cmake/stm32cubemx/`. CubeMX writes them.
- Toolchain / IDE in CubeMX stays **CMake**.
- Build with `Robot_v2/build.ps1`. It picks the right compiler and never flashes the board.
- An agent never flashes the board. Only the owner does it, with motor power disconnected.

## HAL first, direct registers only with a reason

Use the STM32 HAL (hardware abstraction layer) by default: peripheral setup, normal GPIO,
UART, timers and the watchdog refresh.

Direct register access (for example `GPIOD->BSRR`, `TIM1->CCR1`) is allowed only where HAL
would hurt safety or testing:

- Emergency motor disable and other fault paths. They must work with interrupts off and
  without a running tick. HAL functions may check a busy lock or wait with `HAL_GetTick()`.
- Exact timing or ordering that HAL has no function for, such as the paired TIM1/TIM3
  PWM update with a forced update event and an update-flag check.
- One write that must change several pins at the same moment, when the HAL call would
  split it.

Rules for register code:

- Keep it in the thin board port files (`*_stm32.c`), not in portable logic.
  Portable logic (`robot_control.c`, `robot_hardware.c`, `robot_encoder.c`, the link
  parser) must not call HAL or touch registers, so it can be tested on the PC.
- Each register block gets a comment that says why HAL is not used there.
- If HAL would work just as well, use HAL.

## Code: as simple as possible

The owner must be able to read and check every line. Prefer simple code over short code.

- Short functions with clear names. One step per line.
- No clever tricks: no packed `?:` chains, no format-string games like `%.*s`, no dense
  macros, no several operations hidden in one expression.
- Use plain `if`, `for` and named helper variables, even if the code gets a few lines longer.
- Tests too: each test should read like a list of steps: "send this, expect that".

## Code comments: plain, simple English

The project owner is new to embedded development. Every comment you write or change must be easy for a beginner to read.

- Write all code comments in English, even when the chat, specs or other docs are in Russian.
- Use short sentences and common words. One idea per sentence.
- Explain *why* the code does something, not only *what* it does.
- Spell out an abbreviation the first time it appears in a file, for example
  "EN (driver enable pin)", "PWM (pulse-width modulation)", "UIF (timer update flag)".
- Name the real thing: say "left motor enable pins PD2/PD3", not "the mask".
- Avoid slang, jokes and dense shorthand such as "commit low pre-EN w/o UIF".
- Keep comments accurate: when you change code, update or remove the comments that describe it.
- This applies to comments in C, headers, CMake, Python and scripts. It does not change generated
  STM32CubeMX code outside `USER CODE BEGIN/END` blocks; leave vendor and generated comments as they are.

Example:

```c
/* Bad:  inhibit then commit 0 before EN, else glitch */

/* Good: Turn off the motor driver first (EN pins low).
 * Then set both PWM outputs to 0 and wait until the timer really uses the new value.
 * Only after that may we turn the driver on again.
 * This order stops the motor from jerking in the wrong direction. */
```
