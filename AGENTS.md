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
