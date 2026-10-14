# Stage 9 Loop Engineering

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document defines the repeatable execution loop for Stage 9.

Current status: Stage9 is complete on the current documented scope. The loop is now in closure/handoff mode by default and must not reopen completed Stage9 items unless a human adds a new unchecked Stage9 checkbox.

The goal is to let a small model run the same Stage 9 cycle continuously without drifting:

- read the current stage truth
- walk the remaining release queue in document order
- keep the same execution item active until it is complete
- advance the current execution item even if it spans multiple turns
- test
- update docs
- commit

When Stage9 reaches full documented completion, the loop goal changes:

- preserve the completed queue state
- stop unattended Stage9 turns cleanly
- hand off future work to a new post-Stage9 / Stage10 queue

The launcher now prefers the project-local skill at
`.codex/skills/stage9-loop-engineering/SKILL.md`
before applying the turn prompt, so the hidden-directory skill acts as the local source of loop rules.

The loop also keeps a small persistent state file:

- `scripts/loop/stage9-loop-state.md`
- it captures the current focus, last completed turn, blockers, and stop criteria
- each successful turn should update it before commit

## Non-Negotiable Loop Rules

- If `scripts/loop/stage9-loop-state.md` says `Current active item: none; the Stage 9 release queue is complete on the current documented scope`, stop. Do not reopen Stage9 from this loop contract alone.
- Read the four Stage 9 docs before every turn:
  - `docs/stages/stage9c-express-execution-todo.md`
  - `docs/stages/stage9c-express-commercial-readiness.md`
  - `docs/stages/stage9-ga-launch-gate.md`
  - `docs/stages/stage9-product-release-todo.md`
- Compare the current Express surface against Node Express philosophy:
  - small entrypoint
  - single runtime ownership
  - explicit middleware lifecycle
  - explicit error lifecycle
- Prefer VJ Language C++ source-layer root cause fixes first.
- Then do framework-surface cleanup only after the C++ source-layer root cause has been checked and ruled out for the current item.
- Do not use compatibility patches or workaround code.
- Prefer focused regression tests only for ordinary turns.
- If the current active item itself is a written stress/repeat-run closure child and `scripts/loop/stage9-loop-state.md` records global authorization for the remaining closure lanes, run that exact lane directly.
- Do not invent new stress/repeat-run work outside the current active item.
- Do not rewrite a globally authorized closure lane back into `explicit stress turn required`, `no-stress stall`, or equivalent wording.
- Work through the remaining release queue in document order:
  1. `docs/stages/stage9c-express-commercial-readiness.md`
  2. `docs/stages/stage9-ga-launch-gate.md`
  3. `docs/stages/stage9-product-release-todo.md`
- The active work unit must be the exact text of the smallest already-written unchecked checkbox, not an umbrella parent heading.
- If an umbrella parent has closure checklist / subtasks / child checkboxes, the loop must promote the first actionable unchecked child into the active item and keep the parent only as context.
- If an umbrella parent is still too broad and has no actionable child checkbox, the loop must first split that parent into actionable child checkboxes before resuming code execution.
- Do not skip a current execution item just because another item looks smaller.
- If the current execution item is not complete in one turn, leave it active and continue it next turn.
- If the same execution item spends multiple turns only on harness/test hardening and still produces no new checkbox closure, treat that as a stalled lane rather than valid progress.
- When that stall happens, do not keep polishing the same lane: execute the exact already-authorized closure lane if one exists in loop state; otherwise run one explicitly requested stress-closing turn for that item, or move to the next remaining item that can be closed on the focused lane.
- Do not widen scope mid-turn unless the current change is provably the same surface and the same owning module.
- Test the exact surface affected by the task.
- Update only the corresponding Stage 9 docs for the current execution item.
- Commit immediately after the test passes.
- Do not count `governance`, `harden`, `chore`, docs-only cleanup, or loop-maintenance work as progress unless it closes the current smallest checkbox itself.

## Task Selection Order

Choose the next task by priority:

1. Language/runtime root cause
2. `express/mod` facade shrink
3. owning-module cleanup
4. test import/source alignment
5. release-doc sync for the same code change
6. commit

If multiple tasks are possible within the current execution item, choose the safest remaining step that still advances that item.

Do not switch to another execution item until the current one is complete.

## One-Turn Execution Contract

Every loop turn must produce:

- one release-item code change or partial advance
- one exact child-checkbox advance
- one focused test result
- one documentation update tied to that execution change
- one git commit
- one explicit note of the exact surface changed, the parent umbrella item, and the exact child checkbox text

If a turn cannot complete the whole item, record the partial progress, keep the same item active, and continue next turn instead of rotating to a different item.

## Canonical Mini-Model Prompt

Use this prompt for each repeated turn, including mini models:

```text
Continue the Stage9 loop.

Read `scripts/loop/stage9-loop-state.md` first, and focus only on the current active item and the most recent result.

Hard rules:
- `current active item` must be the exact text of the smallest unfinished checkbox that already exists in a Stage9 document. Do not keep using an umbrella heading as the active item.
- If the current umbrella item already has a closure checklist, subtasks, or smaller unfinished child items, you must select the first unfinished child item and write its exact text into `scripts/loop/stage9-loop-state.md`.
- If the current umbrella item does not yet have an executable smallest child item, split the document first and turn that umbrella item into checkable child items. Do not continue writing code directly against the umbrella heading.
- Check the `VJ Language C++ source-layer root cause` first. Until you confirm the root cause is not there, do not switch to the Express framework layer, the VJ application layer, or test glue.
- Default to focused regression only for ordinary turns.
- If the current active item itself is a written stress/repeat-run closure child and `scripts/loop/stage9-loop-state.md` records global authorization for the remaining closure lanes, run that exact lane directly.
- Do not invent new stress beyond the current active item.
- Do not rewrite a globally authorized lane back into `explicit stress turn required`, `no-stress stall`, or equivalent wording.
- Do not do documentation cleanup, README cleanup, or loop-maintenance work unless it is directly bound to closure of the current execution item.
- This turn should advance only one verifiable increment of the current item: change code, run one test, update the corresponding document and `scripts/loop/stage9-loop-state.md`, and commit if possible.
- `most recent result` must explicitly record the document path, the parent umbrella item, the exact current smallest checkbox text, and the verification command used in this turn.
- If the current item is not finished yet, keep it as the current item for the next turn. Do not switch topics.
- If the same gate item has spent multiple consecutive turns only on harness/test hardening without any new checkbox closure, execute the exact already-authorized closure lane if one exists in loop state; otherwise request one stress run or switch to the next remaining item that can be closed on the focused lane.
- Do not count `governance`, `harden`, `chore`, docs-only cleanup, or loop-maintenance work as progress unless it closes the current smallest checkbox itself.
- If Stage9 is ready to close, output exactly one standalone line: `STAGE9_COMPLETE`.
```

## Mini Model Prompt

Use this shorter prompt when you want the loop to stay extremely stable for a small model:

```text
Continue the Stage9 loop.
Read `scripts/loop/stage9-loop-state.md` first, and focus only on the current active item and the most recent result.
Check the `VJ Language C++ source-layer root cause` first. Until you confirm the root cause is not there, do not switch to the Express framework layer, the VJ application layer, or test glue.
Default to focused regression only for ordinary turns.
If the current active item itself is a written stress/repeat-run closure child and loop state records global authorization for the remaining closure lanes, run that exact lane directly.
Do not rewrite a globally authorized lane back into `explicit stress turn required`, `no-stress stall`, or equivalent wording.
This turn should advance only one verifiable increment of the current item: change code, run one test, update the corresponding document and `scripts/loop/stage9-loop-state.md`, and commit if possible.
If the current item is not finished yet, keep it as the current item for the next turn. Do not switch topics.
If the same gate item has spent multiple consecutive turns only on harness/test hardening without any new checkbox closure, execute the exact already-authorized closure lane if one exists in loop state; otherwise request one stress run or switch to the next remaining item that can be closed on the focused lane.
If Stage9 is ready to close, output exactly one standalone line: `STAGE9_COMPLETE`.
```

## Output Shape Per Turn

The expected output from each turn is:

- the task completed
- the exact files changed
- the focused test that was run
- the commit hash
- the docs updated

## Stop Conditions

Stop the loop when one of these is true:

- `scripts/loop/stage9-loop-state.md` already reports that the Stage 9 release queue is complete on the current documented scope
- the next task would need compatibility code
- the affected area requires a broader design decision
- the current execution item is genuinely blocked and cannot be advanced further without external input
- the current execution item has stalled into repeated harness/test hardening without new checkbox closure and needs either explicit stress closure or queue rotation

At that point, keep the same execution item active and wait for the blocker to clear before continuing.

## One-Command Launcher

Run this from the repository root to start the loop with the default mini model:

```bash
make stage9-loop-auto MODEL=gpt-5.4-mini
```

## Auto-Run And Logs

Start continuous unattended turns with persistent logs:

```bash
make stage9-loop-auto
```

Follow the latest loop log in another terminal:

```bash
make stage9-loop-logs
```

Follow loop-level alerts and failure streaks:

```bash
make stage9-loop-events
```

Show the current loop health summary:

```bash
make stage9-loop-status
```

Useful environment overrides:

```bash
LOOP_MODEL=gpt-5.4-mini make stage9-loop-auto
LOOP_LOG_DIR=/tmp/stage9-loop make stage9-loop-logs
LOOP_PAUSE_SECONDS=2 make stage9-loop-auto
LOOP_TURN_TIMEOUT_SECONDS=7200 make stage9-loop-auto
LOOP_HEARTBEAT_SECONDS=300 make stage9-loop-auto
LOOP_RETRY_SECONDS=10 make stage9-loop-auto
LOOP_FAILURE_BACKOFF_THRESHOLD=3 make stage9-loop-auto
LOOP_FAILURE_BACKOFF_SECONDS=300 make stage9-loop-auto
LOOP_FAILURE_STOP_THRESHOLD=6 make stage9-loop-auto
LOOP_COMPLETION_SIGNAL_THRESHOLD=3 make stage9-loop-auto
LOOP_COMPLETION_SIGNAL_TEXT=STAGE9_COMPLETE make stage9-loop-auto
```

Behavior:

- each turn writes its own timestamped log file
- each turn reads and updates `scripts/loop/stage9-loop-state.md`
- loop-level retry and failure alerts are appended to `stage9-loop-events.log` in key-value form
- if a turn runs too long, the runner terminates it and retries the same turn
- if repeated failures cross the stop threshold, the loop stops and asks for manual intervention
- repeated failures beyond the backoff threshold pause longer before retrying
- if completion signals appear in consecutive successful turns, the loop stops automatically; the canonical signal token is a standalone `STAGE9_COMPLETE` line
- while a turn is active, the runner prints heartbeat lines so you can see it is still alive
- the console-facing control lines use ANSI colors when the terminal supports them
