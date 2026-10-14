# VJ Language Foundation Stage Four Acceptance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Scope:** `VJLANG-LT-028` through `VJLANG-LT-037`  
**Acceptance owner:** VJ Language Foundation long-term task list  
**Owner task:** `VJLANG-LT-037.5`

## Result

Stage Four is accepted for three durable product validations:

1. Server — config/log/TCP/DB/tasks/shutdown with failure injection;
2. Game — headless frame loop with synthetic input and host-contract deferrals;
3. Tool — scan/diagnostic/cancel/progress/CLI failure matrix with VM/native
   acceptance.

Developers can exercise these products on VM and native without inventing
HTTP/Express, graphics backends, or public `std.args` as Stage Four identity.

## Evidence commands

```text
make check-vj-stage-four-acceptance
```

That entry point runs the locked command set in
[`docs/plan/vj-language-stage-four-acceptance-commands-2026-07-30.md`](../plan/vj-language-stage-four-acceptance-commands-2026-07-30.md),
plus durability and root-cause log contracts.

## Public / plan documentation

- Server/game/tool fixture requirements and regression preservation plans under
  `docs/plan/vj-language-stage-four-*-2026-07-30.md`
- Tool parity matrix row indexed from
  [`docs/plan/vj-language-vm-native-parity-matrix-2026-07-29.md`](../plan/vj-language-vm-native-parity-matrix-2026-07-29.md)
- Root-cause log:
  [`docs/plan/vj-language-stage-four-root-cause-log-2026-07-30.md`](../plan/vj-language-stage-four-root-cause-log-2026-07-30.md)

## Explicit Non-claims

Stage Four acceptance does **not** assert:

- portable release staging or clean-host install (`038`/`039`);
- hard-real-time, FPS, or cross-host performance;
- graphics/audio/input host backends (`HOST-001`…`005` deferred);
- closure of pre-existing `OWN-001` native `any` marshalling debt;
- Express/HTTP as the server product identity (local TCP line protocol).

## Stage exit goal check

> Three real products validate the language and standard library under product
> pressure.

Satisfied with executable server, game, and tool fixtures; VM/native gates;
clean-environment native runs where owned; durable regression contracts; and
this independently reviewable change record.
