# VJ-Native Workflow Control Syntax Architecture Proposal

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** G2 in progress — `parallel`, `join all`, `retry max N`, `timeout`,
and one-catch `try/catch/finally` have parser/AST/IR/VM/native slices. G1
`choose` now has versioned IR, generic-runtime, VM, native arm-adapter,
layout-parser, semantic, source-lowering, and Artifact-digest foundations. L1
primitive `map`/`reduce` now has parser/AST/semantic/IR v8, canonical-digest,
generic-runtime, VM, and native execution evidence. Durable map/reduce
snapshots, map compensation ownership, replay persistence, and the remaining
runtime policy work remain.
**Date:** 2026-08-07  
**Scope:** VJ Language Platform and VJ Workflow Platform boundary

## 1. Decision requested

Workflow behavior must be expressible directly in VJ source. The platform must
not grow by adding C++ implementations that recognize ordinary-looking helper
calls and silently turn them into workflow controls.

The target is a VJ-native workflow language layer:

```vj
parallel:
    a.c()
    A()
    prepare()
```

The three statements are siblings in one parallel scope. They are scheduled
according to the declared workflow policy, joined according to the control's
contract, and lowered through the normal VJ compiler into the versioned
Workflow IR.

The spelling in this example is illustrative. The accepted grammar must define
whether identifiers may be Unicode and whether the call parentheses are
optional; neither behavior may be inferred by the C++ runtime.

The first implementation slice accepts the canonical indentation-delimited
form and the migration-compatible explicit-brace form. Both record
`AST_WORKFLOW_CONTROL_PARALLEL` and lower to the same Workflow IR ownership;
they do not create a second workflow representation. Native activity references
preserve their complete qualified path, and literal call arguments are carried
by Workflow IR v4 into the VM adapter. Full workflow effect typing, native
static-ABI argument passing, and broader control families remain incomplete.

## 2. Architectural change

### Current shape

The existing direction already has a single Workflow IR and a C++ runtime, but
some historical compiler lowering recognized member-call patterns for
parallel, retry, and timeout.
That makes workflow control look like a library convention while its semantics
are owned by C++ pattern matching.

### Target shape

```text
VJ workflow source
    ↓
VJ lexer/parser
    ↓
WorkflowControl AST nodes with source spans
    ↓
VJ semantic analysis and workflow validation
    ↓
one versioned Workflow IR
    ↓
bytecode / native lowering
    ↓
generic C++ runtime, orchestrator, scheduler, and executors
```

C++ remains the implementation language for the compiler, IR library,
runtime, persistence, scheduler, orchestrator, and executor. It no longer
defines workflow meaning by recognizing arbitrary user-level calls. The VJ
front end owns the meaning; the C++ runtime executes already-validated IR.

## 3. Native control surface

The broader capability inventory and staged syntax priorities are maintained in
[VJ Workflow Control Grammar Matrix](vj-workflow-control-grammar-matrix-2026-08-07.md).
The normative grammar, activity/effect syntax, negative fixtures, and
conformance gates are maintained in
[`docs/design/vj-workflow-language-grammar-specification-2026-08-07.md`](../design/vj-workflow-language-grammar-specification-2026-08-07.md).

The first syntax family is deliberately small and composable. Ordinary VJ
statements remain sequential; structured workflow controls are introduced
only by their native control headers:

```vj
func release() {
    prepare();
    execute();
    finish();
}

parallel:
    fetchA();
    fetchB();
    fetchC();

race firstSuccess:
    readPrimary();
    readReplica();

retry max 3 backoff fixed 100ms:
    sendOrder();

timeout 5s body:
    callService();
onTimeout:
    handleDeadline();

foreach item in items:
    process(item);

wait for orderReady;
cancel currentScope;
```

Current native-control implementation additionally accepts:

```vj
join all:
    left
    right

retry max 3:
    sendOrder
```

`join all` is a distinct Workflow IR operation. Other join modes remain
explicitly unsupported until their threshold, winner, cancellation, and
late-branch contracts are implemented. `retry max N` records a positive
attempt bound and one body block. Fixed, exponential, and deterministic
exponential-jitter backoff are accepted with an explicit duration; the bounded
predicate form accepts a zero-argument Boolean function reference, while
broader predicate expressions and additional durable policies remain deferred.

The exact keyword spellings are subject to the language grammar contract. The
important property is ownership: these constructs are first-class VJ syntax or
VJ workflow declarations, not special C++ calls.

The initial control set is:

| Family | Native constructs | Semantic owner |
| --- | --- | --- |
| Composition | `sequence`, `parallel`, `race`, `join` | VJ workflow AST + IR |
| Reliability | `retry`, `timeout`, `try/catch/finally` | VJ workflow AST + IR |
| Suspension | `wait`, `delay`, `timer`, `awaitEvent` | VJ workflow AST + IR |
| Cancellation | `cancel`, scope cancellation | VJ workflow AST + IR |
| Iteration | `for`, `forEach`, `parallelFor` | VJ workflow AST + IR |
| Durability | `checkpoint`, `once`, `idempotencyKey` | VJ workflow AST + IR |
| Effects | connector/activity invocation | VJ typed binding + runtime ABI |

## 4. Syntax and block rules

1. A workflow control introduces a structured block using the accepted VJ
   block form. Indentation syntax is permitted only if the lexer emits explicit
   block boundaries and the grammar contract defines tabs, spaces, blank lines,
   comments, and mixed indentation.
2. A `parallel` block creates child scopes. Statements inside it do not become
   sequential merely because they are written on separate lines.
3. A normal VJ block remains sequential. Concurrency is never inferred from
   ordinary function calls or from the presence of an async library.
4. Every control has a statically identifiable source span, operation ID, and
   child-role mapping.
5. An expression is not automatically a workflow activity. Effects must be
   declared through a typed activity/connector binding or a validated workflow
   operation.
6. Unsupported combinations are rejected during semantic analysis before IR
   publication; no approximate graph or C++ fallback is allowed.

## 5. Semantic contracts

### `parallel`

- Evaluates all child scopes under one parent scope.
- Uses the declared worker and resource policy.
- The bare G0 form waits for all children and then produces a deterministic
  join result or aggregate failure; one failure does not implicitly cancel
  siblings.
- Fail-fast cancellation, winner selection, threshold joins, and late-branch
  behavior belong to explicit G1 controls and cannot be inferred from the
  bare form.
- Persists child identity when the enclosing workflow is durable.

### `race`

- Starts competing child scopes under one race scope.
- Publishes exactly one winner according to the declared success policy.
- Cancels or drains losers according to the cancellation contract.

### `retry`

- Owns attempt count, backoff, retry predicate, and terminal failure.
- Persists attempts when used in a durable workflow.
- Does not duplicate external effects without an idempotency contract.

### `timeout` and `wait`

- Register deadlines or event subscriptions before suspension.
- Resume only the matching suspension identity.
- Reject stale, duplicate, or cross-scope resumes.
- Cancel registrations on normal completion and timeout.

## 6. Compiler and IR changes

### New front-end ownership

Add workflow control nodes to the VJ AST or to a dedicated, source-backed
workflow AST produced by the VJ parser. The nodes must retain:

- source span and source file;
- control kind;
- ordered child scopes;
- binding and type information;
- policy literals and normalized units;
- stable source-derived identity.

Semantic analysis validates control placement, effect declarations, scope
ownership, suspension legality, result joins, and resource requirements.

### IR requirements

The existing versioned Workflow IR remains the single execution contract. It
must be extended only with explicit operation kinds and child roles for the new
syntax. No second graph format and no C++-only control metadata are allowed.

Each operation must be lowerable from VJ source and executable by both VM and
native paths. IR validation must reject malformed ownership, duplicate child
roles, invalid policy values, and unsupported suspension nesting.

### Removal of the old pattern path

The member-call recognizers and their source fixtures are deleted as part of
the native-language restart. Future controls must be introduced as explicit
lexer/parser forms, never as namespace-call conventions or compatibility
wrappers.

## 7. Runtime boundary

The C++ runtime remains responsible for mechanisms:

- worker pools and scheduling;
- durable state, timers, leases, and recovery;
- cancellation tokens and executor protocols;
- connector ABI and effect isolation;
- observability, audit, and resource accounting.

It receives validated IR and executes it. It must not parse VJ source, inspect
function/member names to infer workflow controls, or invent semantics missing
from IR.

## 8. Migration plan

### Phase A — grammar contract

Define the canonical block syntax, reserved/contextual keywords, indentation or
brace rules, Unicode identifier policy, source locations, and diagnostics.
Add parser-only positive and negative fixtures before lowering changes.

Current evidence: the maintained LL(*) parser recognizes the contextual
`parallel` and `join all` controls with indentation and explicit braces. The
workflow source-lowering tests verify the shared AST control
marker, child operations, complete qualified activity paths, literal Activity
Inputs, and VM delivery of `prepare(1)`. This is the first G0/G1 IR slice only;
it does not prove the complete grammar or native static-ABI argument parity.
The later L1 primitive map/reduce slice has its own parser parity,
source-lowering, canonical-digest, runtime, VM, and native tests, but does not
provide durable snapshots or object/schema data flow.

### Phase B — AST and semantic ownership

Implement typed workflow-control AST nodes and semantic validation. Prove
source spans, scope ownership, policy normalization, and rejection of invalid
nesting without invoking the runtime.

Current evidence: semantic validation rejects a native `parallel` or `join
all` block with fewer than two direct child scopes at the control's source
span, before Workflow IR lowering. This is a structural validation slice only;
activity effects, policy normalization, and broader nesting rules remain
unimplemented. Map/reduce semantic checks additionally require named bindings,
one map body Activity, and a binding-only reduce form; type/schema contracts
beyond primitive scalar results remain unimplemented.

### Phase C — IR lowering

Lower each native control to the existing Workflow IR. Add VM/native parity
fixtures and IR ABI rejection tests. Keep one operation identity from source
through IR and runtime.

Current evidence: map/reduce lower to Workflow IR v8 with explicit map and
reduce metadata side tables; canonical Workflow IR digests include both tables.
The generic runtime, VM adapter, and native static adapter perform the same
ordered primitive map result collection and binary reduce fold. Empty map
reduction rejects, singleton reduction passes through without calling the
reducer, and no partial map/reduce result is published on failure. This does
not imply durable replay, item-level compensation, object serialization, or
general data-flow schema support.

### Phase D — runtime and tooling convergence

Move existing structured-runtime behavior behind the new IR operations. The
workflow fixtures and C++ member-call recognizers have already been removed;
remaining work is to add stronger native-source VM/native evidence.

### Phase E — language tooling integration

Update LSP completion, diagnostics, formatting, documentation, and examples to
consume the canonical VJ native controls.

### Phase F — acceptance

Require parser, semantic, IR, VM, native, durable-local, Docker Linux, macOS,
and security/budget evidence. Hosted CI remains a separate environment gate
and cannot be replaced by local simulation.

## 9. Explicit non-goals

- Do not implement each control as a one-off C++ API.
- Do not add a second JSON or Canvas-only workflow language.
- Do not infer concurrency from ordinary VJ functions.
- Do not make every VJ program implicitly durable or scheduled.
- Do not add all possible industrial syntax before the core control grammar,
  IR, and runtime contracts are stable.

## 10. Acceptance criteria for this architecture change

The architecture is accepted only when:

1. A VJ source file can express the canonical parallel example directly in
   native syntax.
2. The same source lowers to one versioned Workflow IR.
3. VM and native execution preserve the same control semantics.
4. Invalid concurrency, retry, timeout, suspension, and effect combinations
   fail during VJ compilation with source diagnostics.
5. The old member-call pattern recognition is absent.
6. LSP, formatter, docs, and language fixtures use the native syntax.
7. Docker Linux and macOS verification pass; no Windows result is required for
   the current standard.

This proposal changes the architecture direction. It does not claim any of
the implementation phases complete until the corresponding code, tests, and
evidence are present.
