# VJ Workflow Language Grammar Specification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Proposed language contract  
**Date:** 2026-08-07  
**Scope:** VJ core syntax, workflow semantic analysis, and Workflow IR lowering

## 1. Purpose

Workflow control is part of the VJ language. It is not a collection of C++
helper-call patterns and it is not a second Canvas or JSON language.

The implementation boundary is:

```text
VJ source
  -> VJ lexer and parser
  -> VJ AST with workflow control nodes
  -> VJ semantic and effect analysis
  -> versioned Workflow IR
  -> C++20 VM, native backend, runtime, and executors
```

C++20 implements compilation and execution mechanisms. It must not decide that
an ordinary-looking call is a workflow control by inspecting its member name.

This document is the formal grammar owner for the native workflow surface. The
capability survey and long-tail pattern inventory remain in
[`vj-workflow-control-grammar-matrix-2026-08-07.md`](../plan/vj-workflow-control-grammar-matrix-2026-08-07.md).

## 2. Conformance status

The grammar is divided into explicit conformance levels:

| Level | Contract | Status |
| --- | --- | --- |
| G0 | layout blocks, contextual control heads, source spans | `parallel` parser/AST/IR slice implemented; semantic and native parity incomplete |
| G1 | composition, branching, bounded fan-out, activity references | `join all` parser/AST/IR/VM/native slice implemented; `choose` has versioned IR, generic-runtime, VM, native arm-adapter, layout-parser, semantic, source-lowering, and artifact-digest slices; replay persistence remains planned |
| G2 | retry, timeout, wait, cancellation, compensation, durability | `retry max N`, `timeout`, one-catch `try/catch/finally`, and the bounded static-key `once` slice have parser/AST/IR/VM/native slices; policy and remaining controls are planned |
| G3 | child workflows, events, resources, human tasks, scheduling | planned |
| G4 | replay/versioning, migration, governance, observability | planned |

An item is not complete when its keyword parses. It requires AST ownership,
semantic validation, IR lowering, VM/native evidence, diagnostics, and fixture
migration.

## 3. Lexical and block contract

### 3.1 Contextual control heads

The following words are contextual workflow heads, not globally reserved VJ
keywords until their grammar production is accepted:

```text
parallel race join choose when foreach parallelFor map reduce
retry timeout wait delay timer awaitEvent cancel compensate checkpoint once
child callWorkflow startWorkflow on event signal message schedule cron
lock semaphore approve review escalate activity input output publish artifact
```

They remain valid identifiers outside a matching workflow production. The
parser, not a string test in the C++ runtime, determines whether a token starts
a workflow control.

For the currently accepted controls, the parser requires the complete header
shape before selecting workflow grammar: `parallel:`, `join all:`, `join any:`, or
`retry max Integer:`. Ordinary identifiers and calls such as `parallel()` or
`retry()` retain normal VJ expression semantics.

### 3.2 Layout

The canonical workflow block is indentation-delimited. Four spaces and one tab
expanded to four spaces are the initial indentation units. Tabs and spaces must
not be mixed within one indentation level. Blank and comment-only lines do not
change the layout stack.

```vj
parallel:
    prepare
    publish
```

Every layout block produces explicit `INDENT` and `DEDENT` tokens. The grammar
must also accept an explicit-brace form during migration:

```vj
parallel: {
    prepare
    publish
}
```

Braces are a compatibility form, not the canonical spelling. Layout inside
strings, comments, parentheses, brackets, and interpolation expressions is
not workflow indentation.

### 3.3 EBNF notation

The following grammar uses:

```text
X?       optional X
X*       zero or more X
X+       one or more X
"text"   literal token sequence
Name     an existing VJ identifier
Expr     an existing VJ expression
StringLiteral
         an existing VJ string literal token
Block    a VJ layout or explicit-brace block
```

## 4. Core grammar

### 4.1 Blocks and statements

```ebnf
WorkflowStmt       = CompositionStmt
                   | BranchStmt
                   | FanoutStmt
                   | ReliabilityStmt
                   | SuspensionStmt
                   | CancellationStmt
                   | DurabilityStmt
                   | ActivityStmt
                   | OrdinaryVjStmt ;

Block              = LayoutBlock | BraceBlock ;
LayoutBlock        = ":" NEWLINE INDENT WorkflowStmt+ DEDENT ;
BraceBlock         = ":" "{" WorkflowStmt* "}" ;

OrdinaryVjStmt     = VjDeclaration
                   | VjExpressionStmt
                   | VjIfStmt
                   | VjForStmt
                   | VjTryStmt ;
```

An ordinary VJ block is sequential. A line break never implies concurrency.

### 4.2 Composition

```ebnf
CompositionStmt    = ParallelStmt
                   | RaceStmt
                   | JoinStmt ;

ParallelStmt       = "parallel" Block ;
RaceStmt           = "race" "firstSuccess" LayoutBlock ;
JoinStmt           = "join" JoinMode Block ;

RacePolicy         = "firstSuccess" ;
JoinMode           = "all"
                   | "any"
                   | Integer "of" Integer
                   | "discriminate" ;
```

`parallel` creates one child scope for each direct workflow statement. It does
not flatten nested controls. In the current G0 contract, the bare form uses a
wait-all policy: every child is allowed to finish or suspend, the parent joins
only after all children finish, and a child failure is reported after the join
without implicitly cancelling siblings. This is the only accepted G0
parallel policy; fail-fast, winner selection, threshold joins, and late-branch
handling require explicit G1 controls and must not be inferred from `parallel`.
`race` and `join` must record their completion, failure, cancellation, and
late-branch policies in the IR.

The accepted native composition slice is `race firstSuccess:`. Its winner,
loser cancellation, all-fail, suspension, IR, and adapter contract is
defined in [`vj-workflow-race-contract-2026-08-07.md`](vj-workflow-race-contract-2026-08-07.md).
The post-GA `join any` and durable race contract is defined in
[`vj-workflow-join-policy-contract-2026-08-16.md`](vj-workflow-join-policy-contract-2026-08-16.md).

The accepted `parallel` and `join all` forms require at least two direct child
scopes; a one-child block is rejected during source lowering rather than being
published as a degenerate structured operation.
The semantic validation pass enforces the same invariant before Workflow IR
lowering, reporting the native-control source span.

When a `parallel` child fails, the parent still waits for every sibling that
has been admitted to the structured operation. The parent reports aggregate
failure without issuing implicit sibling cancellation. Its failure identity is
the failed leaf operation with the lowest stable Workflow IR operation ID
(source lowering assigns these IDs in source order); if a child fails before a
leaf operation is available, the owning structured operation is reported. This
rule makes failure identity independent of native worker completion order and
is shared by the VM and native adapters.

The frozen G1 baseline accepts `join all:` only. The post-GA contract adds
`join any:` as `FIRST_TERMINAL` and upgrades `race firstSuccess:` to the
durable policy contract in `vj-workflow-join-policy-contract-2026-08-16.md`;
its implementation and evidence are owned by `WF-POSTGA-005..007`.
Threshold joins and discriminator behavior remain rejected until a separate
accepted contract exists.

The bounded durable `parallel` contract persists one active parallel scope,
all child frame stacks, and every child-owned pending suspension through the
SQLite state store. Restore does not re-register already pending waits or
events; each suspension must be resumed by its durable identity, after which
completed child effects are retained and the join continues only when all
children finish. This is the accepted bounded policy proof for `parallel`;
unbounded fan-out and alternative join policies remain separate contracts.

`sequence` is deliberately not a keyword. An ordinary VJ block is the
sequential composition construct.

### 4.3 Branching

```ebnf
BranchStmt         = ChooseStmt ;
ChooseStmt         = "choose" ChooseResult? ":" NEWLINE INDENT ChoiceArm+
                     ChoiceElse? DEDENT
ChooseResult       = "as" Name ;
ChoiceArm          = "when" DecisionExpression ":" NEWLINE INDENT BlockItem+ DEDENT ;
ChoiceElse         = "else" ":" NEWLINE INDENT BlockItem+ DEDENT ;
DecisionExpression = Expression ;
```

The parser and type checker accept a boolean `DecisionExpression`. The current
native lowering contract is deliberately bounded: scalar comparisons, boolean
`&&`/`||`, unary `!`, and the boolean ternary form (`condition ? trueBranch :
falseBranch`) over lowerable literals, inputs, members, and prior operation
results are materialized as ordered `EVALUATE` operations before the `CHOOSE`;
the arm stores the resulting evaluator operation id. A declared,
non-variadic VJ function returning `bool` remains supported as a stable
decision evaluator when its arguments are lowerable workflow values; the
evaluator is materialized as an ordered `EVALUATE` operation before the
`CHOOSE`. Zero-argument calls may remain direct decision bindings. Unsupported
calls or expressions still receive an explicit compiler diagnostic until their
deterministic evaluator contract is specified. A `choose` control is exclusive.

An evaluator argument may be an earlier lowerable evaluator call in the same
sequential workflow block. Lowering must publish the inner result as an
`OPERATION_RESULT` and emit the outer evaluator after it; the dependency is
part of the Workflow IR and replay contract.
Multi-choice
and deferred-choice semantics use separate controls in G4; they must not be
silently encoded as ordinary `if` or `choose`.

Workflow IR ABI v4 reserves a distinct `CHOOSE` operation with an ordered arm
table. Every arm has a stable index, a child block, and either a deterministic
condition binding, a materialized boolean condition operation id, or a terminal
`else` marker. This preserves selected-arm
identity for durable execution; it is deliberately not represented as a
chain of ordinary `IF` operations. The layout form above is accepted by the
maintained LL(*) parser path. Braced `choose` arms are not
accepted syntax yet, because an unparenthesized expression followed by `{` is
ambiguous with a VJ struct literal; they require a separately specified,
tested delimiter. The source-backed Artifact and its canonical Workflow IR
digest include every arm's index, else marker, decision binding, and block;
runtime replay persistence remains required before `choose` has durable
executable workflow acceptance.

For the bounded durable replay contract, a selected choice arm or a completed
`race firstSuccess` may be followed by a root-owned suspended `try`; its active
phase and catch/finally ownership are part of the serialized Workflow runtime
state. Timeout, retry, parallel, and other nested scope combinations remain
separate contracts until their state machines are versioned and restored
explicitly.
The bounded root-timeout replay slice also serializes the timeout operation,
body/handler ownership, and frame depths; restore may then deliver the timeout
through the normal expiration path. Child timeout scopes inside race branches,
retry attempts, or parallel children remain separate contracts.

The bounded root-retry replay slice likewise permits one retry child frame
with a RETRY-owned suspended `wait` after a selected `choose` or completed
`race firstSuccess`; retry attempt metadata and pending ownership are restored
before resumption. Retry-internal `try`/`timeout`, multiple retry scopes, and
retry combined with parallel or foreach remain separate contracts.

The bounded retry-child nested-scope replay slice now permits one retry child
to suspend inside a RETRY-owned `try` or `timeout`, or to own one nested
`parallel`/`foreach` scope with its pending child suspension(s). ABI v7
persists those child scope frames separately from root scopes and restores
their owner, operation, phase, child index, and frame-depth invariants before
resumption. Completed parallel/foreach child branches may have empty frame
stacks because their external effects have already occurred; pending branches
must retain their active frame. Multiple retry scopes, more than one nested
collection scope, and mixed nested-scope combinations remain separate
contracts.

`choose as resultName:` is the explicit result contract. Every arm must produce
the same resolved JSON-serializable result type through a returning Activity or
evaluator binding; the selected arm's operation result is copied to the
CHOOSE operation result and is available as `resultName` after the control.
Missing arm results and incompatible arm result types are compile errors. This
is a value merge, not an implicit merge of mutable aggregate state: branch-local
aggregate mutations remain isolated unless a separate aggregate merge contract
is introduced.

The current structured-mutation slice permits an already-declared mutable
aggregate to be updated inside the selected `choose` arm with `=`, `+=`, `-=`,
`*=`, `/=`, or `%=` on a member or index path. The arm may publish the updated
aggregate to an explicit sink in that same arm. Arm-local operation results are
isolated: a mutation from one arm is not an input to another arm. An explicit
`choose as resultName:` value result is allowed, but it does not merge mutable
aggregate state. `parallel`, `join`, `race`,
`retry`, timeout, fan-out, map, and reduce child scopes continue to reject
cross-boundary mutation because their concurrency, retry, or aggregation state
contracts do not yet define ownership and rollback.

### 4.4 Fan-out and aggregation

```ebnf
FanoutStmt         = ForeachStmt
                   | ParallelForStmt
                   | MapStmt
                   | ReduceStmt ;

ForeachStmt        = "foreach" Name "in" CollectionBinding Block ;
ParallelForStmt    = "parallelFor" Name "in" CollectionBinding LimitClause Block ;
MapStmt            = "map" Name "in" CollectionBinding "as" Name LimitClause? Block ;
ReduceStmt         = "reduce" Name "with" ReducerBinding "as" Name ;
LimitClause        = "limit" Integer ;
CollectionBinding  = Name ;
ReducerBinding     = ActivityRef ;
```

`foreach` and `parallelFor` are runtime fan-out controls, not aliases for the
ordinary compiler loop. `foreach` is sequential and lowers with a fixed
concurrency of one. `parallelFor` requires an explicit positive `limit` and
lowers to bounded parallel execution. The initial accepted slice uses a named
collection binding; VM and native adapters obtain cardinality from the required
host enumerator. The current item-value slice supports a host-resolved primitive
item in Activity inputs (for example `process(item)`); the IR records a
dedicated dynamic argument and VM/native adapters materialize it per iteration.
`map` and `reduce` are accepted by both parser paths and lower through
Workflow IR v8. Their spelling binds the map result explicitly, avoiding the
earlier undefined `reduce results` candidate. `map item in records as normalized:` binds
one ordered result collection. Its body must contain exactly one synchronous
Activity call whose primitive return value becomes the result at the matching
input index. `limit N` is optional; an omitted limit uses the runtime's bounded
worker limit, while a supplied limit must be positive. A map completes only if
every item succeeds; it publishes neither a partial collection nor an item
result after any failure or cancellation. Completion order never changes the
result order.

`reduce normalized with mergeResults as merged` consumes that complete ordered
map result binding; an arbitrary `[T]` input or local array is not a reduce
collection. `mergeResults` is a resolved two-input Activity binding: the
accumulator is the first result and the next source-order value is the second.
For zero map results, reduction is rejected unless a later explicit seed form
is specified; for one result, `merged` is that value and the reducer is not
called. The reducer and its output use the same initial primitive-value domain
as `map`: the MAP binding must resolve to an array result, and the reducer's
first parameter, second parameter, and return type must each exactly match the
array element type. A mismatch is a semantic error before Workflow IR or
native emission, rather than a deferred runtime/native ABI failure. The
current implementation covers primitive scalar values and
executes the same ordered fold through the generic runtime, VM, and native
adapters. Artifact identity version 2 now also carries a deterministic
canonical Workflow IR digest, including map and reduce side-table metadata;
sidecar schema version 2 persists and checks that digest. Concrete
JSON-serializable object/array results are covered by the verified runtime/VM/
native slice; user-defined aggregate schemas, adapter-level durable
mid-map/reduce snapshots,
map-task compensation ownership, cancellation policy extensions, and
partial-result publication remain later contract work and must be rejected
rather than silently approximated.

### 4.5 Reliability

```ebnf
ReliabilityStmt    = RetryStmt
                   | TimeoutStmt
                   | WorkflowTryStmt ;

RetryStmt          = "retry" RetryPolicy Block ;
RetryPolicy        = "max" Integer BackoffClause? RetryPredicate? ;
BackoffClause      = "backoff" BackoffSpec ;
BackoffSpec        = "fixed" Duration
                   | "exponential" Duration?
                   | "exponential" "jitter" Duration? ;
RetryPredicate     = "when" Expr ;
TimeoutStmt        = "timeout" Duration TimeoutBody TimeoutHandler ;
TimeoutBody        = "body" Block ;
TimeoutHandler     = "onTimeout" Block ;

WorkflowTryStmt    = "try" Block CatchClause+ FinallyClause?
                   | "try" Block FinallyClause ;
CatchClause        = "catch" TypeName? Name? Block ;
FinallyClause      = "finally" Block ;
```

Retries require a valid idempotency contract for external effects. The current
timeout contract has one explicit policy: on expiry it cancels the active body
scope and runs the required `onTimeout` handler. Both `body` and `onTimeout`
blocks are mandatory in source, so no cancellation or handler behavior is
inferred from parser defaults. Mark-only and non-cancelling timeout policies
remain future IR/ABI work.

The current G2 slice accepts `retry max Integer` with a positive attempt count,
an optional `backoff fixed Duration`, `backoff exponential Duration`, or
`backoff exponential jitter Duration` with an explicit positive base duration,
and an optional `when` predicate in either
canonical layout or the explicit-brace migration block. Exponential delay is
deterministic: for failed attempt `n` (1-based), the delay is
`min(base * 2^(n-1), UINT64_MAX)` with saturating arithmetic. The executable
predicate subset is a zero-argument Boolean function reference/call resolved
through the ordinary VJ function ABI; other expressions are rejected during
Workflow lowering with an owning diagnostic. It lowers to the existing
`RETRY` operation with one body child block, operation-local backoff kind and
base-duration metadata, and an optional predicate binding. Exponential jitter
uses deterministic full-jitter sampling in the inclusive range
`1..min(base * 2^(n-1), UINT64_MAX)`; the stable operation identity is mixed
into the seed, so VM, native, and durable timer recovery compute the same delay
for the same failed-attempt index. On a failed attempt, the predicate is
evaluated before scheduling another attempt; false prevents further retry and
preserves failure. The native timeout slice accepts `timeout Duration body:`
followed by `onTimeout:` and lowers to the existing `TIMEOUT` operation with
explicit body and handler child blocks. Idempotency declarations, durable retry scheduling
policy beyond deterministic backoff, and additional timeout policies remain
unimplemented. Native VJ `try`/`catch`/`finally` lowers directly to the `TRY`
operation. Catch child blocks retain source order and their optional type names
in Workflow IR. On a failure, the runtime selects the first typed clause whose
canonical failure type matches, or the first untyped clause as the fallback;
an unmatched typed failure continues through `finally` and propagates. VM and
generated-native adapters provide the same built-in failure-type contract,
while user-defined exception identities remain a separate language-runtime
boundary.

### 4.6 Suspension and cancellation

```ebnf
SuspensionStmt     = WaitStmt
                   | DelayStmt
                   | TimerStmt
                   | AwaitEventStmt ;

WaitStmt           = "wait" "for" Expr TimeoutClause? ;
DelayStmt          = "delay" Duration ;
TimerStmt          = "timer" Duration ;
AwaitEventStmt     = "awaitEvent" EventSelector TimeoutClause? ;
TimeoutClause      = "timeout" Duration ;
Duration           = PositiveInteger DurationUnit ;
DurationUnit       = "ms" | "s" ;
EventSelector      = StringLiteral | QualifiedName ;

CancellationStmt   = "cancel" CancelTarget;
CancelTarget       = "currentScope"
                   | "parentScope"
                   | ActivityTarget ;
ActivityTarget     = QualifiedName ;
```

Every suspension has a durable identity, correlation key, resume source,
duplicate-delivery policy, and cancellation cleanup contract.

The post-GA `delay`/`timer` contract is frozen in
[`vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md`](vj-workflow-delay-timer-contextual-control-contract-2026-08-16.md).
That contract is normative for duration normalization, scope legality, stable
identity, durable UTC due time, duplicate/stale delivery, and cancellation.
The grammar productions remain planned until `WF-POSTGA-010` owns their
parser/AST/IR/runtime implementation; contextual-head registration alone must
not make either form executable.

The post-GA `awaitEvent` contract is frozen in
[`vj-workflow-await-event-contextual-control-contract-2026-08-16.md`](vj-workflow-await-event-contextual-control-contract-2026-08-16.md).
It is normative for static event selection, instance correlation, timeout
competition, durable subscription identity, delivery deduplication, replay,
and cancellation cleanup. Its implementation remains ordered after this
contract cell.

`cancel currentScope` cancels the workflow instance. The bounded
`cancel parentScope` contract is valid only inside a `parallel` child. It
cancels the nearest enclosing parallel scope, invokes pending wait/event and
timeout cleanup in source child order, prevents all remaining child
operations in that scope from running, and then allows the enclosing workflow
to continue. A root-level `parentScope`, parent targets inside unsupported
collection owners, and expression-selected cancellation targets are rejected
by lowering. Durable cancellation snapshots and replay remain separate
contracts. An expression target is a statically resolved declared Activity
reference, including a qualified member or scope path; calls, arbitrary
runtime expressions, and undeclared names are rejected before Workflow IR
publication. The resolved binding is passed to the host cancellation path
before the workflow instance is terminated.

### 4.7 Durability and compensation

```ebnf
DurabilityStmt     = CheckpointStmt
                   | OnceStmt
                   | ContinueAsNewStmt
                   | CompensateStmt ;

CheckpointStmt     = "checkpoint" ("after" Expr)? ;
OnceStmt           = "once" IdempotencyClause Block ;
ContinueAsNewStmt  = "continueAsNew" Expr ;
CompensateStmt     = "compensate" Block ;
IdempotencyClause  = "with" "idempotencyKey" StringLiteral ;
```

Compensation tracks completed effects and executes registered reverse actions
according to scope ownership. It is not an alias for `catch`.

The current executable `once` contract requires a non-empty string literal key:

```vj
once with idempotencyKey "release:42":
    record()
```

The key is preserved as the `ONCE` operation binding and the control owns one
`BODY` child block. Before entering that body, the VM/native runtime invokes
the host idempotency-claim callback. `CLAIMED` executes the body,
`DUPLICATE` skips it and succeeds, and `ERROR` fails closed. The current body
must be non-suspending; dynamic expressions, empty keys, and suspending bodies
are rejected before Workflow IR publication. This is the bounded callback-mediated
idempotency slice. State-store adapter ownership, crash recovery, replay
semantics, and interaction with parallel/compensation remain open WF-LANG-005
work. The bounded sequential retry/once interaction and succeeded/failed
outcome and static JSON payload replay are closed by the source-backed VM/native
owners. A claimed external effect with no committed result fails closed on
duplicate and is never implicitly re-executed; explicit recovery/compensation
and broader cross-control replay policy remain separate reliability owners.
`compensate` and `cancel` controls inside the body are also rejected until
their durable replay and ownership policies are accepted.
The bounded `parallel` interaction is source-owned: a sibling branch may run
again on a later workflow execution, while the durable `once` branch must not
re-execute after its result has been committed.

### 4.8 Activity statements

An activity statement is an ordinary VJ expression whose resolved type carries
the `WorkflowActivity` effect. The compiler must not classify arbitrary calls
as activities by shape alone.

```ebnf
ActivityStmt       = ActivityRef ActivityArguments? ActivityDataClause? ;
ActivityRef        = Name ("." Name)* ;
ActivityArguments  = "(" ArgumentList? ")" ;
ActivityDataClause = "with" Expr ;
```

The canonical source identity is the complete resolved path, not only its last
member. For example, `erp.orders.publish` must not be reduced to `publish`.

The currently implemented Activity subset accepts a bare qualified reference,
a call with literal/input/static-JSON arguments, or ordinary local/imported VJ
helper calls as positional arguments. Every helper must have a body, exact
arity, and a non-void result owned by the Workflow value contract. Imported
helpers are resolved only through the finalized module-loader graph: named
imports and namespace/module-alias member calls retain their source lookup
identity, while the emitted evaluator uses the origin module's canonical
`module::linkName` function identity. Scalar results and JSON-serializable
aggregate results (`object`, `any`, arrays, and named aggregate types) are
materialized as `OPERATION_RESULT` values. A generic helper is accepted only
when the call carries one explicit type argument for every declared type
parameter; semantic analysis must resolve those arguments before Workflow IR
publication. The aggregate result family includes JSON-safe object, array, and
named-struct values. A typed struct literal crossing the workflow host
boundary is encoded as canonical object JSON after the same field/type
validation performed by ordinary VJ semantic analysis. The evaluator uses the
ordinary emitted generic-function ABI and records the concrete scalar result
category when applicable; it does not invent a workflow-specific wrapper.
Implicit generic inference and
incomplete explicit argument lists remain rejected at the Workflow lowering
boundary. Leaf arguments use the existing
literal, declared workflow-input, or iteration-item sources. Nested helper
calls are lowered in post-order: each call emits an `EVALUATE` operation, and
its parent receives an `OPERATION_RESULT` reference to the already preceding
evaluator in the same Workflow block. VM and native execution invoke every
helper through the ordinary VJ function ABI rather than a second workflow
expression interpreter. A bounded member-read form is also accepted: the
root must be a declared named-struct workflow input, the path may traverse
named struct fields, and the terminal field must be `int`, `float`, `bool`,
`string`, or `null`. Dynamic objects, arrays, operators, conditionals, and
cross-block references remain rejected when they are used as outer expressions
outside the explicit JSON/aggregate result contract.

For example, `customer.address.city` lowers as one typed member-input
argument whose base identity is `customer`, whose path is `address.city`, and
whose terminal type is `string`. The source compiler resolves the path against
the same schema table used for input validation; it does not infer fields from
runtime JSON. VM and native adapters share one JSON path extractor and scalar
conversion routine, and reject missing paths, malformed JSON, non-scalar
terminals, non-finite numbers, and values incompatible with the declared
terminal type before invoking the Activity.

A result-rooted member read may also use an explicitly instantiated generic
helper when the concrete return resolves to a named or applied schema, for
example `identity<Envelope<int>>(makeEnvelope()).value`. The generic type
argument is resolved by the caller's semantic scope, and each applied schema
field is substituted before Workflow IR publication; the projection stores the
preceding evaluator identity, static path, and scalar terminal type. Implicit
generic calls, unresolved schema graphs, unresolved dynamic member paths, and
runtime object dispatch remain rejected until their own deterministic contracts
exist. Static non-negative integer indexes are allowed inside this result path,
for example `identity<IndexedEnvelope<int>>(makeIndexedEnvelope()).history[0]`;
the index must target an array-typed schema field and fixed-array bounds are
checked during lowering. Dynamic selectors are represented by one ordered
sequence. Each selector is either an integer input or a string-key input, and
each descriptor owns the static member/index path immediately before it.
Selectors may appear in any semantically valid order and may be repeated
without a grammar-specific maximum: for example,
`makeCube().cube[row][layer][column]`,
`makeEnvelope().payload[field].items[position]`, and
`makeEnvelope().history[position].payload[field][other]` use the same
contract. Static member and non-negative index segments may occur between
dynamic selectors and after the final selector. Schema-aware lowering verifies
known fields, array element types, and fixed-array bounds; dynamic
object/array boundaries continue as runtime `any` values when their declared
type cannot prove the next selector statically. Non-integer/non-string
selector expressions, missing input declarations, invalid static bounds, and
incompatible known schema transitions remain rejected before Workflow IR
publication. VM and native adapters consume the descriptor sequence in order,
apply each owned static path, resolve the selector, and apply the terminal
suffix using identical JSON/value conversion rules. The descriptor sequence,
not ordinal fields, is the language and ABI contract. A result-rooted
declared `object` path also supports one terminal dynamic string key, for
example `makeEnvelope().payload[field]`, when `field` is a root workflow
declaration of type `string`; the selected terminal is typed as `any` and is
serialized through the existing JSON result contract. Dynamic keys may be
followed or preceded by further integer/key selectors whenever the declared
types and runtime container transitions make the projection valid. The key
remains an ordered descriptor, static paths remain descriptor-owned metadata,
and the selected terminal is serialized through the same `any` contract.

For an imported helper, the structured return type is resolved against the
helper's defining module AST and source path, while explicit type arguments are
resolved against the caller's scope. VM and native Activity argument
materialization must apply the `MEMBER_RESULT` or `DYNAMIC_MEMBER_RESULT`
projection, including any dynamic-result suffix, before host dispatch; passing
projection metadata directly to a host is invalid.

The operator-expression slice accepts numeric binary `+`, `-`, `*`, `/`, and
`%` with the language's standard promotion rule: when one operand is `int`
and the other is `float`, lowering emits an explicit
`__vj.workflow.cast.int_to_float` evaluator for the integer operand and the
result is evaluated by the typed float operation. Homogeneous `int` and
homogeneous `float` operands remain direct typed evaluators. It also accepts
homogeneous `bool` logical `&&` and `||`, plus numeric unary `-` for `int` and
`float` and boolean unary `!`, inside an
Activity argument. Each
operator is lowered to a typed `EVALUATE` operation in source order, so nested precedence such as
`orderId / 2 + 1 * 2 + 5 % 2` emits the corresponding integer evaluators before
the final Activity receives the last operation result. A float expression such
as `orderId / 2.0 + 1.5 * 2.0 + 5.5 % 2.0` emits the equivalent `float.div`,
`float.mul`, `float.add`, and `float.mod` chain; mixed operands add explicit
integer-to-float evaluator operations before the float chain. A boolean expression such as
`orderId && true || false` emits `bool.and` before `bool.or` according to
normal operator precedence; `!(orderId && false)` emits the `bool.and` result
before the `bool.not` evaluator. Operands may be literals, declared scalar inputs,
scalar member reads, or results of an earlier same-type operator in the same
block; mixed numeric expressions use the explicit integer-to-float evaluator
described above. The VM uses the language's wrapping integer arithmetic and returns
the language divide-by-zero result for integer or float division by zero;
native LLVM checks the divisor before invoking either evaluator and handles
`INT64_MIN / -1` and `% -1` with the same integer results. The boolean slice
requires both operands to be `bool`; it does not coerce integers or other
values, and its VM/native result is a typed boolean Activity argument. The
bounded ternary slice accepts a boolean condition and matching branches of type
`int`, `float`, `bool`, `string`, `null`, or `any`. An `any` branch may be a
bounded dynamic schema-result projection whose selected aggregate is materialized
as canonical JSON; for example,
`enabled ? (makeFirst().history[indexPosition].payload[indexField] as any) :
(makeSecond().history[indexPosition].payload[indexField] as any)`. Numeric unary
`-` accepts only a
typed `int` or `float` operand and emits a dedicated typed `EVALUATE`
operation; `bool`, `string`, `null`, and unsupported operands are rejected.
An `int`/`float` branch pair uses
the same explicit integer-to-float evaluator as arithmetic; other branch type
mismatches are rejected before Workflow IR publication. The condition and
branches may use literals, declared scalar inputs, scalar member reads, or
earlier pure evaluator results in the same block. The ternary itself is one
typed `EVALUATE` operation whose result can feed a later Activity. Effectful
calls, aggregate arithmetic, and dynamic expressions outside this bounded
schema-result projection remain outside the contract. VM and native execution
select the same branch and preserve the result kind; `any` results reach the
next operation as canonical JSON. Float modulo, boolean negation of non-boolean values, and
unsupported operand types remain rejected until their own typed contracts are
implemented. Float `%` uses the language remainder operation and reports the
same divide-by-zero result as float `/` when its right operand is zero; it does
not silently produce an IEEE infinity/NaN result.

The bounded aggregate equality slice accepts only `==` and `!=` when both
operands are JSON-safe aggregate values (`any`, `object`, arrays, named
schemas, or an earlier evaluator result with one of those result identities).
The evaluator parses both canonical JSON values and applies structural JSON
equality: object member order does not affect equality, array order does, and
numeric values follow the JSON equality implementation without language-level
numeric promotion. `==` returns `true` for equal values and `!=` returns its
logical negation. Scalar equality, ordering, aggregate arithmetic, and
non-canonical or cyclic values remain rejected before Workflow IR publication.

The first executable `with` data-flow slice accepts
one trailing scalar-literal clause, for example `publish() with 7`,
`publish() with true`, or `publish() with "ready"`. Integer, float, boolean,
string, and null literals are recorded
as an additional typed Activity input after the positional arguments and reach
both VM and native execution when the declared parameter type is compatible.
Static object, array, and tuple literals are also accepted as positional
Activity arguments when every transitive value is JSON-safe. They are lowered
to deterministic compact JSON and materialized as a VJ object/array value in
both VM and native execution. Identifiers, operators, calls, spreads, duplicate
object keys, runtime objects, and other dynamic `with` expressions remain
rejected until the data-flow resolver owns their schemas and serialization. The
bounded exception is a pure `any` ternary whose condition is a declared boolean
input and whose branches are the supported dynamic named-schema projections.
It lowers to `__vj.workflow.ternary.any` and passes the same canonical JSON
validation before an `any` Activity parameter receives the result.
The same bounded `with` family accepts aggregate `==` and `!=` over two
supported dynamic projections; those evaluators produce a typed `bool` and
are compatible only with a declared boolean Activity parameter.
The bounded scalar extension also accepts pure boolean `!`, `&&`, or `||`
expressions over declared boolean inputs and boolean literals; unary negation
lowers to the typed `__vj.workflow.unary.bool.not` evaluator, conjunction
lowers to `__vj.workflow.binary.bool.and`, and logical-or lowers to the existing
typed `__vj.workflow.binary.bool.or` evaluator. These forms are compatible
only with a declared boolean Activity parameter. Other dynamic `with` operators
remain rejected.
The same `with` boundary also accepts the bounded pure integer `+` form over a
declared integer input and an integer literal; it lowers to
`__vj.workflow.binary.int.add` and is compatible only with a declared integer
Activity parameter. The corresponding pure integer `-` form lowers to
`__vj.workflow.binary.int.sub` under the same compatibility rule. The pure
integer `*` form is also
accepted and lowers to `__vj.workflow.binary.int.mul` under the same rule.
The pure integer `/` form is accepted for a statically nonzero integer
divisor and lowers to `__vj.workflow.binary.int.div`; zero-divisor behavior
continues to follow the separately defined integer division contract.
The pure integer `%` form is accepted for a statically nonzero integer divisor
and lowers to `__vj.workflow.binary.int.mod` under the same rule. Other numeric
`with` operators remain outside this slice.
The bounded pure integer `<` form over two integer operands is also accepted;
it lowers to `__vj.workflow.binary.int.lt`, produces a typed boolean result, and
is compatible only with a declared boolean Activity parameter. The corresponding
pure integer `<=`, `>`, and `>=` forms lower to
`__vj.workflow.binary.int.le`, `__vj.workflow.binary.int.gt`, and
`__vj.workflow.binary.int.ge` respectively, under the same typed boolean
Activity contract. All four integer ordering operators use signed comparison
semantics and are accepted at the `with`-Activity, `output`, `publish`, and
`artifact` expression sinks. Unsupported ordering forms outside this typed
contract remain rejected before Workflow IR publication.
The pure float `+` form over a declared float input and a float literal is also
accepted; it lowers to `__vj.workflow.binary.float.add` and is compatible only
with a declared float Activity parameter. The pure float `-` form lowers to
`__vj.workflow.binary.float.sub` under the same compatibility rule. The pure
float `*` form lowers to `__vj.workflow.binary.float.mul` under the same rule.
The pure float `/` form is accepted for a statically nonzero float divisor and
lowers to `__vj.workflow.binary.float.div`; zero-divisor behavior follows the
separately defined float division contract.
The pure float `%` form is accepted for a statically nonzero float divisor and
lowers to `__vj.workflow.binary.float.mod` under the same rule; zero-divisor
behavior follows the same float remainder contract.
The bounded mixed numeric `with` form accepts a declared integer input with a
float literal; it emits `__vj.workflow.cast.int_to_float` before the typed
float evaluator and is compatible only with a declared float Activity
parameter. The mixed `int - float` form is accepted under the same explicit
cast and `Activity(float)` compatibility rule. The mixed `int * float` and
`int / float` forms are accepted under the same rule; division requires a
statically nonzero float literal divisor. The mixed `int % float` form is
accepted under the same explicit cast and `Activity(float)` compatibility rule,
and requires a statically nonzero float literal divisor. The reverse
`float + int` form is accepted under the same float-promotion rule and emits
an explicit `__vj.workflow.cast.int_to_float` evaluator for the integer
operand.
The reverse `float - int` form is accepted under the same float-promotion rule
and emits an explicit `__vj.workflow.cast.int_to_float` evaluator for the
integer operand.
The reverse `float / int` form is accepted under the same float-promotion rule,
and requires a statically nonzero integer literal divisor.
The reverse `float * int` form is accepted under the same float-promotion rule
and emits an explicit `__vj.workflow.cast.int_to_float` evaluator for the
integer operand.
The reverse `float % int` form is accepted under the same float-promotion rule,
and requires a statically nonzero integer literal divisor.
The same `with` boundary accepts a pure scalar expression chain; for example,
`orderId / 2 + 1 * 2 + 5 % 2` preserves precedence and lowers each evaluator
in source order before the final `Activity(int)` argument.
An earlier helper result with a known schema may supply a scalar member to the
same chain; for example, `makePayload().value + 1` preserves the helper result
dependency before the typed integer evaluator and `Activity(int)` argument.
The same schema-result rule accepts `makePayload().value - 1`, preserving the
`MEMBER_RESULT` dependency before the typed integer subtraction evaluator and
the `Activity(int)` argument.
It also accepts `makePayload().value * 1`, preserving the same dependency
before the typed integer multiplication evaluator and `Activity(int)`.
It also accepts `makePayload().value / 1` for a statically nonzero divisor,
preserving the same dependency before the typed integer division evaluator and
`Activity(int)`.
It also accepts `makePayload().value % 1` for a statically nonzero divisor,
preserving the same dependency before the typed integer modulo evaluator and
`Activity(int)`.
For a float-valued schema member, `makePayload().value + 1.5` is accepted with
the same dependency ordering before the typed float addition evaluator and
`Activity(float)`.
The corresponding float subtraction form `makePayload().value - 0.5` follows
the same ordering before the typed float subtraction evaluator and
`Activity(float)`.
The corresponding float multiplication form `makePayload().value * 2.0`
follows the same ordering before the typed float multiplication evaluator and
`Activity(float)`.
The corresponding float division form `makePayload().value / 0.5` is accepted
for a statically nonzero divisor and follows the same ordering before the typed
float division evaluator and `Activity(float)`.
The corresponding float modulo form `makePayload().value % 1.0` is accepted
for a statically nonzero divisor and follows the same ordering before the typed
float modulo evaluator and `Activity(float)`.
For an integer-valued schema member combined with a float literal,
`makePayload().value + 1.5` inserts the explicit
`__vj.workflow.cast.int_to_float` evaluator before the typed float addition;
the resulting value is compatible with `Activity(float)`. The corresponding
mixed multiplication form `makePayload().value * 1.5` uses the same explicit
cast and typed float multiplication contract before `Activity(float)`.
The corresponding mixed subtraction form `makePayload().value - 1.5` uses the
same explicit cast and typed float subtraction contract before `Activity(float)`.
The corresponding mixed division form `makePayload().value / 2.0` uses the
same explicit cast and typed float division contract before `Activity(float)`;
the divisor must be statically nonzero.
The corresponding mixed modulo form `makePayload().value % 2.0` uses the same
explicit cast and typed float modulo contract before `Activity(float)`; the
divisor must be statically nonzero.
For a float-valued schema member combined with an integer literal,
`makePayload().value + 1` emits `__vj.workflow.cast.int_to_float` for the
integer operand before the typed float addition and `Activity(float)`.
The corresponding reverse subtraction form `makePayload().value - 1` uses the
same explicit cast and typed float subtraction contract before `Activity(float)`.
The corresponding reverse multiplication form `makePayload().value * 2` uses
the same explicit cast and typed float multiplication contract before
`Activity(float)`.
The corresponding reverse division form `makePayload().value / 2` uses the
same explicit cast and typed float division contract before `Activity(float)`;
the divisor must be statically nonzero.
The corresponding reverse modulo form `makePayload().value % 2` uses the same
explicit cast and typed float modulo contract before `Activity(float)`; the
divisor must be statically nonzero.

The current Workflow IR ABI (v33) carries each argument as a typed
`VjWorkflowArgumentSpec`. Integer, float, boolean, string, and `null` literals
are preserved in source order. The IR owns the copied strings, and the VM
adapter materializes them as `VjValue` arguments before invoking the activity
binding. `OPERATION_RESULT` stores the ID of a preceding same-block evaluator;
the structured runtime owns copied string/JSON results. `MEMBER_INPUT` carries
the base input name/type plus the schema-resolved member path/terminal type;
`MEMBER_RESULT` carries the preceding evaluator ID plus a schema-resolved
static path/terminal type. `DYNAMIC_MEMBER_INPUT` carries the declared object
input name/type, static container path, one ordered selector-descriptor
sequence, terminal suffix, and terminal type.
`DYNAMIC_MEMBER_RESULT` carries the preceding
evaluator ID, the same ordered selector-descriptor sequence, schema path,
optional static suffix path, and terminal type. Each descriptor records
selector kind, declared input identity, and the static member/index path
immediately before that selector. Generated native Workflow ABI v33 carries
the same ordered operation/result-reference and member-projection contract.
Historical ordinal selector fields and ordering flags are not part of the
current ABI.

### 4.9 Activity declarations and effects

The declaration syntax is implemented for the initial typed-signature slice:

```ebnf
ActivityDecl       = "activity" QualifiedName "(" ParameterList? ")"
                     ReturnClause? ActivityEffect (";" | LocalBody) ;
ReturnClause       = "->" TypeName ;
ActivityEffect     = "effect" EffectName ;
LocalBody          = "{" VjStmt* "}" ;
EffectClause       = "effect" EffectName
                   | "idempotent" "by" Expr
                   | "retry" RetryPolicy
                   | "timeout" Duration
                     | "cancellable" ;
```

The current implementation accepts one required `effect Name` clause. A
semicolon-terminated declaration is host-bound; `effect local { ... }` declares
an Activity implemented by VJ and keeps its body on the ordinary VM/native
function path. The parser, semantic validator, formatter, and workflow lowering
preserve the typed parameter/return signature, complete qualified declaration
path, and Activity identity. Workflow calls and reducers must resolve to an
Activity declaration with a non-empty effect; ordinary VJ functions are not
classified as workflow tasks by call shape. Multiple policy clauses and
explicit data-flow clauses remain open WF-LANG-004 work.

The semantic layer resolves an activity declaration to a versioned Activity
Binding with input/output schemas, side-effect class, connector capability,
retry/timeout policy, cancellation policy, and authorization requirements.

### 4.10 Data flow

```ebnf
InputDecl          = "input" Name ":" TypeName ;
BuiltinInputType   = "any" | "int" | "float" | "bool"
                   | "string" | "null" | "object" ;
BuiltinArrayInput  = "[" (BuiltinInputType | BuiltinArrayInput) "]" ;
WorkflowSchemaType = Name | "[" WorkflowSchemaType "]" ;
OutputDecl         = "output" Name "from" Expr ;
PublishStmt        = "publish" Expr ("as" Name)? ;
ArtifactStmt       = "artifact" Name "from" Expr ;
```

`with`, `input`, `output`, `publish`, and `artifact` make cross-scope data
movement explicit. The accepted scalar-literal `with` slice is executable; the
semantic layer still needs to define serialization, visibility, ownership, and
schema compatibility for the remaining forms.

The implemented `input` slice has a deliberately finite execution contract. An
`input name: TypeName` declaration is valid only in the workflow entry body and
introduces a typed workflow binding; it is not an ordinary mutable VJ local.
An Activity argument may reference that declared name, and the lowered IR
preserves the complete input name and declared type identity. VM and native
execution resolve the value through the host input callback immediately before
the Activity call. A missing callback, unknown input, or incompatible resolved
value fails the workflow before the Activity is invoked. The resolver is shared
by VM and native adapters, and input values are never silently replaced with
`null`, a default, or a compile-time placeholder. Nested-scope declarations and
undeclared input references are rejected; input mutation remains rejected until
separately specified. An `object` input referenced by an `artifact`, `output`,
or `publish` statement is host-provided as canonical JSON bytes; the same
applies to declared Activity arguments. Runtime object-valued expressions
remain outside this finite slice; only static JSON-safe object/array/tuple
literals and host-resolved `object` inputs are accepted. An `object` input
may be projected by any non-empty ordered sequence of dynamic integer indexes
and string keys. Each selector must be a declared root workflow input of type
`int` or `string`; static member and non-negative index paths may occur
before, between, or after dynamic selectors. The compiler records the base
path, every selector identity and kind, every descriptor-owned static path,
and the terminal suffix independently. VM and native materializers apply this
same sequence in order through the shared JSON path/value contract. There is
no grammar-specific maximum selector count or fixed key/index ordering. A
root integer selector on a declared `object` input is rejected unless a
preceding static path or string selector establishes a possible container
boundary; runtime object/array boundaries that cannot be proven statically
are validated when materialized. Non-string/non-integer selectors, undeclared
inputs, invalid static indexes, and incompatible known transitions are
rejected before Workflow IR publication. Builtin input types require matching
host ABI kinds: `int`, `float`, `bool`, `string`, and `null` accept
only their corresponding argument kinds, the `object` input accepts
canonical JSON, and `any` accepts every valid workflow argument. The ordered
descriptor sequence is the only language and ABI representation; ordinal
fields and historical depth boundaries are not part of the contract.
`[any]` is the first accepted parameterized
aggregate input and requires canonical JSON whose root is an array. `[int]`
also requires an array root, and every element must be an integral JSON number
inside VJ's tagged-integer interval `[-2^47, 2^47)`. `[float]` requires an
array root whose elements are finite JSON numbers; integral JSON numbers are
materialized as VJ float values rather than retaining integer runtime tags.
`[bool]` requires an array root containing only JSON booleans, which retain VJ
boolean runtime tags on both execution paths. `[string]` requires an array root
containing only JSON strings; Activity results copy the selected UTF-8 bytes
into Workflow-owned storage before temporary VM/native values may be released.
`[object]` requires an array root containing only JSON objects. A selected
element returned from an Activity is serialized to canonical JSON and copied
into Workflow-owned result storage. `BuiltinArrayInput` composes recursively:
the runtime requires one JSON array at every declared nesting level and applies
the same builtin leaf rule only at the final boundary. VM and native float
materializers recursively convert integral JSON leaves for every declared
`float` array depth. The compiler and both execution adapters consume one
parsed leaf-plus-depth identity rather than maintaining per-shape string
whitelists. `[[int]]` and `[[float]]` have source-backed VM/native execution,
negative structural validation, formatter, and real native-LSP evidence;
one-level fixtures retain direct coverage of every other approved leaf family.
The named-schema contract is source-derived rather than host-declared. A
workflow input or body-less Activity parameter/result may name a local or
imported VJ struct, an applied generic struct, or a generic/local/imported type
alias resolving to one. Builtin dynamic and fixed-size arrays compose at every
field level. Productive recursive schemas are accepted only when every cycle
crosses an array boundary; required-field and infinitely expanding generic
cycles fail closed. Workflow IR ABI v33 owns the ordered schema and field
table plus typed result/member projections; generated native Workflow ABI v33
carries the same immutable table and generic ordered selector metadata,
including the optional suffix path after a dynamic result index.
Field declaration order and canonical type spelling participate in artifact
identity.

At a host boundary, a named struct is represented as JSON text whose root is an
object. Validation is exact: every declared field must be present, no
undeclared field is accepted, and each value must recursively satisfy its
declared type. A nullable type `T?` accepts either JSON `null` or a value that
satisfies `T`; this rule applies recursively to nullable scalar, array, and
named-schema fields. Arrays of named schemas require one JSON array at every declared
depth and apply the same exact object contract to each leaf. VM and native
Activity arguments, Activity results, and workflow inputs use the same
validator. Missing fields, additional fields, incorrect nested values,
incorrect array elements, unknown schema references, and cyclic schema graphs
fail before the value is published as a valid Workflow result.

When a declared field or workflow input names a VJ type alias, the compiler
expands that alias in its defining module scope before traversing the schema
graph or resolving a member path. Generic alias bindings and nullable
identity are preserved during expansion. Unknown aliases and alias cycles
fail closed; an alias is not flattened into an unrelated host type.

The bounded schema-result member contract accepts a static member path rooted at
a local or imported helper call, including an explicitly instantiated generic
call, when the helper has a named VJ schema return type and the selected
terminal field is a scalar. The base call
is materialized as a Workflow result, and the member read is represented as a
typed result projection; it is not re-evaluated as a host-language expression.
Schema-driven arbitrary runtime expression families beyond this bounded
local/imported helper-call result contract remain outside the current contract.
An entry-body `let` or `let mut` may bind one of these accepted ordinary VJ
helper-call results for later Workflow data flow. The binding is source-ordered
and block-local: its initializer is lowered first through the existing
evaluator operation, and later Activity arguments or sinks reference the
current binding value. The executable mutable slice accepts scalar helper
results (`int`, `float`, `bool`, `string`, or `null`) and JSON-safe aggregate
helper results (`object`, arrays, and named aggregate/schema results). A mutable binding
may be reassigned only by a direct identifier assignment with `=` in the same
sequential entry scope; the new value replaces the binding's Workflow argument
representation for subsequent operations. A scalar mutable binding may also
use `+=`, `-=`, `*=`, `/=`, or `%=` with a workflow-compatible scalar operand;
the compiler lowers each form to the same typed binary evaluator used by
ordinary expressions, then replaces the binding with that operation result.
The operation remains source-ordered and limited to the same sequential entry
scope. Literal mutable bindings remain rejected. Aggregate values are
serialized through the existing VM/native JSON
result contract before they reach a sink; an aggregate whose graph is not
JSON-serializable is rejected. A mutable object/`any` binding may also accept
one direct static member assignment with `=` in the same sequential entry
 scope when the right-hand side is a JSON-safe scalar literal or aggregate.
It lowers to the internal `__vj.workflow.object.member.set` evaluator, returns
the updated aggregate as an operation result, and preserves source ordering
for later sinks. A mutable array/`any` binding may also accept one direct
static integer-index assignment with `=` in the same sequential entry scope
when the right-hand side is a JSON-safe scalar literal or aggregate. It lowers
to the internal `__vj.workflow.array.index.set` evaluator and returns the
updated array as an operation result. Scalar literals are `int`, `float`,
`bool`, `string`, and `null`; helper-call results and operation-result RHS
values remain rejected at workflow lowering. The same mutable array binding
accepts `+=`, `-=`, `*=`, `/=`, and `%=` for one direct non-negative integer
literal or declared `int` workflow-input index. Each form lowers to an index
getter, the typed binary evaluator, and the index setter, then rebinds the
updated array operation result. A dynamic index is resolved through the same
typed input argument contract as other workflow data flow; non-`int` selectors,
local evaluator indexes, and negative indexes are rejected before IR
publication. Static nested
member/index paths rooted at a mutable aggregate are also accepted for `=`
when every member is statically named and every index is a non-negative integer
literal; lowering selects the corresponding getter/setter for each segment and
propagates the updated aggregate back to the root. The final scalar member or
index also accepts `+=`, `-=`, `*=`, `/=`, and `%=` with a workflow-compatible
scalar operand; lowering inserts the final getter and typed binary evaluator
before the setter, then propagates the updated aggregate back to the root. The
right-hand side may be an `int`, `float`, `bool`, `string`, `null`, or JSON-safe
aggregate literal for `=`; helper-call and operation-result RHS values remain
rejected, and compound paths require the typed scalar evaluator contract.
For a direct mutable object/`any` binding, a single indexed write may also use
`object[key]` when `key` is a declared `string` workflow input. Both `=` and
`+=`, `-=`, `*=`, `/=`, and `%=` lower to the object member getter/setter
evaluators with the runtime string key; the VM and native LLVM paths consume
the same materialized input argument. Local evaluator keys, non-`string`
inputs, nested dynamic writes, and dynamic paths after another dynamic segment
remain rejected except for one `string` workflow-input key in a static nested
path such as `values[field].count`; that path may use `=` or the five compound
operators and propagates the updated aggregate through reverse static setters.
The same bounded nested form accepts one declared `int` workflow-input index,
such as `values[position].count`, and lowers it through the array index
getter/setter before applying the static suffix. Dynamic array indexes and
paths after another dynamic segment use the same ordered getter/setter form.
Dynamic paths use the same ordered typed selector contract as
projections: any semantically valid sequence of declared `string` keys and
`int` indexes is accepted, with static segments before, between, or after
dynamic selectors. There is no fixed selector-count or dynamic-path-depth
limit; invalid selector types and unresolved inputs are rejected before IR
publication.
Destructuring writes, scalar
array-index compound assignments outside a direct supported index, and
assignments crossing `parallel`, `join`, `race`, `timeout`, `try`/`catch`,
`forEach`, `map`, or other branch/handler scopes remain rejected until their
contracts are separately defined. Sequential `retry` and `once` member/index
mutation is the explicit exception described in the section above. Immutable
literal
bindings are valid; only literal mutable bindings remain rejected. The
existing VJ semantic analysis remains the source of the binding's type.
Implicit generic calls, unresolved dynamic member expressions, and outer
expression lifting beyond the explicitly specified evaluator forms are
rejected rather than flattened to `object`, reinterpreted by C++, or accepted
through host-only metadata. The dynamic-result extension uses the same generic
ordered selector sequence as dynamic input projections. Any semantically valid
sequence of declared integer indexes and string keys may be followed by static
paths and an optional suffix. When the selected terminal is `any` or a
JSON-safe aggregate, the value may flow directly to `output`, `publish`, or
`artifact` as canonical JSON; aggregate arithmetic remains rejected.
Map/reduce Activity results have a separate executable contract: `object`, `array`,
`struct`, and `any` results are serialized to canonical JSON by the VM/native
runtime and rejected when their concrete graph is not JSON-serializable. The
LL(*) parser, shared
AST marker, clone/compare, formatter spelling, Workflow IR argument identity,
source lowering, VM/native host resolution, and missing-resolver failure path
are implemented. Standalone VM execution now accepts repeated
`--input name=value` options after `--workflow`; the declared scalar type
(`int`, `float`, `bool`, or `string`) controls strict conversion, and missing,
duplicate, malformed, or incompatible values fail closed. Native object
execution still receives inputs from its embedding host callback rather than
from the CLI. Native vjls diagnostics for valid and nested-invalid input
declarations are covered by the real LSP corpus. Generic dynamic member/index
projections use the ordered selector contract above; arbitrary runtime object
expressions and durable aggregate snapshots remain outside this contract.

The implemented `output` slice has the following finite contract:
`output name from expression` is valid only in the workflow entry body and
lowers to one `OUTPUT` operation. The expression may be an integer, float,
boolean, string, null literal, a static JSON-safe object/array/tuple/typed-struct literal,
a reference to a declared workflow input, or a bounded evaluator-compatible
expression. The latter must resolve to an explicitly typed, non-Activity VJ
helper or to an already-owned typed evaluator result; it is lowered to an
`EVALUATE` operation followed by an `OPERATION_RESULT` sink argument.
The output name and typed argument remain metadata in Workflow IR. A static
JSON-safe object, array, tuple, or typed-struct literal is serialized
deterministically as the `JSON` argument kind and reaches VM/native sinks as
the same canonical bytes. Generic dynamic member/index projections are also
accepted when their selector descriptors and terminal JSON contract validate;
arbitrary runtime object expressions remain rejected.
VM/native execution resolves input references through the host input resolver
and calls the host output sink; an absent sink, unresolved input, malformed
host JSON, or unsupported value fails closed with the operation identity
preserved. The CLI sink prints `output name=value`.
Nested output statements, unresolved or effectful calls, incomplete generic or
dynamic-member sink helpers remain rejected; named imported helpers and explicitly
instantiated scalar generic
helpers with an explicit non-Activity return type are accepted for `int`,
`float`, `bool`, and `string`; explicit generic `object`, JSON-safe arrays, and
named-struct literals are also accepted through the bounded aggregate evaluator
path. A named-struct literal is serialized as canonical object JSON after
semantic field/type validation; dynamic field expressions, spreads, duplicate
fields, and non-JSON-safe values remain rejected.
`publish` and
`artifact` have the same bounded evaluator-result rule below.

The first `publish` slice is deliberately narrower than the inventory grammar:
`publish value as name` is valid only in the workflow entry body, where
`value` is an integer, float, boolean, string, null literal, a static
JSON-safe object/array/tuple/typed-struct literal, a declared workflow-input reference, or
the same bounded evaluator-compatible expression accepted by `output`. A
runtime expression emits its evaluator operations before one `PUBLISH`
operation whose argument is `OPERATION_RESULT`; the value is delivered through
a separate host publish sink. The CLI prints `publish name=value`.
Ordinary `publish()` Activity calls retain their normal Activity meaning;
dynamic expressions and unnamed publication remain rejected until a separate
data-flow contract defines their ownership and schema. Static JSON-safe
objects and typed struct literals use the same canonical serializer and
`JSON` argument kind as `output`, Activities, and `artifact`; host-resolved
object inputs and valid dynamic projections are validated as canonical JSON
before the publish sink receives them.

Map and reduce result bindings use the same `JSON` Workflow argument kind as
host object inputs. The result callback owns its bytes for the duration of
the callback, while the structured runtime copies and validates them before
retaining or passing them to a reducer. Native aggregate results are converted
through the native runtime serializer and expose the serialized character
data, not the wrapper object address. Cyclic objects, dynamic graphs that the
serializer cannot traverse, and durable aggregate snapshots remain rejected
or deferred.

The first `artifact` slice is deliberately narrower than the inventory
grammar: `artifact name from expression` is valid only in the workflow entry
body, where the value may be an integer, float, boolean, string, null literal,
a declared workflow-input reference, a static JSON-safe object/array/tuple/typed-struct literal, or the same
bounded evaluator-compatible expression accepted by `output`. A runtime
expression emits `EVALUATE` operations before one `ARTIFACT` operation whose
argument is `OPERATION_RESULT`; the operation is delivered through a separate
host artifact sink. The CLI representation is `artifact name=value`. Spreads,
duplicate keys, unresolved or Activity calls, incomplete generic or
dynamic-member helpers, arbitrary runtime objects,
nested artifact statements, and persistence remain rejected or deferred. The existing `VjWorkflowArtifact` compiler/registry objects
represent compiled workflow artifacts and are not the meaning of the
source-level statement.

## 5. Deferred platform grammar

The following families are in the capability inventory but are not part of the
initial accepted grammar:

```text
child / callWorkflow / startWorkflow
on event / signal / message
schedule / cron / at / every
lock / semaphore / priority / queue
approve / review / manual / escalate
assign / route / claim / delegate
version / migrate / replay / compatibility
authorize / secret / tenant / policy
label / emit / audit / onEnter / onExit
```

They require platform contracts first. Their names must not be reserved or
implemented as parser-only placeholders before their AST, semantic, IR, and
runtime owners are accepted.

## 6. AST contract

Every accepted workflow control node must retain:

- control kind and exact source span;
- ordered child scopes and stable child roles;
- normalized duration, retry, limit, and join policies;
- resolved activity/type/effect information;
- source-derived operation identity;
- explicit failure, cancellation, and result policies.

AST cloning and structural comparison are part of this contract: they must
preserve and compare workflow control kind, join mode, and retry attempt bound.

The implementation must use the standard VJ AST ownership. A second
workflow-only AST is not permitted.

## 7. Semantic rules

The semantic phase must reject:

- ordinary expressions used as activities without a workflow effect;
- unknown Activity Bindings and incompatible input/output schemas;
- non-boolean `when` conditions;
- invalid `join n of m` values;
- empty `parallel`, `race`, or `join` scopes;
- unbounded durable fan-out;
- retrying non-idempotent external effects without an explicit policy;
- illegal suspension or cancellation nesting;
- compensation outside an owning effect scope;
- conflicting or inconsistent indentation;
- unsupported control combinations.

No failed semantic case may fall back to a legacy `workflow.*` helper call or
to an approximate IR graph.

## 8. IR mapping contract

Each workflow AST node lowers to exactly one versioned Workflow IR operation,
with explicit child blocks and roles. The mapping must preserve:

```text
source span
source-derived identity
control kind
ordered child scopes
activity binding identity
normalized policies
failure/cancellation/result behavior
```

VM and native execution must consume the same IR and produce equivalent task,
failure, cancellation, suspension, retry, and recovery behavior.

## 9. Negative grammar fixtures

The implementation must include negative fixtures for at least:

```vj
parallel:                 // missing body

parallel:
  prepare
    publish               // inconsistent indentation

join 4 of 2:
    branchA

retry max 3:
    nonIdempotentEffect    // semantic rejection without policy

choose:
    when decisionCount():
        branch              // non-boolean condition
```

Negative fixtures must assert the diagnostic category and source span, not
only that parsing failed.

## 10. Completion gate

The formal grammar is implementation-complete only when:

1. G0-G2 productions have parser and negative-fixture coverage.
2. Standard VJ AST nodes carry all required semantic fields.
3. Activity declarations and references resolve through typed bindings.
4. Every accepted control lowers to the single versioned Workflow IR.
5. VM and native execution have parity evidence.
6. Legacy C++ helper-call recognizers and fixtures are removed.
7. LSP, formatter, Canvas, examples, and documentation use this grammar.
8. Linux and macOS verification pass; Windows remains outside the standard
   acceptance platform.

Until these conditions hold, this document remains a proposed contract and
must not be used to claim that the full VJ Workflow language is complete.

### Static nested mutable-member assignment

The native workflow grammar accepts a bounded static nested-member assignment
in the sequential entry scope when the root binding is mutable:

```vj
envelope.payload.value = {value: 7};
```

The target must be an identifier followed by one or more statically named
members. Lowering reads the path from the root, applies the final setter, then
propagates the updated aggregate back through the enclosing members. Dynamic
member names, indexed paths, destructuring, and structured-scope mutation are
separate grammar-contract slices. The current slice requires a JSON-safe RHS
accepted by the existing mutable aggregate assignment contract.

### Sequential structured-scope aggregate mutation

The native workflow grammar also permits member and index mutation of an
already-declared mutable aggregate inside the body of `retry` and `once`.
These controls are sequential containers: a successful body completion exports
the body's latest operation-result binding to the following operation in the
enclosing scope. A retry attempt is replayed from its attempt baseline, so a
failed attempt does not accumulate a mutation into the next attempt.

Mutation remains rejected inside `parallel`, `join`, `race`, `timeout`,
`try`/`catch`, `forEach`, `map`, and other branch or handler scopes until each
control has an explicit merge and replay contract. This prevents concurrent or
alternative child results from becoming an implicit shared write.

### Shallow object destructuring

The native workflow grammar accepts a shallow struct-pattern declaration in the
sequential entry scope when the initializer is a workflow-compatible object or
object-producing evaluator:

```vj
let {count, label} = makeObject();
```

Each shorthand or identifier field lowers to an object-member getter and binds
the real tagged VM/native result to the declared local. Sequence patterns,
patterns deeper than the bounded nested contract, named/field-bearing struct
rest bindings, typed/refutable patterns, and destructuring inside a structured
child scope remain rejected before Workflow IR publication. The separate
sequence rest-only form is defined below.

### Shallow array and tuple destructuring

The native workflow grammar also accepts a shallow array or tuple pattern in the
sequential entry scope when the initializer is a workflow-compatible array or
array-producing evaluator:

```vj
let [first, second] = makeValues();
let (left, right) = makeValues();
```

Each leaf element must be an identifier. The bounded nested contract permits
one nested array, tuple, or untyped struct pattern below the entry pattern;
each path segment lowers to the canonical getter for its static index or field
name and binds the real tagged VM/native value category at the leaf. Patterns
deeper than that one nested level and typed/refutable patterns remain rejected
before Workflow IR publication. A sequence rest-only pattern such as
`let [...rest] = values();` is accepted in the sequential entry scope and
binds the complete source array when the fixed prefix is empty. Prefix-plus-rest
patterns with identifier-only fixed prefixes are also accepted at the root and
bind the suffix through the native workflow array-slice operation. Nested/rest
combinations and destructuring inside a structured child scope remain rejected;
named struct rest is not part of the current grammar surface.
