# VJ IR Type Context Ownership Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Status:** Design proposal; no broad type ownership migration is implemented.
**Scope:** Ownership, interning, and lifetime of `IRType` values produced and
consumed by IR builders, modules, and compiler workers.

## Observed root problem

`IRValue::type`, function signatures, and derived types are raw `IRType*`
borrows. Ownership is currently split between `IRModule::types`, builder
primitive caches, metadata caches, and direct `ir_type_create_*` allocations.
`ir_builder_get_expr_type` has no ownership contract in its public declaration
and can return either a cached module-owned type or a fresh allocation.

The `dynamic_callable_result_type` regression demonstrated the ambiguity: its
typed-call branch returns the builder's canonical `IR_TYPE_F64`, but the test
freed the result as though every call returned a caller-owned allocation. Module
teardown later traversed that dead pointer while classifying derived type
storage. Removing that invalid release made the focused IR builder suite pass
35/35. This is evidence of a caller/API ownership mismatch; it is not proof
that all type lifetime paths are sound. The destructor now keeps the module's
type table allocated until values that borrow `IRType*` have been destroyed,
which is a separate dependency-order invariant.

## Design constraints

1. A type pointer must have one explicit owner and a lifetime that dominates
   every IR value, function signature, instruction, and compiler snapshot that
   refers to it.
2. Type queries used by lowering must be borrowed lookups with no per-query
   allocation or caller-dependent release behavior.
3. Derived types must retain their component types through the same context;
   destroying one module must not invalidate another module's types.
4. Parallel compilation must isolate mutable type construction. Published type
   graphs are immutable and safe to read concurrently.
5. Structural identity and type equality must not depend on pointer lifetime
   across independent compiler contexts or serialized artifacts.

## Repository ownership audit (2026-09-25)

The first owner candidate is **per `IRModule`**, not a process-global or
module-graph-global context:

- `ir_module_retain` / `ir_module_destroy` callers show the production retained
  edge is `BCModule -> IRModule` (`src/codegen/bytecode_ir_retention.cpp`). The
  bytecode module retains the whole IR module for lazy body materialization;
  there is no discovered IR-module-to-IR-module retain edge.
- IR lowering makes module-local IR type tables and module-local metadata type
  caches. Imports are represented through semantic/module metadata; the source
  inventory has not yet proved that raw `IRType*` objects are intentionally
  shared between independently owned IR modules. Treat any such pointer found
  in the remaining field-assignment audit as a defect to remove or an explicit
  context-sharing requirement, not as a reason to default to a global arena.
- An `IRTypeContext` can therefore be owned by or retained from `IRModule`, so
  it naturally survives while a bytecode module retains its IR. Type IDs and
  serialized descriptors remain module/image-local; cross-module interfaces
  are structurally imported into the consumer context.
- This does **not** make every byte inside `IRType` context-owned. `IRType`
  currently also holds borrowed semantic `Type*` and AST declaration pointers;
  `IRModule` itself holds a borrowed AST program pointer. Those metadata edges
  need their own retention/serialization boundary before retained IR is
  permitted to outlive the corresponding semantic/AST owner.
- Public `ir_type_create_*` APIs currently create detached heap objects with no
  explicit context. The migration must either replace those with context-taking
  constructors or isolate them as a standalone-owned API with an explicit
  destructor. Today module destruction discovers and frees types transitively
  through module objects, so attaching a detached type implicitly transfers
  ownership without saying so in the API. Two modules sharing such a pointer
  would therefore risk double-free; the source audit has not found an intended
  shared-type path. Silently adopting detached pointers into a module arena is
  not valid because current callers and tests construct them independently.
- The optimizer contexts already provide the owner handle needed for a
  module-scoped design: `MonomorphContext` and `LambdaOptContext` both carry
  `IRModule*`. Their type creation can route through that module's context;
  passes do not need a process-global type registry.
- A concrete ownership violation exists in `monomorph_type_to_ir`: struct
  lowering assigns `field_names[i] = (char*)field->name`, while IR module
  destruction frees every struct `field_names[i]`. The semantic type owns that
  string, so the IR module can free memory it does not own. Context-owned string
  copying removes this alias. `test_type_to_ir_struct_copies_semantic_field_name`
  now builds a module function whose return type contains this struct; fixture
  teardown destroys IR before the semantic arena, and `test-monomorph` passes
  18/18. The explicit test-runner registration is part of the evidence; an
  unregistered regression would not count. A separate failure-path leak remains
  possible when recursive type conversion creates child IR types and a later
  field conversion fails before the parent type is attached to the module. A
  module-owned context makes those partial nodes reclaimable with the failed
  compilation unit; the current arena API has no per-transaction rewind, so
  immediate rollback must not be claimed without a separate design.
- Type nodes also keep borrowed `semantic_type`, `metadata_declaration`, and
  `metadata_owner_declaration` pointers. A type arena does not make these safe.
  The compiler must either retain their source owner for as long as retained IR
  can use them or lower the required information into owned immutable metadata
  before releasing source state.

### Additional source inventory (2026-09-25)

- `ir_module_destroy` currently walks functions, blocks, instructions, values,
  globals, and the explicit metadata list into an `unordered_set<IRType*>`,
  then individually frees type payload arrays, field-name strings, names, and
  nodes. Ownership is therefore reconstructed from the IR graph at teardown;
  a type unreachable from every enumerated edge leaks, while a stale or
  foreign pointer encountered during traversal can make teardown invalid.
- A repository-wide search finds 675 `ir_type_create_*` symbol occurrences
  across implementation, headers, and tests (including declarations and
  interop wrappers, not 675 distinct allocation sites). The implementation
  distribution is 270 in `ir_builder.cpp`, 21 in `ir.cpp`, 11 in
  `monomorph.cpp`, 29 in `lambda_opt.cpp`, 10 in IR interop, and 5 in
  `string_accumulation_lowering.hpp`. This is not safely solved by changing
  only the builder's AST-to-type converter; it requires migrating all creation
  owners and detached test/API construction explicitly.
- Some type allocations are hidden behind value factories rather than visible
  at call sites: `ir_value_create_const_int`, `ir_value_create_const_float`,
  `ir_value_create_const_string_n`, and `ir_value_create_const_ptr` each call
  `ir_type_create_primitive` internally. They have no module/context argument,
  so a context migration must change this API boundary too; otherwise literal
  lowering would keep allocating detached primitive nodes and silently retain
  mixed ownership. These literal factories currently guarantee a fresh
  primitive type per value, which is also a measurable candidate for
  primitive uniquing after ownership and immutability are established.
- There are also four direct heap constructions of `IRType` in `ir_builder.cpp`
  that bypass every `ir_type_create_*` factory: enum struct-payload lowering,
  generic specialization cloning, semantic struct conversion, and applied
  source-type cloning. Two clone paths copy the entire `IRType` record with
  `*specialized = *ir_type` / `*applied = *base`, then replace only the name.
  This aliases the original struct field arrays and metadata pointers; if both
  nodes reach module teardown, the current per-node destructor can double-free
  shared payloads, while overwriting the copied name can leak the original
  name. The context migration must replace these shallow clones with explicit
  type construction plus declaration metadata projection, not merely route the
  raw `calloc` through an arena. Stack-constructed `IRType` values in the Wasm
  test are isolated view fixtures and must remain unattached to modules.
- IR type identity is currently mutable after allocation. Builder code writes
  `semantic_type`, reflection kind/visibility, and AST declaration metadata
  onto existing nodes. Consequently, immediately uniquing whole `IRType`
  records by shape is unsound: two identical shapes may carry different
  declaration identity, visibility, or semantic metadata. The owner migration
  must first make published structural shape immutable and move declaration-
  specific metadata to a separate module-owned table. Only then may pure
  structural types be interned. Named nominal struct types must preserve
  declaration identity and cannot be merged merely because their fields match.
- The borrowed source metadata has a narrower consumer window than the current
  ownership graph suggests. `bytecode_emitter.cpp` reads semantic `Type*` and
  AST declaration/program pointers while building bytecode metadata and
  choosing initial lazy-body eligibility. `bc_materialize_function_body`
  instead calls `emitter_init` and `emit_function_at_index`; it does not call
  `metadata_emit_module`. Thus runtime lazy body materialization consumes the
  retained IR body, not the original semantic type graph or AST. This is a
  useful boundary for copying a compact metadata projection before source
  teardown; retaining the entire AST/semantic arenas for the runtime lifetime
  would preserve correctness but impose unnecessary memory retention. The
  exact projection still needs a field-by-field inventory because metadata
  emission currently derives generic constraints, parent types, docs, and
  reflection exports from those source objects.

### Source-data projection inventory

The encoder audit gives the following minimum snapshot contract. These are
semantic records, not raw AST/`Type*` copies; all references between records
must use module-local stable IDs:

| Current borrowed source edge | Data read during bytecode emission | Owned projection required |
| --- | --- | --- |
| `IRType::semantic_type` | semantic kind, type ID, map key/value arguments, interface bases/fields/methods, generic constraints/defaults, applied generic arguments | Type identity/kind, ordered edges, generic parameter names and type IDs, applied argument IDs |
| `IRType::metadata_declaration` | struct field visibility/readonly/default literals/docs; enum variant names and payload AST type IDs; source type identity | Struct/enum/interface declaration record, ordered field/variant records, default literal value, flags and source span |
| `IRType::metadata_owner_declaration` | declaration source span and documentation | Owned source span and normalized documentation string |
| `IRFunction::metadata_declaration` | generic-source classification, source-level managed aggregate boundary, declaration span/docs | Generic flag, managed-boundary flag, function source span and docs |
| `IRModule::metadata_declaration` | module comments/docs and whether functions are source-owned for initial lazy-body selection | Module docs plus per-function source-owned/lazy eligibility facts; no ASTProgram pointer |

The standard/full bytecode metadata profile determines which optional
documentation and source-location fields are emitted, but must not determine
whether IR retains AST memory. Build the owned projection while the AST and
semantic context are valid, then make `metadata_emit_module` serialize that
projection. The retained IR used for lazy body compilation should contain no
AST or semantic owner pointers. This makes the release boundary explicit and
keeps lazy body materialization independent of frontend lifetime.

The projection is also where to resolve an existing semantic-ID dependency:
`metadata_semantic_type_id` currently searches `IRModule::types` by borrowed
semantic pointer identity, then falls back to kind/name/shape matching and, for
generic interface parents, a canonical declaration descriptor. This fallback
is existing behavior and may be semantically required. The snapshot builder
must make that resolution explicit once, preserve the canonical-interface
rule, assign stable module-local type IDs, and record graph edges. It should
distinguish a schema-defined absent/unknown edge (which may legitimately encode
as zero) from a failed resolution of a required nominal edge. Required misses
must report the source descriptor rather than silently becoming zero; raw
pointer equality across compilation units is never the serialized identity.

## Design decision: separate ownership from interning

The original proposal bundled ownership and interning too early. The migration
will treat them as two ordered changes:

1. **Ownership foundation:** an `IRTypeContext` owned by the module provides a
   monotonic allocator, a context identity, and all auxiliary payload storage.
   Every compiler-created type is constructed through that context; every
   `IRType*` reachable from a module must have the same context identity. The
   context does not infer ownership by scanning IR edges. This step must work
   before any type uniquing is enabled.
2. **Immutability and metadata boundary:** type shape is finalized at
   construction. Metadata projection is stored separately, keyed by a stable
   type/declaration identity and owned by the module. Its required data is
   derived before source teardown; lazy body materialization need not retain
   source objects, as shown by the current call path. If a supported later
   operation re-emits metadata from IR, it must read the owned projection,
   rather than relying on an AST/semantic pointer whose lifetime happened to
   extend through the first emission.
3. **Measured interning:** after the first two steps, intern only immutable
   structural types (primitives, pointers, arrays, and function signatures
   whose complete key includes variadic/calling-convention attributes).
   Nominal structs remain declaration-identified. Add interning only where
   allocation/cardinality measurements show material cost; LLVM, rustc, Go,
   and Zig demonstrate useful context/index mechanisms, not a requirement to
   merge every type shape.

This ordering avoids introducing a hash key over mutable or borrowed state.
It also gives a clean experiment boundary: compare type allocations, compiler
CPU, and memory for the same real source corpus after ownership migration, then
measure any further interning separately. Neither arena adoption nor an
interner is presumed to improve end-to-end `vj run` until ordinary-path
benchmarks demonstrate it.

Go's compiler is a useful boundary comparison rather than a template: its
compiler has an explicit internal type representation and a separately
serialized Unified IR/export-data graph for package boundaries, with lazy
decoding support. Zig's current compiler uses `InternPool.Index` references in
compilation state, while V8 scopes handles to an isolate/local handle scope so
references cannot be mistaken for independent ownership. These reinforce the
need for context identity and explicit serialization boundaries; VJ should
adapt the invariant, not transplant a foreign implementation wholesale. See
the official [Go compiler architecture](https://github.com/golang/go/blob/master/src/cmd/compile/README.md),
[Go internal compiler types](https://github.com/golang/go/blob/master/src/cmd/compile/internal/types/type.go),
[Zig AIR](https://github.com/ziglang/zig/blob/master/src/Air.zig), and
[V8 handle scopes](https://github.com/v8/v8/blob/main/src/handles/handles.h).

This narrows the proposal: start with one context per IR module and a strict
context identity check. Promote to shared immutable contexts only if the
remaining raw-pointer assignment audit demonstrates a real cross-module
sharing requirement.

## Proposed model

Introduce a module-owned `IRTypeContext` as the sole owner of IR type nodes and
their auxiliary arrays/strings, using a monotonic arena for allocations. The
first migration does not intern types. After type shape is immutable and
declaration metadata is externalized, measured pure shapes may be interned as
the separate third step above. An `IRModule` owns one context; values,
functions, instructions, and optimization results borrow types from it. Passes
that currently receive only an `IRFunction*` obtain the context through the
function's owning module.

Keep **allocation ownership** separate from **IR metadata registration**:
`IRModule::types` currently feeds runtime/reflection metadata IDs, but its
contents are incomplete as an allocation inventory. Context allocation must
own every constructed type, including transient types not emitted as metadata;
the module's explicit metadata-type list continues to contain only descriptors
required by its serialized/runtime contract. Module destruction releases the
context wholesale and must stop discovering ownership by walking values and
freeing whatever `IRType*` they reach. The builder's primitive and metadata
caches become lookup tables into the context, not additional owners. Public
query APIs return borrowed types and never transfer ownership.

Replace compiler-internal detached `ir_type_create_*` calls with
context-taking constructors, and change the literal/value factories that
currently allocate hidden primitive types to take the same context. An
unattached test or tool type must be created in an explicit standalone context
with an explicit destructor; there is no implicit adoption when an IR value
later points to it. A debug owner identity on each `IRType` makes cross-context
attachment fail at the first invalid edge. `ir_function_create`, instruction
insertion, globals, and value registration validate the same-context invariant
at their attachment boundaries. Compiler code must not retain a legacy
context-free constructor as a second ownership route.

The module remains the lifetime root: `BCModule -> IRModule -> IRTypeContext`.
The context is not independently reference-counted unless a real product owner
outside `IRModule` appears. Module teardown first releases IR values and
instructions that borrow type pointers, then destroys the type context once;
it does not walk the graph to discover type owners. `IRModule::types` remains
the ordered serialized/reflection registration list, not the context's
allocation list. Types absent from this list are still context-owned. Context
allocation is the recovery boundary for partial type construction: failed
compilation destroys the owning module/context and reclaims every partial node,
while a future nonfatal partial rollback must use an explicit context
checkpoint design rather than freeing detached subgraphs by hand.

Compilation workers receive an immutable type-context image or a worker-local
context populated from the immutable module snapshot. They never receive
builder-owned mutable caches. Cross-module linking imports types by structural
descriptor into the consumer module's context; it does not share raw pointers
between unrelated contexts. Runtime artifacts serialize stable type descriptors
and recreate context-local pointers during validated restore.

## Cross-language evidence

- LLVM assigns every in-memory IR entity, including `Type`, to an
  `LLVMContext`; types are uniqued within that context, and unrelated contexts
  are isolated for concurrent compilation. Adapt the ownership boundary and
  interning rule, not LLVM's full IR object model. See the [LLVM Programmer's
  Manual](https://www.llvm.org/docs/ProgrammersManual.html).
- Swift's type-checker uses a short-lived constraint-system arena for
  inference-specific types while permanent types belong to the AST context.
  This supports making temporary compiler types visibly shorter-lived than
  published IR types. See [Swift Type Checker: Arena Memory
  Management](https://github.com/swiftlang/swift/blob/main/docs/TypeChecker.md).
- rustc represents `Ty<'tcx>` as an interned value tied to `TyCtxt<'tcx>`;
  the context owns arenas and interners, while context lifetimes prevent a type
  from silently outliving its owner. Decode paths receive the active interner
  and re-intern structural type data. This validates both the owner-bound type
  handle and artifact re-interning parts of the proposal. See the official
  [rustc `Ty`](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/ty/struct.Ty.html),
  [`TyCtxt`](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/ty/struct.TyCtxt.html),
  and [interner decoder](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/ty/trait.InternerDecoder.html)
  documentation.

## Migration and acceptance

1. Inventory every `ir_type_create_*` allocation, `IRModule::types` insertion,
   builder cache, cross-module type pointer, and public release site. Classify
   each as context-owned, borrowed, or explicitly standalone-owned.
2. Add an owner/context identity to IR type construction and make builders
   request canonical types from it. Reject cross-context raw-pointer insertion
   in debug validation.
3. Convert module/value/function APIs to borrowed type references and remove
   caller frees of context-owned values. Keep standalone constructors isolated.
4. Add positive and negative lifetime tests: context outlives modules, module
   teardown does not invalidate another module, nested types survive value
   teardown, failed construction publishes no incomplete root and all partial
   nodes are reclaimed with its context, and parallel contexts do not share
   mutable state.
5. Run IR, parser-to-IR, VM/native parity, sanitizer, and real `vj run` suites.
   Measure compiler allocation count and startup CPU before and after; do not
   claim a speedup unless the ordinary product path improves without changing
   semantics or artifact selection.

This proposal does not authorize retaining the current mixed ownership scheme
by adding more release flags or pointer registries. The context lifetime is the
root owner; modules and compiler products retain that owner explicitly.
