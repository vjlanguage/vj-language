# Native nominal type identity across module boundaries

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Observed failure

The ordinary VM path for `tests/debug/reproResponseDeclarationIdentity.vj`
reports the same type ID for a defining-module constructor, direct imported
construction, and a re-exported constructor. It reports a different ID for
an unrelated `Response` declaration in another module. The current native
executable reports one ID for all four objects and fails the final assertion.
This is a correctness failure. It blocks native parity and any performance
comparison that relies on response-type identity.

## Root cause

`IRType` already carries a defining module path, declaration offset, and
generic type arguments. The LLVM object constructor discards that origin and
passes `vj_user_exception_type_id(type.name)` to
`vj_rt_object_new_typed`. That ID is a process-wide hash of the display
name. Both independent declarations named `Response` therefore have the
same emitted value. The native runtime resolves the legacy hash by scanning
registered descriptors and taking the first matching name, which cannot
restore information lost during compilation. Native shape guards and other
typed object paths repeat the same name-hash conversion.

The VM's metadata registry uses a canonical nominal key containing type
kind, defining module path, declaration offset, name, and applied argument
types. It binds graph-local aliases to the canonical registered type. Native
code must use that same identity contract. Improving the hash function or
adding an import-specific exception would preserve the wrong model.

## Architecture decision

The portable compiler already serializes IR module types as one-based
graph-local IDs and computes a content-derived metadata graph identity.
`native_compile` produces and registers that metadata before calling the LLVM
backend, but destroys the metadata module before LLVM translation. It also
performs native closure lowering after metadata generation. Closure lowering
can change the IR whose identities are about to be embedded. Move all
type-affecting lowering before the shared graph is frozen, then keep the
validated graph and an immutable IR-type-to-local-ID index alive through
translation. `native_compile_modules` compiles imported modules as separate
object files. Each object must carry its own validated graph identity, and
the final executable must register the complete set of those graphs before
executing any constructor. The pair `(metadata graph identity, local type ID)` is an
executable operand, not a runtime type ID. The native backend emits the pair
for object construction, typed arrays, guards, variants, and
reflection-related type operands. The linked metadata registrar owns the
mapping from graph-local references to canonical process type IDs. It
registers the complete graph before typed allocations, validates alias
layouts, and publishes the mapping atomically. A native runtime resolver
accepts the pair and returns the canonical ID; missing, ambiguous, or
incompatible references fail before an object can be published.

The compiler must produce IR metadata and executable operands from one
frozen type graph. The bytecode emitter and LLVM backend consume the same
assigned references; neither may invent IDs from names. A generated LLVM
operand with no matching graph-local type ID is a compile error. The metadata
builder currently has a name fallback when matching noncanonical IR wrappers;
it must not use that fallback for a nominal type with a declaration origin.
Canonical runtime IDs remain process-local and are never embedded as build
artifacts.
Imported and re-exported references bind to the declaration owner's
canonical descriptor. Generic applications include their concrete argument
references in the graph and retain distinct identities when arguments
differ.

The runtime owns descriptor storage and alias resolution. Generated code
owns only immutable graph references. Objects own a resolved canonical ID;
they never retain pointers into compiler memory or temporary registration
buffers. Metadata publication and native object creation synchronize at the
registration boundary. The executable's metadata aggregator validates every
object module graph, rejects duplicate identities with unequal bytes, and
registers all graphs in deterministic dependency order. Resolution must be
safe when work runs on a worker
thread, and a failed registration cannot leave a partial alias map visible.
Metadata versioning invalidates old native products after operand encoding
changes. There is no fallback from an unresolved graph reference to a
name-based lookup.

## Migration and acceptance

1. Enumerate every native name-hash type operand and classify its type source.
   Preserve only genuinely name-defined runtime exception IDs where the
   language contract gives them name identity.
2. Retain each validated metadata graph through LLVM lowering and expose its
   graph-local IR type references to the backend for every object module.
   Perform closure and other type-affecting lowering before graph publication.
   Aggregate and register all graphs at final link. Remove the name-hash
   conversion for nominal objects, arrays, variants, and guards.
3. Resolve references through the linked metadata registry and fail closed on
   absent or conflicting graph data. Remove legacy first-name resolution from
   the canonical native object path.
4. Verify defining, direct import, re-export, independent same-name types,
   and generic applications in both VM and native execution. Include invalid
   metadata and registration-order cases.
5. Run the real HTTP contract after type parity is restored. Only then run
   equivalent ordinary-path VJ/Node startup and steady-state benchmarks,
   including metadata registration and type-resolution cost.

The current native fixture is failing. This design records the implementation
boundary; it makes no native parity or performance claim.

## Implementation checkpoint

`native_compile` now runs stackless classification, closure binding, and the
second classification before emitting its metadata graph. The subsequent
ReleaseFast build passed. A fresh native build of the nominal-identity
fixture also passed, but its executable still reported type ID 15 for all
four objects and exited with the distinct-declaration assertion failure.
This result confirms that ordering alone does not repair the name-based LLVM
operand. The next implementation boundary is the graph-reference operand and
runtime resolver described above.

A provisional `IR_STRUCT_NEW`-only graph-reference experiment changed the
fixture to `source=15 importedDirect=16 reexport=15 other=15` and failed the
same-declaration assertion. The ordinary fixture uses the folded single-entry
build, not the optional split-module mode. LLVM IR inspection showed that
imported constructors return native fixed structs. The caller then executes
`materialize_native_struct_handle`, which passes a display-name hash to
`vj_rt_object_new_typed_init_fields`. That aggregate boundary, plus other
name-hash type operands, must consume the same graph-local reference as
`IR_STRUCT_NEW`. The provisional constructor-only experiment was removed.

The optional split-module mode is a separate acceptance case. It compiles
imported modules as independent objects, while only executable output embeds
metadata today. Complete native parity requires a final-link graph closure
for that mode as well; it was not the cause of this fixture's observed failure.

A temporary compiler diagnostic on the ordinary folded executable confirmed
that all three aggregate return boundaries retain nominal origins. The two
values returned from `responseIdentitySource.vj` carried that source path and
declaration offset 7; the value from `responseIdentityOther.vj` carried its
different source path and the same offset. The compiler discards this
available distinction only when `materialize_native_struct_handle` converts
the fixed aggregate to a managed object using the display-name hash. The
diagnostic was removed after capture. This narrows the immediate repair to
using the existing metadata graph reference at every aggregate boxing and
ordinary object construction boundary; no source-language rule needs to
change.

## Relevant mature mechanisms

Swift's runtime metadata gives each concrete type a unique metadata record;
nominal identity includes a declaration descriptor and generic arguments.
Its compiler emits static records for nongeneric types and the runtime creates
generic instantiations when needed. VJ can adapt the descriptor-plus-arguments
identity, while keeping VJ's existing compact graph-local references rather
than copying Swift's pointer ABI. See the
[Swift type metadata design](https://github.com/swiftlang/swift/blob/main/docs/ABI/TypeMetadata.rst)
and [ABI stability discussion](https://github.com/swiftlang/swift/blob/main/docs/ABIStabilityManifesto.md).

Go's specification says a type definition creates a distinct named type even
when its underlying shape matches another type. That supports the semantic
requirement that two modules' `Response` declarations remain distinct; it
does not prescribe VJ's runtime representation. See the
[Go language specification](https://go.dev/ref/spec).
