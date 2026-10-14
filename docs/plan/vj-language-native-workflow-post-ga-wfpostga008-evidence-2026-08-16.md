# WF-POSTGA-008 Evidence — `delay` / `timer` Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Cell:** `WF-POSTGA-008`  
**Status:** Closed — contract only  
**Date:** 2026-08-16  
**Standard platform:** macOS arm64 for repository inspection; no runtime gate is claimed by this cell

## Normative owner

The accepted contract is:

[`docs/design/vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md`](../design/vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md)

The formal grammar now defines the shared duration shape (`PositiveInteger`
with mandatory `ms` or `s`) and links the contextual-control contract:

[`docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`](../design/vj-workflow-language-grammar-specification-2026-08-07.md) §4.6

## Closure checklist

| Requirement | Evidence | Result |
| --- | --- | --- |
| exact source spelling | `delay Duration`, `timer Duration` | closed |
| semantic distinction | inline `DELAY` pause vs durable observable `TIMER` registration | closed |
| duration normalization | positive integer, mandatory `ms`/`s`, checked millisecond conversion | closed |
| legal scope | workflow-owned bodies; explicit `once`/compensation exclusions | closed |
| stable ownership | operation, suspension, and timer identity invariants | closed |
| clock | persisted UTC Unix milliseconds; restart does not restart duration | closed |
| persistence | snapshot + timer row + audit record before suspended status | closed |
| duplicate/stale delivery | claim, generation, operation, suspension, and timer matching | closed |
| cancellation | claim/row cleanup before terminal transition | closed |
| invalid use | parser/semantic rejection matrix recorded for WF-POSTGA-010 | closed |

## Audited implementation boundary

The current repository already contains the generic durable timer persistence
and lease APIs in `workflow_state_store`, including suspension identity fields,
due-time claims, and claim completion. The parser and compiler currently do
not accept standalone native `delay` or `timer` controls; this is required and
is recorded in the contract. No keyword registration, helper-call recognition,
or existing `std.task.timer` API was counted as implementation evidence.

## Explicit non-claims

This cell does not claim:

- AST/IR operation kinds or lowering;
- VM/native scheduling or generated-native parity;
- formatter/vjls fixture coverage;
- Linux or macOS execution of a `delay`/`timer` source fixture;
- `awaitEvent`, which remains `WF-POSTGA-009`.

Those requirements remain open under `WF-POSTGA-010` and
`WF-POSTGA-011`.
