# VJ Task / Future / Error / Suspended-State Retention Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-025.2`  
**Status:** Audit complete for task execution retention. Closures/collections/
module caches/native handles remain `025.1`. Retention fixtures remain `025.3`.
Finalizers/pinning/barriers/roots remain `025.4`. Unresolved issues → `025.5`.

## Scope

Inventory long-lived retention for **tasks, futures, errors, and suspended
execution state** on the product `std.task` / VM task-bridge / native async
paths. Prior ownership contracts (`005.3`, `006.*`, task handle/error/GC docs)
remain authoritative for semantics; this audit classifies retention lifetime
and leak shapes only.

Hard-real-time refusal: `FOUNDATION-012`. Resource close protocol: `019.*`.

## Classification legend

| Class | Meaning |
|---|---|
| **I** | Intentional runtime retention for correct semantics |
| **C** | Caller-owned; leak if `task.close` / future release omitted |
| **R** | Runtime registry retained until pump/teardown |
| **L** | Known gap / over-retention / missing product path |

## 1. Tasks and futures

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Public task handle | `VjTaskObject` + `future` pointer | **C** | Caller must `task.close`; close releases future once |
| Future refs | `vj_future_retain` / `vj_future_release` | **I** | Refcount; owner finalizer runs once at last release |
| Future result roots | `VjVMTaskRuntime.future_result_roots` marked via `vm_task_mark_future_roots` | **I**/**R** | Heap results alive until owner-thread release / deferred drain |
| Deferred non-owner release | Deferred queue drained by `vj_vm_task_pump` | **I** | Worker-thread release queues bits; owner removes returned root |
| Promise/future pair at submit | `vm_task_create_promise` | **I** | One future per admission; hooks bound to VM task runtime |
| Native task token / future | Native async + `std.task` native path | **C**/**I** | Handle owns one future bridge ref; close/release required |
| Queued callable + args | Call record roots until invoke/cancel | **I** | Released on completion, cancel, submit failure, or VM teardown |

**Audit finding:** Holding a live `std.task` handle without `close` keeps the
future and any heap result rooted (**C** leak shape). Cancel does not auto-close
(`019` / task handle contract). GC of an unreferenced closed task object is
ordinary; an unclosed handle kept in a global/collection roots the whole graph.

## 2. Errors

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Rejected future error object | `VjVMTaskError` + `retain_error` / `release_error` | **I** | Alive while future refs remain; original VJ value preserved when `value_valid` |
| Error VJ payload | `VjVMTaskError.value` via future ownership hooks | **I** | Same lifetime as error object; not a second returned-root |
| VM current exception | `vm->current_exception` chain marked in GC | **I** | Until catch/clear; task invoke saves/restores around owner call |
| Thrown value during task invoke | Bridged into rejected future | **I** | Stack exception cleared after capture into future error |

**Audit finding:** Task failures retain the **original thrown VJ value** on the
future until future release (`005.4.2`). That is intentional, not a leak, while
any handle/future ref remains. After last release, error + payload must drop;
deferred release still requires an owner pump or VM teardown drain.

## 3. Suspended execution state

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Active call frames | `VjStack.call_stack` closures marked each GC | **I** | Ordinary synchronous / owner-pump frames |
| Open upvalues during pump | `open_upvalues` | **I** | Same as `025.1` while owner invoke runs |
| Async task `awaiting` / frame (C async) | `VjAsyncTask.frame` / `awaiting` | **I**/**R** | Native async suspend metadata; not a VJ `async`/`await` syntax product |
| True VM-coroutine suspend checkpoints | Not a shipped product surface | **L** | No general suspended-VM-frame root table for user-level suspend; recorded gap |

**Audit finding:** Product `std.task` today is **future + owner pump**, not a
user-visible suspend/resume bytecode coroutine. Long-lived “suspended”
retention is the future/pending call record, not a parked interpreter frame
graph. If a later owner ships VM suspend checkpoints, they need explicit GC
roots (candidate `025.5`).

## 4. Boundary to captured resources

| Capture | Retention | Close invented? |
|---|---|---|
| Callable / closure args | Until invoke/cancel/teardown | No |
| Heap result | Until future release | No |
| VM file wrappers | Capture record + wrapper root (`005.3.4.2`) | No — caller closes |
| Raw int DB/net handles | Not task-captured | N/A — domain close |

Task completion/cancel must not invent close of captured OS resources (`019.3`,
task handle ownership).

## Leak-risk summary (for later owners)

| Risk | Surfaces | Next owner |
|---|---|---|
| Forgotten `task.close` after wait | Task handle + future result | `025.3` fixtures |
| Worker release without owner pump before destroy | Deferred root queue | Covered by VM teardown; fixture in `025.3` |
| Rejected error payload held by leaked handle | Error value on future | `025.3` |
| No VM suspend-checkpoint root model | Future product suspend | `025.5` if shipped |
| Raw int handles in task args | Not captured | Stay domain-owned; typed capture = new task |

## Explicit non-goals of 025.2

- Adding retention fixtures (`025.3`).
- Changing finalizer/pin/barrier policy (`025.4`).
- Inventing VM coroutine suspend.
- Claiming hard pause bounds from task wait (`FOUNDATION-012`).

## Verification

`scripts/checks/workflow/check_vj_task_execution_retention_audit_contract.py` verifies this
audit against `vm_task_mark_future_roots`, future-result root storage,
`task.close` / future release, error ownership hooks, and the suspended-state
gap statement. Prior contracts:
`docs/plan/vj-language-task-gc-ownership-2026-07-29.md`,
`docs/plan/vj-language-task-handle-ownership-2026-07-29.md`,
`docs/plan/vj-language-task-error-contract-2026-07-29.md`.
