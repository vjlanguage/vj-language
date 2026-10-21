# Checked callable entry metadata

Status: implementation contract, 2026-10-18. Complete portable template bodies
remain open. The preceding checked-call checkpoint is sealed in
`docs/plan/evidence/checked-call-instantiation-20261018T055122Z/`.

## Owning defect and design

The current lowerer still accepts `ASTFuncDecl`, reads its checked formal array,
execution flags and body pointer, and constructs temporary function/return ASTs
for closures. A sealed typed body therefore cannot independently describe a
callable entry. This is a source dependency at the template body boundary.

Publish named function entry metadata during semantic completion: exact owner,
ordered owned formals, async/variadic/activity flags and authenticated root
statement. Sealing assigns the root's statement index and copies the metadata.
The owner and root pointers remain source-generation provenance; lowering uses
the checked formals, flags and root index only. Reject missing metadata, wrong
owners, absent roots and duplicate/missing formal identities explicitly.

Named functions and expression/block closures enter one callable lowerer using
checked formals/captures and an indexed expression or statement root. Retire the
AST function/lambda lowering entry signatures, synthetic function declarations,
synthetic return nodes and their bypass flags. Expression closures produce their
normal checked return directly, preserving result copying and completion types.
Existing unsealed expression-only test APIs do not acquire a second callable path.

This follows explicit typed locals and indexed control-flow ownership in
[Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html). Preserving AST
entry recovery or adding an analyzer-shaped restored-body adapter would retain
the wrong authority. This does not claim MIR parity or portable body transport.

## Invariants, lifetime and failure

- Semantic publication completes before entry metadata becomes executable.
  The named entry belongs to exactly the same function owner as its body summary.
  Its root must belong to the sealed statement table with no enclosing statement.
- Formal order and aliases are copied, never borrowed from AST arrays. Binding
  and type identities retain their existing checked-generation lifetime.
- Lambda formals, captures, signature and root come from their already sealed
  expression structure, not a synthetic declaration. A function entry cannot be
  manufactured from an arbitrary statement index supplied by the caller.
- Deferred jobs retain the source generation and immutable typed body as before.
  No new shared mutable cache, runtime value model, GC/root owner, scheduler,
  host-effect, cancellation, shutdown or tier boundary is introduced.
- Missing/mismatched records fail before body publication. Allocation failures
  use existing compilation failure handling; no partial body becomes executable.
  Complete new allocation-failure qualification remains a separate acceptance.
- Artifact wire layout is unchanged. Full portable declaration/parameter/type
  references and a complete checked-body codec remain required for B2 closure.

## Migration and acceptance

1. Add semantic entry publication and typed-body validation before switching the
   two production lowering callers. Delete the synthetic AST path.
2. Seal all named/lambda bodies, then destroy AST formal-array contents, body and
   execution flag fields. Original and poisoned generations must execute identical
   results, including generic forwarding, captured expression/block closures,
   global closures and async functions. Do not poison provenance identity itself.
3. Reject unpublished entries, foreign owners, roots outside the body, non-root
   statements and missing/duplicate formals. Keep a passing original control.
4. Run guarded Fast/Safe product/database checks and ordinary generic, package,
   signature, numeric, source/program/AOT and representative service regressions.
   Retain the six current portable-template failures as required failures.

Backend/automation benefit: checked callable entries can travel with future
template bodies. Agent benefit: one explicit root/formal authority and failure
boundary. Placement: compiler checked-body core. Complexity: one small owned
formal vector per named body, offset by removing synthetic AST construction.
Expected performance improvement, final-condition closure and Node ratios are
unknown. No Node comparison may run before full replacement correctness.

## Async qualification root cause

The new positive async case exposed a pre-existing product failure, reproduced
with the preceding sealed binary: a program with no HTTP effects still constructs
the common async coordinator, whose constructor unconditionally binds HTTP
protocol values. Both old/current CLI controls fail with missing HTTP nominal
anchors. Sync controls and poisoned declaration execution pass before this point.

Bind HTTP values only when the admitted program declares the authenticated
`HttpServe` host signature. Use that exact existing capability, not source names,
a runtime selector or an invented fallback. Programs declaring HTTP retain the
same constructor-time full protocol validation. Programs without it retain the
same scheduler/pump, native wake registration, source-task root, cancellation,
failure and shutdown ownership, without an HTTP nominal dependency. The HTTP
effect already rejects a missing host signature before touching protocol values.
No listener or user effect occurs during capability binding. A binding failure
still fails admission/startup for HTTP programs without publishing a transport.

This is a second scoped owning defect, in runtime host-capability materialization.
Validate a bare async entry returning42, nested awaited completion, original and
poisoned callable metadata, and all representative HTTP/service/cancellation lanes.
It does not close full lifecycle or portable-template acceptance.
