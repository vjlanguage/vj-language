# Semantic Checker Architecture Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Eager whole-graph checking is selected; declaration, value-name, type-name, alias, finite-layout, named-function signature, and an initial body-checking subset are implemented; complete expression/control-flow validation and execution remain open
Scope: Declaration collection, name binding, static checking, and checked-program output

## Decision

The semantic checker is a compilation-session phase after the complete reachable
module graph has parsed and resolved, and before any user code executes. It has
three ordered passes:

1. **Collect declarations.** Allocate stable, session-local identities for
   module declarations and establish module exports and imports. Diagnose
   duplicate declarations and invalid import bindings before checking bodies.
2. **Resolve signatures and type declarations.** Resolve declared type paths,
   function signatures, generic parameters, aliases, struct fields, and enum
   payloads against the complete declaration environment. Reject alias cycles,
   lower transparent aliases, and reject nominal declarations with infinite
   inline size. Every type syntax root is lowered into the session type arena.
   The module-analysis entry point composes value-name and type-declaration
   checks atomically; it is not yet a full-program validity boundary.
3. **Check every body.** Check every function, initializer, and top-level
   statement in every module reachable through static imports, including
   functions that are never called. Resolve each identifier to a symbol and
   check each expression and statement under the selected type and control-flow
   rules. No body is accepted as opaque or deferred for later validation.

Only a successful result may be passed to code generation or execution. The
checker does not perform I/O, run initializers, generate machine code, or mutate
runtime state. Diagnostics from a failed check are deterministic and prevent
publication of a checked program.

## Checked-program boundary

The source AST remains an immutable, syntax-only representation. Semantic facts
belong to a separate checked representation: module and declaration identities,
resolved import targets, lexical bindings, expression types, and validated
control-flow facts. Backend code consumes this checked representation rather
than repeating name lookup or inferring types from syntax.

IDs are scoped to one compilation session and are not stable artifact identities.
Source spans in diagnostics and the checked representation refer to the owning
module source. A checked program cannot outlive the source owners it references.
The first implementation should favor direct, compact tables over a general
query engine; incremental queries, parallel checking, serialized interfaces,
and cross-process caches are not required for correctness and remain unselected.

## Scope and name rules

- All statically imported modules in the entry module's graph are checked,
  regardless of whether their declarations are used.
- Unimported files and runtime-computed dynamic imports are outside this
  compilation graph and are not checked by this invocation.
- Module-level declaration collection precedes body checking, so functions
  and types can refer to declarations independent of source-file order.
- Local binding visibility, shadowing, initialization order, export visibility,
  and re-export behavior must be stated in the language contract before the
  checker treats them as accepted rules. The checker must reject ambiguity
  rather than choose whichever hash-map insertion happens to win.
- Each import binding must resolve to an exported declaration of the target
  module. Package path resolution and package export checks remain the earlier
  module-resolver phase's responsibility.

## Value-name scope rules

The first body name-resolution pass uses these explicit rules:

- Module declarations and imports are visible throughout their module,
  independent of source order. Module initializers are still executed in a
  separately specified order.
- Function parameters are visible in the function body. The function's outer
  body block shares the parameter scope; nested blocks create child scopes.
- A local declaration becomes visible after its initializer and remains visible
  to the end of its innermost block. Its initializer resolves in the enclosing
  scope, so it cannot accidentally refer to itself.
- A duplicate name in one scope is an error. A declaration in a nested scope may
  shadow an outer declaration. Local bindings take precedence over module names
  and prelude names.
- A `for` statement owns a scope spanning its initializer, condition, update,
  and body. A `for each` binding is visible only in its body. A catch binding is
  visible only in its catch body.
- Function and lambda bodies resolve free names through their lexical parent
  scopes. This records closure references; capture ownership and concurrency
  behavior remain separate runtime/type-system decisions.
- Parameter default expressions are resolved in their enclosing lexical scope,
  before the function's parameter scope exists. A default cannot refer to a
  sibling parameter; a nested function's defaults may see its enclosing locals.
- Built-ins are explicit entries in the prelude supplied to name resolution.
  No unresolved-name fallback is allowed. Modules and declarations may shadow
  prelude names.
- Prelude values have compilation-session binding identities. A callable entry
  must also provide a source-independent signature descriptor, lowered into the
  active type arena before body checking. A name-only entry cannot be used as a
  typed value. Monomorphic callables use ordinary function types; operations
  whose typing depends on argument types must use explicit compiler-known call
  forms, following Go's built-in distinction, instead of an inaccurate erased
  function type. Duplicate callable names are rejected during construction.

These choices use Go's specification as evidence for block nesting, declaration
visibility after initialization, module-wide declarations, and nested-block
shadowing, while using Rust's closure model as evidence that closures resolve
free names through their lexical environment. VJ deliberately rejects same-scope
shadowing to make accidental redeclarations diagnosable; it does not adopt Go's
short-variable redeclaration exception or Rust's ownership/capture rules.
Sources: [Go scope rules](https://go.dev/ref/spec#Declarations_and_scope),
[Rust scopes](https://doc.rust-lang.org/reference/names/scopes.html),
[Rust closure captures](https://doc.rust-lang.org/reference/expressions/closure-expr.html).

Imported namespace members follow the same identity-first rule. Go permits a
package name to qualify exported package-block identifiers; Rust resolves paths
through a module hierarchy and checks visibility at each access. VJ resolves a
default or namespace import to one canonical module identity, then records an
exported member's `DeclarationId` at the member source span. Call checking reads
the canonical declaration signature rather than performing a second textual
lookup. This supports exported named functions and explicitly typed module
values; using a module namespace as a value, re-exports, and ordinary object
fields still need explicit rules.
Sources: [Go qualified identifiers](https://go.dev/ref/spec#Qualified_identifiers),
[Rust visibility and privacy](https://doc.rust-lang.org/reference/visibility-and-privacy.html).

## Module values and initialization boundary

Every module-level value must declare its type explicitly. The checker collects
these types with function signatures before analyzing any initializer or body,
so references do not depend on file traversal order. Each initializer is checked
against its declared type, and exported module values use the same declaration
identity path as exported functions. The syntax tree preserves `const`,
immutable `let`, and mutable `var`/`mut` as separate declaration kinds.
Constants are restricted to explicitly typed scalar `bool`, `int`, `float`, and
`string` values initialized by literals, references to other constants, and
pure unary or binary expressions. Calls, mutable reads, allocation, templates,
and conditional expressions are rejected. The complete reachable constant
dependency graph is checked for cycles before body analysis succeeds. Constant
values are evaluated into session-owned semantic results: `int` is a fixed
signed 64-bit value with checked arithmetic, and `float` is IEEE-754 binary64;
integer overflow, non-finite floating-point results, and division by zero are
compile-time diagnostics. The fixed-width rule keeps the type architecture
independent, while checked evaluation follows Rust's const-context error
boundary. Go's arbitrary-precision constants were considered but are not the
selected VJ representation. Local constants use the same value evaluator and
may reference module constants or earlier local constants visible through
lexical name resolution; calls and reads of ordinary local variables fail
closed.
Sources: [Rust constant items](https://doc.rust-lang.org/reference/items/constant-items.html),
[Go constant expressions](https://go.dev/ref/spec#Constant_expressions), [Go
package initialization](https://go.dev/ref/spec#Package_initialization), and
[Rust constant evaluation](https://doc.rust-lang.org/nightly/reference/const_eval.html).

Other module initializers remain unsupported until VJ selects their execution
order, mutable global access, and side-effect semantics. The checker rejects
module values without initializers and executable top-level statements as
unsupported. The body-analysis result carries evaluated module-constant values,
but it is not yet the checked-program publication boundary. Before runtime
integration, choose and test an explicit initialization model. Go's
dependency-based ordering and cycle rejection are selected for constant
dependencies, while ordering of runtime initializers remains open.

## Diagnostics and error recovery

The checker should report independent errors across the reachable graph in
stable order (canonical module path, source offset, diagnostic code). Within a
body, an invalid-type sentinel may allow later independent checks to continue,
but it cannot make the program valid. A failed declaration environment is never
published as checked output. Resource-limit or internal failures abort the
check rather than being converted into source success.

## Named-function signature rules

- Every parameter of a named function declaration must have a source type
  annotation. The checker does not silently widen an omitted annotation to
  `Any`; closures and lambdas may receive contextual inference in a later
  expression-checking phase.
- An omitted named-function result annotation means `void`. A present result
  annotation is resolved and lowered before any body is checked.
- Signatures are keyed by `DeclarationId`, and each parameter/result refers to
  the compilation session's canonical `TypeId`. This supports forward calls
  and imported declarations without resolving names or expanding aliases again
  in each body.
- Asynchronous status remains an explicit signature property. Async calls are
  typed as `Task<T>`, and `await` is valid only inside an async function and
  unwraps that task's completion type. These static rules are implemented in
  the initial body checker; task execution, failure settlement, cancellation,
  and suspension-frame lowering follow the separate [async task execution
  decision](vj-async-task-execution-decision-2026-09-28.md) and are not yet
  implemented.

This uses the useful boundary shared by Go and Rust: named-function parameters
have declared types, while an omitted result type denotes no result (`void` in
VJ). Rust documents both rules directly; Go's signature grammar likewise gives
each parameter a type and permits an omitted result. VJ keeps its own function,
default-argument, generic, and async semantics.
Sources: [Rust function definitions](https://doc.rust-lang.org/book/ch03-03-how-functions-work.html),
[Rust function items](https://doc.rust-lang.org/reference/items/functions.html),
[Go function types](https://go.dev/ref/spec#Function_types).

## Initial body-checking rules

The first body-analysis component implements this explicit core:

- Conditions and logical operators require `bool`; VJ has no truthiness
  conversion.
- Integer and floating-point values are distinct. Arithmetic requires matching
  numeric types, and conversions must be explicit. `+` also accepts two
  strings. Comparisons return `bool` and require compatible operand types.
- Arrays have one element type. A non-empty literal infers it from the first
  element; an empty literal needs an expected array type. `null` needs an
  optional, `Any`, or `Object` expected type.
- `Any` is an explicit gradual boundary and can flow to or from a concrete
  type, but operators on `Any` remain unsupported until their runtime behavior
  is specified. It is not used for unresolved or unsupported types.
- Structural equality (`==`, `!=`) is defined for boolean, numeric, and string
  scalars, pointers, optionals/unions whose payloads are all comparable, and
  nominal structs/enums whose stored fields and payloads are all comparable.
  Dynamic arrays, functions, `Any`, and `Object` are not comparable. Identity
  operators (`===`, `!==`) are limited to pointers. This adopts Go's recursive
  comparability rule for structs while rejecting VJ's dynamic arrays, which
  are reference-backed rather than Go's fixed-length value arrays. Sources:
  [Go comparison operators](https://go.dev/ref/spec#Comparison_operators).
- A statically imported module namespace may select an exported named function
  or explicitly typed module value; resolution stores the target declaration
  identity and calls use the canonical signature. Namespace values, re-exports,
  object members, and optional member access remain unsupported until their own
  type rules exist.
- A non-void function must return a value of its declared result type on every
  path. Conditions, locals, direct non-generic calls, assignments to mutable
  locals, and these return paths are checked across uncalled function bodies.
  Control flow keeps normal fallthrough, function termination, `break`, and
  `continue` distinct; each loop consumes only its own break/continue exits and
  propagates return exits. Literal `while true` and conditionless `for` loops
  terminate flow only when no reachable break exits them.
- A typed local may be declared before assignment. Reads are rejected unless
  the binding is initialized on every path reaching the read. An immutable
  binding may receive one delayed assignment; mutable bindings may be
  reassigned. At a branch merge, definite initialization is the intersection
  of all branches that can continue, while possible initialization is their
  union so a delayed immutable assignment cannot be repeated on only some
  paths. Loop-body assignments are not definite because a loop may execute
  zero times, but they count as possible assignments; delayed initialization
  of an immutable binding inside a loop is rejected until loop iteration flow
  can prove single assignment. This adopts Rust's definite initialization and
  Swift's single-assignment constants while keeping VJ's
  distinct `let` and `var` spellings. Sources: [Rust uninitialized bindings](https://doc.rust-lang.org/error_codes/E0381.html),
  [Swift constants and variables](https://docs.swift.org/swift-book/documentation/the-swift-programming-language/guidedtour/).
- Unsupported constructs produce diagnostics, not successful placeholder
  types. Current unsupported areas include object member and struct access,
  contextual closures, generic calls, default/variadic calls, dynamic indexing
  and member operators, exceptional-flow initialization, and defer. Async and
  await expressions receive the selected static task checks, but no executor
  runs them yet.

The strict primitive boundary adapts Rust's distinct `bool` and numeric types
and Go's explicit conversions. The exact coercion and operator rules are VJ
decisions, not copied wholesale from either language. Sources: [Rust types](https://doc.rust-lang.org/reference/types.html),
[Go numeric types and conversions](https://go.dev/ref/spec#Numeric_types).

This body pass is a separate analysis API, not the checked-program boundary. It
checks explicitly typed module initializers and rejects top-level executable
statements because their initialization order is not selected. It implements
basic branch-sensitive local definite initialization; exception/defer flow,
full loop exit analysis, and many expression forms remain unsupported. An `Ok`
result means only that the currently implemented body rules passed; it is not
authorization to execute the graph.

The prelude contract currently supports monomorphic builtin, array, optional,
and nested function types. It does not yet describe nominal or generic types,
effects, overload sets, or argument-dependent built-ins, and the complete
standard-library/native builtin catalog is not yet connected. These signatures
therefore do not establish standard-library or product correctness.

## Evidence from mature compilers

- Go's compiler separates parsing, package type checking, and IR construction.
  Its `types2` checker owns package-checking state and records name uses,
  definitions, scopes, and inferred expression types. VJ adopts the phase
  boundary and explicit checked facts, not Go's type system or package rules.
  Sources: [Go compiler phases](https://go.dev/src/cmd/compile/README),
  [Go types2 organization](https://go.dev/src/cmd/compile/internal/types2/README),
  [types2 API and results](https://pkg.go.dev/cmd/compile/internal/types2).
- Swift parses a syntax AST without semantic types, transforms it through
  semantic analysis into a fully type-checked AST, then lowers that AST to SIL.
  VJ adopts the explicit validity barrier and syntax/semantic separation; its
  checked representation and lowering remain its own design. Source:
  [Swift compiler architecture](https://www.swift.org/documentation/swift-compiler/).
- Rust's compiler separates name resolution and HIR type checking into
  dedicated compiler components. This supports resolved identities as input
  to checking, but VJ does not copy Rust's ownership or trait semantics.
  Sources: [rustc name resolution](https://doc.rust-lang.org/stable/nightly-rustc/rustc_resolve/index.html),
  [rustc HIR type checking](https://doc.rust-lang.org/stable/nightly-rustc/rustc_hir_typeck/index.html).

The common useful mechanism is a strict boundary: parse syntax first, establish
declarations and bindings, validate all bodies, then lower. It avoids reparsing
imports and avoids requiring later compiler stages to reconstruct semantic
facts. It does not prove that the VJ checker will be fast; that requires phase
profiling on the representative application.

## Decisions still required

The user's selection fixes eager checking but does not define what constitutes
a type-correct VJ program. Before accepting programs beyond structural name
resolution, define and fixture-test:

- optional, union, function, generic, struct, and enum expression type rules;
- assignability for nominal/union types, numeric edge cases, and the complete
  conversion model;
- parameter passing and assignment to members/indexes;
- definite initialization and full loop/exception return-flow analysis;
- exception/throw/catch and defer control-flow rules, including async task
  failure interoperability;
- overload/member resolution and imported symbol visibility;
- generic constraints and the physical value/layout ABI. Alias transparency,
  recursive nominal declarations, and finite inline-layout rules are selected
  and implemented at the type-declaration phase.

Existing VJ implementations and source corpora are behavioral evidence for
these choices, not proof that their historical rules are correct. No permissive
`Any`/unknown fallback or success-with-diagnostics mode may stand in for an
unresolved rule.

## Migration and acceptance

1. Implemented: add graph-wide module scopes and declaration identities without
   mutating parser ASTs.
2. Implemented: resolve named imports only to exported declarations and emit
   deterministic duplicate-declaration, duplicate-import, and unresolved-export
   diagnostics. Default and namespace imports bind to their target module ID.
3. Implemented: resolve local, imported, module, and explicit prelude value names
   in every function, initializer, lambda, and top-level statement. This covers
   uncalled function bodies, template interpolation expressions, lexical
   shadowing, closure references, loop/catch scopes, and source-spanned
   unknown-name diagnostics.
4. Implemented: one module-analysis entry point collects declarations, resolves
  all value/type names, rejects transparent alias cycles, lowers acyclic generic
  aliases, validates finite inline layouts, collects canonical named-function
  and typed monomorphic prelude-call signatures, collects explicit module-value
  types, and runs an initial strict body pass for supported expressions, typed
  module initializers, locals, direct and exported namespace calls, conditions,
  and returns. Remaining: populate the actual prelude catalog, define module
  initialization semantics, and extend the pass to every source construct and
  close control-flow and type-system rules before publishing a checked program.
5. Produce a fully checked-program value only when every selected semantic pass
   succeeds. Connect no executor until the failure barrier has side-effect
   sentinel tests.
6. The selected contract is complete static checking: every function body,
   including unreachable and never-called functions, must pass name, type, and
   control-flow validation before any user initializer or entry-point code runs.
   Invalid code in a statically imported module must likewise reject the run.
7. Acceptance fixtures must put invalid types and control flow in both called
   and uncalled functions, an otherwise-unused statically imported module, and
   a top-level initializer. A runtime side-effect sentinel must prove that a
   failed check prevents all user execution. Then profile ordinary cold-source
   `vj run` and compare it against the paired Node workload. No speedup is
   claimed from architecture selection or unit tests.
