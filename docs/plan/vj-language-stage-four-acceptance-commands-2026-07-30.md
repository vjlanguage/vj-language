# VJ Stage Four — Acceptance Commands

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-037.1`, `VJLANG-LT-037.2`  
**Status:** Repeatable Stage Four acceptance command set locked for server,
game, and tool products.

## Clean-workspace verification (037.1)

Each product gate builds/runs without relying on developer `PATH` for the
native binary execution step (clean-env where owned):

| Product | Clean / product gate |
|---|---|
| Server | `make check-vj-stage-four-server` (`check_vj_stage_four_server_clean_env.sh`) |
| Game | `make check-vj-stage-four-game` (+ runtime/host contracts) |
| Tool | `make check-vj-stage-four-tool-acceptance` (includes clean-env) |

## Full gate set (037.2)

```text
make check-vj-stage-four-server
make check-vj-stage-four-server-concurrency-gc
./scripts/checks/stages/check_vj_stage_four_server_acceptance.sh
make check-vj-stage-four-game
make check-vj-stage-four-game-runtime
make check-vj-stage-four-game-host
make check-vj-stage-four-tool
make check-vj-stage-four-tool-cli
make check-vj-stage-four-tool-acceptance
```

Entry point:

```text
./scripts/checks/stages/check_vj_stage_four_acceptance.sh
make check-vj-stage-four-acceptance
```

## Forbidden

1. Skipping any product lane and claiming Stage Four acceptance.
2. Treating clean-env green as a portable release bundle (`039`).
3. Claiming FPS/hard-RT/HTTP Express product identity from these fixtures.

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_acceptance.sh
```
