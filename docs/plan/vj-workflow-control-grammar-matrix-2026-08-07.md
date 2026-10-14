# VJ Workflow Control Grammar Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Proposed design authority for workflow-language expansion; G0
`parallel`, the G1 `join all` and `choose` layout-parser/AST/semantic/IR/VM
and Artifact-digest slices, G2 `retry max N` layout/AST/IR/VM/native slices,
and L1 primitive `map`/`reduce` source-to-IR-to-VM/native execution are
implemented; broader controls remain planned
**Date:** 2026-08-07  
**Scope:** VJ Language Platform and VJ Workflow Platform

## 1. Purpose

VJ workflow behavior must be expressible in VJ source. The workflow language
must not grow by adding C++ helper APIs that look like ordinary calls and are
then reinterpreted by the compiler.

The implementation boundary is:

```text
VJ source syntax
    -> VJ parser and semantic analysis
    -> versioned Workflow IR
    -> C++20 runtime, scheduler, persistence, and executors
```

C++20 remains the implementation language for the compiler, IR, runtime,
scheduler, orchestrator, persistence, and platform integrations. It executes
validated workflow semantics; it does not define those semantics by inspecting
user-level function or member names.

## 2. Research basis

The matrix is informed by capabilities documented by the following systems and
standards:

- [Temporal architecture](https://github.com/temporalio/temporal/blob/main/docs/architecture/README.md): durable execution, event history, deterministic workflow code, activities, timers, and child workflows.
- [Temporal patterns](https://go.temporal.io/platform-hub/patterns): continue-as-new, exception handling, cancellation, approval, signals, and durable timers.
- [AWS Step Functions state machines](https://docs.aws.amazon.com/step-functions/latest/dg/concepts/statemachines.html): Choice, Wait, Map, and Parallel states.
- [AWS Step Functions error handling](https://docs.aws.amazon.com/step-functions/latest/dg/concepts-error-handling.html): retry and catch policies for task, parallel, and map states.
- [Argo DAG workflows](https://argo-workflows.readthedocs.io/en/latest/walk-through/dag/): dependency graphs, parallel scheduling, and fail-fast policy.
- [Argo loops](https://argo-workflows.readthedocs.io/en/latest/walk-through/loops/): static and runtime-generated iteration with aggregate outputs.
- [Argo retrying](https://argo-workflows.readthedocs.io/en/latest/walk-through/retrying-failed-or-errored-steps/): retry limits, policies, and exponential backoff.
- [Argo synchronization](https://argo-workflows.readthedocs.io/en/latest/synchronization/): mutexes, semaphores, and parallelism limits.
- [Airflow dynamic task mapping](https://airflow.apache.org/docs/apache-airflow/stable/authoring-and-scheduling/dynamic-task-mapping.html): runtime fan-out, map-reduce, and mapped concurrency limits.
- [Airflow deferrable operators](https://airflow.apache.org/docs/apache-airflow/stable/authoring-and-scheduling/deferring.html): resource-efficient suspension and event-driven resumption.
- [Camunda workflow patterns](https://docs.camunda.io/docs/components/concepts/workflow-patterns/): gateways, synchronization, waiting, and interrupting/non-interrupting event behavior.
- [Camunda event-based gateways](https://docs.camunda.io/docs/8.7/components/modeler/bpmn/event-based-gateways/): first-event-wins selection between messages, signals, and timers.
- [Camunda compensation events](https://docs.camunda.io/docs/components/modeler/bpmn/compensation-events/): compensation handlers for completed activities and scopes.
- [Workflow Patterns control-flow catalog](https://www.workflowpatterns.com/patterns/control/): systematic control-flow coverage including multi-choice, synchronizing merge, discriminator, partial join, deferred choice, milestone, cancellation, cycles, termination, and trigger patterns.

These sources are used as a capability survey, not as a requirement to copy
their configuration formats or runtime implementations.

The formal VJ syntax owner is
[`docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`](../design/vj-workflow-language-grammar-specification-2026-08-07.md).
This matrix remains the capability inventory and priority map; it does not
override the formal grammar, AST, semantic, or IR contract in that document.

## 3. Control-family matrix

| Family | VJ control candidates | Required semantic contract | Initial priority |
| --- | --- | --- | --- |
| Composition | `sequence`, `parallel`, `race`, `join` | child scopes, completion policy, failure policy, result aggregation | L1 |
| Branching | `choose`, `when`, `else`, `any`, `all`, `merge` | deterministic condition evaluation, selected-branch identity, merge policy | L1 |
| Advanced synchronization | `join all`, `join any`, `join n of m`, `discriminate`, `merge each` | threshold, duplicate arrivals, blocking/cancelling behavior, branch identity | L2 |
| Iteration | `foreach`, `parallelFor`, `map`, `reduce` | runtime fan-out, item scope, bounded concurrency, aggregate results | L1 |
| State-based control | `defer`, `milestone`, `interleave`, `critical` | external choice, state predicates, serialized access, fairness | L2 |
| Cycles and termination | `loop`, `while`, `repeat`, `recursive`, `end` | cycle identity, iteration state, explicit/implicit completion, termination proof | L2 |
| Reliability | `retry`, `timeout`, `catch`, `finally` | attempt policy, backoff, deadline, typed failure routing | L2 |
| Cancellation | `cancel`, cancellation scopes, deadline cancellation | propagation, cleanup, sibling behavior, terminal state | L2 |
| Suspension | `wait`, `delay`, `timer`, `awaitEvent` | durable suspension identity, resume matching, stale-event rejection | L2 |
| Compensation | `compensate`, compensation handlers | completed-effect tracking, reverse action, scope ownership | L2 |
| Durability | `checkpoint`, `once`, `idempotencyKey`, `continueAsNew` | persisted state boundary, duplicate-effect policy, history management | L2 |
| Composition across workflows | `child`, `callWorkflow`, `startWorkflow` | parent/child lifecycle, result transfer, cancellation policy | L3 |
| Events | `on event`, `signal`, `message`, event handlers | correlation, interrupting/non-interrupting behavior, delivery semantics | L3 |
| Triggers | `on create`, `on signal`, `on schedule`, `on webhook` | transient vs persistent trigger, deduplication, start authorization, correlation | L3 |
| Scheduling | `schedule`, `cron`, `at`, `every` | trigger identity, overlap policy, time zone, misfire policy | L3 |
| Resources | `lock`, `semaphore`, `limit`, `priority`, `queue` | acquisition order, release on failure, fairness, scope | L3 |
| Data flow | `input`, `output`, `with`, `from`, `publish`, `artifact` | value/reference passing, visibility, schema, serialization, lifecycle | L1 |
| Assignment | `assign`, `route`, `claim`, `delegate`, `escalate` | role/resource selection, authorization, fairness, reassignment | L3 |
| Workflow evolution | `version`, `migrate`, `replay`, `compatibility` | deterministic replay, schema evolution, in-flight instance migration | L3 |
| Security and governance | `authorize`, `secret`, `tenant`, `policy` | capability checks, secret non-leakage, tenant isolation, auditability | L3 |
| Human interaction | `approve`, `review`, `manual`, `escalate` | durable waiting, identity, authorization, timeout and escalation | L3 |
| Observability | `label`, `emit`, `audit`, `onEnter`, `onExit` | stable operation identity and side-effect isolation | L3 |

## 4. Canonical VJ surface candidates

The examples in this section are capability candidates, not claims that every
listed control already parses or lowers. The current implemented native slice
is `parallel:` with qualified activity references and literal Activity Inputs;
the formal implementation status remains in the grammar specification.

The canonical surface is indentation-based. A colon introduces a workflow
control block; indentation creates child scope. Braces are not the standard
workflow spelling.

```vj
parallel:
    a.c
    A
    prepare
```

The lines are VJ expressions/statements. Whether `a.c`, `A`, or `prepare` denotes
an activity reference, a callable, or an ordinary expression is decided by VJ
name resolution and type checking. The C++ runtime must not infer this from
spelling.

### 4.1 Composition

```vj
sequence:
    prepare
    execute
    finish

parallel:
    fetchA
    fetchB
    fetchC

race:
    readPrimary
    readReplica

join all:
    branchA
    branchB
```

`parallel` starts all children and, in the current G0 surface, waits for all
children before reporting success or an aggregate failure. It does not
implicitly cancel siblings after one failure. Explicit fail-fast, winner,
threshold, and late-branch policies are G1 `race`/`join` work. A normal VJ
block remains sequential; concurrency is never inferred from line breaks
alone.

### 4.2 Branching

```vj
choose:
    when isPaid():
        ship
    when isCanceled():
        cancel
    else:
        requestPayment
```

The implemented condition form is a declared zero-argument `bool` decision
function call, including a statically qualified module binding such as
`sourceNamespace::isApproved()` or
`sourceNamespace::isApprovedFor(7)`. The compiler resolves the source spelling
to the owner module's emitted runtime link identity before writing the IR arm,
so VM and native execution use the same callable. Deterministic scalar
boolean expressions, the bounded boolean ternary form, and lowerable evaluator calls are materialized separately
as versioned `EVALUATE` operations; non-lowerable calls, unsupported argument
shapes, or non-boolean decisions remain rejected until their deterministic
evaluator contract is specified.

Lowerable evaluator arguments may themselves be earlier evaluator results in
the same sequential workflow block. The compiler must emit those evaluators
in dependency order and encode the outer argument as an explicit
`OPERATION_RESULT`; this is not an implicit host callback or helper-call
workflow semantic.

The language must distinguish exclusive choice, multi-choice, and deferred
choice. Exclusive choice selects exactly one branch from data; multi-choice may
activate several branches; deferred choice waits for an external event to
select the branch. These are not interchangeable forms of `if`.

### 4.2.1 Synchronization variants

```vj
join all:
    branchA
    branchB
    branchC

join any:
    primary
    replica

join 2 of 3:
    providerA
    providerB
    providerC

discriminate:
    firstResponse
    secondResponse
```

`join all`, `join any`, `join n of m`, and `discriminate` have different
completion and cancellation semantics. The IR must record the threshold and
whether late branches are cancelled, drained, or ignored. A generic `join`
node is insufficient. The current implementation accepts only `join all:` and
records it as a distinct IR operation; the other variants remain planned and
are rejected before lowering.

### 4.3 Iteration and fan-out

```vj
foreach item in orders:
    process

parallelFor item in files limit 16:
    transform

map item in records as normalized limit 16:
    normalize(item)
reduce normalized with mergeResults as merged
```

Runtime-generated fan-out is distinct from a compiler-time VJ `for` loop. The
IR must represent item identity, bounded concurrency, cancellation behavior,
and aggregate result shape. `map` binds ordered primitive results under its
`as` name; `reduce` consumes that binding with an ordered two-input reducer and
binds its scalar result under its own `as` name. This primitive scalar slice is
implemented through source parsing, IR v8, canonical digests, generic runtime,
VM, and native execution. It fails atomically on any map or reducer failure
and never exposes partial output. Concrete JSON-serializable object/array result
flow is implemented in the verified runtime/VM/native slice. Bounded structured
runtime mid-map/reduce snapshots are implemented; the VM and native adapters
now also exercise the SQLite state-store round trip for the bounded mid-map
checkpoint. Unbounded durable aggregation, map compensation ownership,
named-schema extensions, and wider data-flow combinations remain open.

### 4.4 Reliability and compensation

```vj
retry max 3 backoff exponential:
    sendOrder

timeout 5s body:
    callService
onTimeout:
    handleDeadline

try:
    charge
catch PaymentDeclined:
    notifyUser
finally:
    releaseLock

compensate:
    undoCharge
```

Retries require an explicit retry policy and an idempotency contract for
external effects. Compensation is not ordinary exception handling: it tracks
completed effects and invokes registered undo actions only within their valid
scope.

### 4.5 Suspension, events, and lifecycle

```vj
wait for paymentApproved timeout 24h
delay 30s

on event orderCanceled:
    cancel currentScope

child orderWorkflow(orderId)
checkpoint after paymentCaptured
continueAsNew state
```

Every suspension must have a durable identity and a valid resume source.
Events must define correlation, delivery, duplicate handling, and whether the
handler interrupts the current scope or runs alongside it.

The grammar must also distinguish transient triggers, which are accepted only
while a scope is waiting, from persistent triggers, which are stored and can
start or resume a workflow later. Trigger identity, authorization, replay, and
deduplication are part of the IR contract.

### 4.6 Resource and human controls

```vj
with lock inventory:
    reserveStock

with semaphore paymentProviders limit 4:
    charge

approve by manager timeout 2d:
    releaseOrder

escalate after 4h:
    notifySupervisor
```

These constructs are platform controls, not ordinary library calls. Resource
acquisition and release must be visible in the IR so failure and cancellation
cannot leak locks or permits.

Resource control is broader than locking. The language must eventually express
assignment, delegation, queue selection, priority, worker affinity, quotas,
backpressure, and critical sections. Human approval is a durable activity with
an identity and authorization contract, not merely a special `wait` spelling.

## 4.7 Data-flow rules

Workflow syntax must make data movement explicit:

```vj
input order: Order

charge = chargeCard with order.payment
publish charge.result as payment

parallel:
    reserveStock with order.items
    reserveShipping with order.address

output confirmation from payment, shipping
```

The semantic layer must define value versus reference passing, scope
visibility, serialization boundaries, artifact ownership, schema validation,
and whether a downstream operation may observe partial results.

## 4.8 Cycles, milestones, and termination

```vj
loop while order.isOpen:
    wait for nextEvent
    handle nextEvent

when milestone paymentCaptured:
    fulfillOrder

end when order.completed
```

Cycles need a durable iteration identity and an explicit state boundary.
Milestones are state predicates, not ordinary one-time events. The IR must
distinguish implicit termination from an explicit `end` condition and reject
unbounded durable cycles without a declared retention/continue-as-new policy.

## 4.9 Workflow evolution and governance

Long-running workflows require source and IR compatibility rules:

- deterministic replay against an existing event history;
- versioned workflow definitions and activity contracts;
- in-flight instance migration or explicit non-migratability;
- schema evolution for inputs, outputs, signals, and artifacts;
- tenant, capability, secret, and authorization boundaries;
- audit records that cannot be altered by ordinary workflow code.

These are not optional runtime decorations. If a VJ construct changes durable
execution behavior, its compatibility and migration policy must be represented
in semantic validation and the versioned IR.

## 5. AST and IR ownership

Each native control must produce a source-backed AST node containing:

- control family and exact source span;
- ordered child scopes and stable child roles;
- normalized policies and duration units;
- binding/type information;
- source-derived operation identity;
- explicit failure, cancellation, and result policies.

The VJ semantic phase must reject invalid nesting, missing branches, invalid
policy values, non-boolean decisions, unbounded durable fan-out, illegal
suspension placement, and effects without an activity/connector contract.

The existing versioned Workflow IR remains the only execution representation.
Every operation must be executable through both VM and native paths. C++20
receives validated IR and must not parse VJ source or recognize helper-call
patterns.

## 6. Priority and implementation order

### L1 — language foundation

1. Canonical indentation blocks with `INDENT`/`DEDENT` tokens.
2. `parallel`, `race`, and explicit `join` policies. `sequence` is not a
   keyword: an ordinary VJ block is the canonical sequential construct.
3. `choose` with `when` and `else`.
4. Runtime `foreach`, `parallelFor`, bounded fan-out, and result aggregation.
5. Source spans, operation IDs, and one Workflow IR lowering path.

The formal grammar specification is the status authority. The executable L1
queue, in order, is therefore:

| Order | Surface | Current evidence | Remaining acceptance work |
| --- | --- | --- | --- |
| 1 | layout, `parallel`, `join all` | native parser/AST/IR; `join all` VM/native; bounded parallel child-frame SQLite snapshot/restore with multi-suspension resume; generated native parallel failure host and exact native `vjls` positive/negative cases | alternative join policies, unbounded fan-out, and final package/platform GA gates |
| 2 | `choose` | parser/semantic/IR/VM, native arm adapter, Artifact digest, bounded boolean decision expressions; bounded root durable snapshot resume with generation-guarded completion, snapshot claim/lease, and re-suspending reschedule | broader deterministic policy/expression forms and final package/platform GA gates |
| 3 | `race firstSuccess` | RD/LL(*) parser, AST, semantic checks, IR v5, VM/native, scoped cancellation, deterministic all-fail, audit and digest; bounded root durable snapshot resume with generation-guarded completion, snapshot claim/lease, and re-suspending reschedule | broader race policy/scope combinations and final package/platform GA gates |
| 4 | `foreach` / `parallelFor` | RD/LL(*) parser parity, AST, semantic shape checks, source-to-`FOR_EACH` IR lowering; `foreach` is sequential and `parallelFor` is bounded; VM/native hosts enumerate named collections, materialize primitive/object `item` Activity inputs, and bounded `foreach` suspension snapshots preserve identity across SQLite save/restore | unbounded durable fan-out and broader durable aggregation |
| 5 | L1 primitive map/reduce | RD/LL(*) parser parity, AST/semantic shape checks, semantic rejection of non-Activity map bodies, IR v8 side tables, canonical digest, ordered scalar and concrete JSON results, typed local/imported named-schema result bindings, bounded mid-map cursor snapshots, SQLite persistence, and item compensation ownership in VM/native paths | unbounded durable aggregation, broader result-expression/data-flow combinations, durable replay policy, and complete platform/package GA gates |

The immediate `race firstSuccess` contract is complete; do not implement
`sequence` as a second spelling for normal VJ sequencing. The
`foreach`/`parallelFor` and primitive `map`/`reduce` source-to-IR-to-adapter
slices are now complete for their documented scalar and concrete JSON domain,
including semantic rejection of a non-Activity map body. Bounded typed
named-schema/imported-schema result bindings, mid-map checkpoint/restore,
SQLite persistence, and item compensation ownership are also implemented and
indexed for the verified VM/native slice. Unbounded durable aggregation,
broader result-expression/data-flow combinations, durable replay policy, and
platform/package GA closure remain explicit follow-up work rather than
implicit claims.

### 6.1 Existing implementation evidence index for WF-LANG-004

This section is the reconciliation index for implementation evidence that
already exists in the repository. It is deliberately separate from the
capability candidates above and from the larger WF-LANG-004 scenario
denominator in the native-language plan. A row is mapped when its existing
fixture, implementation gate, and recorded evidence are named; it is not a GA
claim until the platform gate is also closed.

| Index entry | Existing implementation evidence mapped | Current status |
| --- | --- | --- |
| `Data flow / Activity identity` | `activity`/`effect` declarations, qualified identity, typed signatures, semantic effect binding, source lowering, VM/native host paths | Implemented evidence; broader data-flow combinations remain open |
| `Data flow / input` | scalar input, object input, string input, `[any]`, `[int]`, `[float]`, `[bool]`, `[string]`, `[object]`, recursive builtin arrays, named-schema host input, imported named-schema input, imported applied-generic input, CLI input, malformed/missing input rejection | Implemented evidence mapped; broader projection combinations remain open |
| `Data flow / with` | scalar literals, static aggregates, boolean evaluators, integer/float/mixed arithmetic, schema-result arithmetic, dynamic selectors, mutable local bindings, direct and nested dynamic mutation, arbitrary ordered dynamic mutation selectors, choose-arm mutable aggregate mutation and same-arm sinks, explicit `choose as resultName:` value merge, sequential `retry`/`once` aggregate mutation with attempt-baseline replay, shallow object destructuring, shallow array/tuple destructuring, bounded nested array/tuple destructuring, array rest-only destructuring, root array prefix-plus-rest destructuring | Implemented evidence mapped; bounded native structured-child evaluate/result evidence is closed for sequential `retry`; complete type/origin matrix, `once` runtime evidence, and mutable aggregate cross-arm merge remain open |
| `Data flow / output` | scalar, object/array, named-schema evaluator, nullable generic evaluator, integer/float arithmetic, dynamic result selectors | Implemented evidence mapped; complete type/origin matrix remains open |
| `Data flow / publish` | scalar, object/array, named-schema evaluator, nullable generic evaluator, integer arithmetic, dynamic result selectors | Implemented evidence mapped; complete type/origin matrix remains open |
| `Data flow / artifact` | scalar, static aggregate, object-input binding (`workflowArtifactInputBinding.vj`), named-schema evaluator, nullable generic evaluator, integer arithmetic, dynamic result selectors | Implemented evidence mapped; artifact persistence remains outside WF-LANG-004 |
| `Iteration / map` | source parser, AST, semantic Activity-body validation, Workflow IR, primitive scalar and concrete JSON-serializable object/array VM/native execution, typed local/imported named-schema result bindings, bounded mid-map snapshots, SQLite state-store round trip through VM/native adapters, item compensation, canonical digest | Verified bounded slice implemented; unbounded durable aggregation, broader result-expression/data-flow combinations, and final platform/package gates remain open |
| `Iteration / reduce` | ordered primitive scalar reducer, concrete JSON-serializable object/array result flow, typed local/imported named-schema result bindings, source-to-IR lowering, VM/native execution, bounded snapshot persistence, and failure behavior | Verified bounded slice implemented; unbounded durable aggregation, broader result-expression/data-flow combinations, durable replay policy, and final platform/package gates remain open |

The current reconciliation count is maintained by the authoritative native
workflow plan. The values below were refreshed after the 2026-08-15 bounded
revalidation and Linux G8 reconciliation:

```text
Existing WF-LANG-004 scenario evidence mapped: 586 / 586
Unmapped scenario units:                         0
GA-verified units:                               586 / 586
GA-verified percentage:                          100.00%
Remaining units:                                   0 / 586
```

The 586 mapped units are indexed by the evidence reconciliation rows; they are
not newly implemented work. The accepted bounded durable-replay owners are now
closed; broader policy/expression forms remain explicitly deferred outside
this denominator and are not silently treated as implemented by this matrix.
The authoritative
scenario-level evidence records, including fixture and gate names, remain in
`docs/plan/vj-language-native-workflow-plan-2026-08-07.md` under the
`WF-LANG-004 matrix batch WF4-*` entries. Linux/macOS GA closure remains a
separate acceptance gate.

### L2 — reliable execution

1. `retry` with policy, backoff, jitter, and idempotency validation.
2. `timeout`, `wait`, `delay`, and durable resumption.
3. `try/catch/finally` at workflow scope.
4. Cancellation propagation and fail-fast/continue policies.
5. Compensation and checkpoint semantics.

### L3 — platform integration

1. Child workflows and lifecycle policies.
2. Signals, messages, event handlers, and event correlation.
3. Schedules, cron, overlap, and misfire policies.
4. Locks, semaphores, priorities, quotas, and resource placement.
5. Human approval, escalation, audit, and observability controls.

### L4 — completeness and formal coverage

1. Advanced synchronization: multi-choice, synchronizing merge, discriminator,
   partial join, and n-out-of-m joins.
2. Deferred choice, milestone, interleaved routing, critical sections, and
   thread split/merge.
3. Arbitrary cycles, recursion, explicit termination, and persistent triggers.
4. Data-flow, assignment, delegation, schema evolution, and artifact lifetime.
5. Replay compatibility, in-flight migration, security policy, tenancy, and
   immutable audit semantics.

## 7. Acceptance criteria

The grammar expansion is accepted only when:

1. The canonical examples compile as VJ source without workflow helper-call
   conventions.
2. The parser emits explicit block boundaries and source-backed workflow AST
   nodes.
3. Semantic analysis rejects invalid policies and illegal control nesting.
4. All controls lower to the single versioned Workflow IR.
5. VM and native execution have equivalent results, failures, cancellation, and
   suspension behavior.
6. C++ helper-call pattern recognizers and their fixtures are absent.
7. LSP, formatter, documentation, and language fixtures consume the same VJ
   source and IR contracts.
8. Linux and macOS verification pass locally and in Docker where applicable;
   Windows is not a standard acceptance platform.
9. The control-flow audit covers the [Workflow Patterns control-flow catalog](https://www.workflowpatterns.com/patterns/control/), with each unsupported pattern explicitly classified as `planned`, `deferred`, or `not applicable`.

## 8. Non-goals

- Do not copy AWS ASL, Argo YAML, BPMN XML, or Temporal SDK syntax into VJ.
- Do not create a second Canvas-only or JSON-only workflow language.
- Do not move the C++20 runtime implementation into VJ source.
- Do not infer concurrency, durability, retries, or compensation from ordinary
  function names.
- Do not add compatibility wrappers for retired C++ pattern recognition.
- Do not claim `parallel` is complete until its join, late-branch, failure, and
  cancellation policies are specified.

## 9. Native-baseline audit findings

The former member-call syntax, compiler recognizers, source fixtures, and
release smoke examples have been removed. The remaining acceptance work is
language evidence for the native controls themselves: parser and AST parity,
semantic policy validation, one IR lowering path, and equivalent VM/native
execution. No compatibility migration path is retained.
