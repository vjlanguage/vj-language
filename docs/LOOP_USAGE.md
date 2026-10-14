# Loop Usage

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document explains how to use the repository loop subsystem for long-running stage work.

The loop system is designed around three ideas:

1. stage isolation
2. template-driven prompt/skill/state generation
3. thin per-stage launcher scripts over one shared runner

The current repository supports at least:

- `stage9`
- `stage10`

Each stage runs from its own config, runtime files, and log directory. Running one stage must not require editing another stage's prompt, state, or skill files.

Loop settings belong in `.env`. `make loop-auto` and `scripts/loop/loopctl.py` load that file on startup. Shell or `make VAR=...` still override `.env` for a one-off run. If a key is absent from both, `scripts/loop/loop-runner.sh` supplies the same defaults.

## Architecture

### Core files

- [scripts/loop/loopctl.py](../scripts/loop/loopctl.py)
- [scripts/loop/loop-runner.sh](../scripts/loop/loop-runner.sh)
- [scripts/loop/stage9-loop-turn.py](../scripts/loop/stage9-loop-turn.py)

### Templates

- [scripts/loop_templates/prompt.txt.tpl](../scripts/loop_templates/prompt.txt.tpl)
- [scripts/loop_templates/skill.md.tpl](../scripts/loop_templates/skill.md.tpl)
- [scripts/loop_templates/state.md.tpl](../scripts/loop_templates/state.md.tpl)

### Stage configs

- [scripts/loop_stages/stage9.json](../scripts/loop_stages/stage9.json)
- [scripts/loop_stages/stage10.json](../scripts/loop_stages/stage10.json)

### Thin stage launchers

- [scripts/loop/stage9-loop-auto.sh](../scripts/loop/stage9-loop-auto.sh)
- [scripts/loop/stage9-loop-status.sh](../scripts/loop/stage9-loop-status.sh)
- [scripts/loop/stage9-loop-events.sh](../scripts/loop/stage9-loop-events.sh)
- [scripts/loop/stage10-loop-auto.sh](../scripts/loop/stage10-loop-auto.sh)
- [scripts/loop/stage10-loop-status.sh](../scripts/loop/stage10-loop-status.sh)
- [scripts/loop/stage10-loop-events.sh](../scripts/loop/stage10-loop-events.sh)
- [scripts/loop/stage10-loop-logs.sh](../scripts/loop/stage10-loop-logs.sh)

## How it works

### 1. Stage config is the source of truth

Each stage config defines:

- stage name
- completion signal
- doc list
- queue order
- loop rules
- initial active item
- initial state text

You should change stage behavior by editing the stage config first, not by hand-editing generated runtime files.

### 2. Templates render runtime files

`loopctl.py` renders a stage-specific:

- prompt
- skill
- state

into:

- `scripts/loop_runtime/<stage>/prompt.txt`
- `scripts/loop_runtime/<stage>/skill.md`
- `scripts/loop_runtime/<stage>/state.md`

These are generated runtime artifacts for the current stage.

### 3. The shared runner executes the loop

The shared runner:

- loads the generated prompt
- loads the generated skill
- points at the generated state file
- writes stage-specific logs
- enforces timeout / stall / fallback / completion logic

The runner is generic. Stage-specific behavior comes from config and rendered runtime files.

## Daily usage

### Stage 9

Start:

```bash
make loop-auto
```

or the stage-specific shortcut:

```bash
make stage9-loop-auto
```

Status:

```bash
make stage9-loop-status
```

Events:

```bash
make stage9-loop-events
```

### Stage 10

Start:

```bash
make loop-auto
```

or:

```bash
make stage10-loop-auto
```

Status:

```bash
make stage10-loop-status
```

Events:

```bash
make stage10-loop-events
```

Latest log:

```bash
make stage10-loop-logs
```

## Direct `loopctl.py` usage

Render runtime files only:

```bash
python3 scripts/loop/loopctl.py render stage10
```

Run the loop:

```bash
python3 scripts/loop/loopctl.py auto
python3 scripts/loop/loopctl.py auto stage10
```

Preview the resolved runtime without actually starting the loop:

```bash
python3 scripts/loop/loopctl.py auto stage10 --dry-run
```

Show status:

```bash
python3 scripts/loop/loopctl.py status stage10
```

Follow events:

```bash
python3 scripts/loop/loopctl.py events stage10
```

Show runtime paths:

```bash
python3 scripts/loop/loopctl.py paths stage10
```

## Configuration

Write loop settings in `.env`. Do not export a long list of variables for normal use.

```bash
# .env
LOOP_STAGE=stage10
LOOP_MODEL=gpt-5.3-codex-spark
LOOP_FALLBACK_MODEL=gpt-5.4
LOOP_PAUSE_SECONDS=1
LOOP_TURN_TIMEOUT_SECONDS=7200
LOOP_HEARTBEAT_SECONDS=300
LOOP_STALL_SECONDS=120
LOOP_RETRY_SECONDS=10
LOOP_FAILURE_BACKOFF_THRESHOLD=3
LOOP_FAILURE_BACKOFF_SECONDS=300
LOOP_FAILURE_STOP_THRESHOLD=6
LOOP_COMPLETION_SIGNAL_THRESHOLD=3
```

Then:

```bash
make loop-auto
```

Optional `.env` overrides, all respected if set:

- `LOOP_COMPLETION_SIGNAL_TEXT`
- `LOOP_LOG_DIR`
- `LOOP_PROMPT_FILE`
- `LOOP_STATE_FILE`
- `LOOP_SKILL_FILES`
- `LOOP_LOG_CHECK_SCRIPT`
- `LOOP_RUNTIME_DIR_STAGE10` (and the matching key for other stages)

One-off override still works, and wins over `.env`:

```bash
make LOOP_MODEL=gpt-5.4 loop-auto
```

`MODEL` is an alias for `LOOP_MODEL`. If a path or signal key is unset, `loopctl.py` fills the stage default.

## Runtime directories

### Generated runtime files

- `scripts/loop_runtime/stage9/`
- `scripts/loop_runtime/stage10/`

### Logs

- `logs/stage9-loop/`
- `logs/stage10-loop/`

This isolation is intentional. One stage should not overwrite another stage's state or prompt.

## Recommended workflow

### When updating rules for an existing stage

1. Edit the stage config in `scripts/loop_stages/<stage>.json`
2. If the shared wording should change for every stage, edit the template in `scripts/loop_templates/`
3. Re-render:

```bash
python3 scripts/loop/loopctl.py render stage10
```

4. Start the stage loop again

### When adding a new stage

1. Create a new config:
   - `scripts/loop_stages/stage11.json`
2. Reuse the shared templates
3. Add a thin launcher script:
   - `scripts/loop/stage11-loop-auto.sh`
4. Optionally add `Makefile` shortcuts
5. Render and run:

```bash
python3 scripts/loop/loopctl.py render stage11
python3 scripts/loop/loopctl.py auto stage11
```

## Rules for maintainers

- Do not manually turn one stage's runtime file into the source of truth for another stage.
- Do not hand-edit generated prompt/skill/state files as the primary maintenance path.
- Do not copy large runner logic into each stage script.
- Keep stage wrappers thin.
- Keep stage behavior in config.
- Keep shared wording in templates.
- Keep orchestration logic in Python/shell core utilities.

## Completion behavior

Each stage has its own completion signal.

Examples:

- `STAGE9_COMPLETE`
- `STAGE10_COMPLETE`

Completion signals live in stage config, so stages do not share one hard-coded stop token.

## Logs and health model

The runner records:

- per-turn logs
- event logs
- completion hits
- retry/backoff events
- model fallback events
- stall events

This makes it possible to inspect one stage without disturbing another one.

## Troubleshooting

### The wrong stage prompt seems to be running

Check:

```bash
python3 scripts/loop/loopctl.py paths stage10
```

Confirm the runtime prompt/state/skill paths match the stage you intended to run.

### A stage keeps using stale rules

Re-render the stage:

```bash
python3 scripts/loop/loopctl.py render stage10
```

Then restart the loop.

### The loop is stopping too early or too late

Check the stage config:

- completion signal
- initial state
- queue rules

Then check the shared runner:

- [scripts/loop/loop-runner.sh](../scripts/loop/loop-runner.sh)
- [scripts/loop/stage9-loop-log-check.py](../scripts/loop/stage9-loop-log-check.py)

## Current Stage 10 entrypoint

The current product queue is defined by:

- [stage10-overview.md](stages/stage10-overview.md)
- [stage10-vscode-vj.md](stages/stage10-vscode-vj.md)
- [stage10-vjblog.md](stages/stage10-vjblog.md)
- [stage10-website.md](stages/stage10-website.md)

That means Stage 10 work should now start from the Stage 10 loop, not from the old Stage 9 closure flow.
