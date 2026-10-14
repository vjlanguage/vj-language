# WF-POSTGA-009 Evidence — `awaitEvent` Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Cell:** `WF-POSTGA-009`  
**Status:** Closed — contract only  
**Date:** 2026-08-16  
**Standard platform:** macOS arm64 for repository inspection; no runtime gate is claimed by this cell

## Normative owner

[`docs/design/vj-workflow-await-event-contextual-control-contract-2026-08-16.md`](../design/vj-workflow-await-event-contextual-control-contract-2026-08-16.md)

The formal grammar owner now uses the static selector shape
`StringLiteral | QualifiedName` and links the contract in §4.6:

[`docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`](../design/vj-workflow-language-grammar-specification-2026-08-07.md)

## Closure checklist

| Requirement | Evidence | Result |
| --- | --- | --- |
| source spelling | `awaitEvent EventSelector timeout Duration?` | closed |
| static event identity | non-empty string or declared static qualified key | closed |
| default correlation | workflow instance ID | closed |
| timeout behavior | composite event/timer suspension; generation winner | closed |
| durable subscription | subscription, suspension, generation, and optional timer fields | closed |
| duplicate delivery | stable external delivery ID and idempotent repeat handling | closed |
| stale delivery | key, correlation, generation, operation, and suspension checks | closed |
| cancellation | subscription and timeout cleanup before terminal transition | closed |
| replay | close/reopen retains identity and does not rerun prior effects | closed |
| invalid use | dynamic selector, scope, empty key, and invalid timeout cases recorded | closed |

## Audited implementation boundary

The current repository has an `AWAIT_EVENT` Workflow IR kind and VM/native
registration/cancellation callbacks. It does not yet provide the complete
source parser/lowering or durable event-subscription store required by this
contract. Existing callback and IR presence was intentionally not counted as
implementation closure.

## Explicit non-claims

This cell does not claim parser/AST/IR implementation, event-store code,
payload decoding, VM/native execution, formatter, vjls, Linux/macOS runtime
gates, or event-platform correlation extensions. Those remain under
`WF-POSTGA-010` and `WF-POSTGA-011`.
