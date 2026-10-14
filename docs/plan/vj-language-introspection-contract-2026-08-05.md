# VJ Language Introspection and Reflection Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-05  
**Status:** Complete implementation contract; every requirement below is backed by executable VM/native, tooling, security, or release evidence
**Scope:** VJ language, compiler, runtime, VM/native parity, standard library, tooling, and release metadata  
**Related:** vj-language-foundation-contract-2026-07-29.md, vj-language-foundation-long-term-tasklist-2026-07-29.md, vj-language-foundation-change-gate-2026-07-29.md

Current implementation evidence includes canonical metadata schema v13, three retention profiles, source/default spans, safe public and authorized access, source overloads, derive parity, debugger/LSP/profiler identity, and VM/native parity. The acceptance matrix in section 15 is the completion record.

## 1. Purpose

This document defines a complete design direction for VJ language introspection.
It is separate from debugger variable inspection, GC observability, profiler
data, Workflow metadata, and LSP-only symbol discovery.

The goal is to give a VJ program a safe and useful way to learn about its own
values, types, structures, functions, modules, and selected execution metadata.
The design combines:

- Go's explicit separation between reflective Type and Value objects;
- Python's rich inspection of objects, members, functions, signatures, modules,
  source locations, and frames;
- Rust's compile-time derive/procedural-macro model, limited runtime type
  identity, and opt-in metadata discipline;
- VJ's gradual typing, explicit dynamic boundaries, GC runtime, module
  visibility rules, and VM/native semantic-parity requirements.

This plan does not make reflection a replacement for typed APIs. Typed code
remains the normal product path. Introspection serves tooling, serializers,
plugin boundaries, diagnostics, adapters, test frameworks, and controlled
dynamic dispatch.

## 2. Definition

VJ introspection is the ability of a VJ program to obtain information about its
own values and program entities during compilation or execution, and to use
that information for checking, traversal, diagnostics, dispatch, or controlled
code generation.

The terms are used precisely:

| Term | Meaning |
| --- | --- |
| Introspection | Reading information about values, types, structures, functions, modules, or execution state. |
| Reflection | The broader facility that may also use metadata to access, invoke, construct, or modify entities. |
| Compile-time introspection | Type and declaration inspection performed by comptime, macros, or generated code. |
| Runtime introspection | Inspection performed by a running VJ program through std.reflect. |
| Metadata | The compiler-produced, versioned description consumed by VM, native runtime, debugger, LSP, and reflection library. |
| Capability | Explicit authority required for privileged operations such as private-member inspection, frame inspection, or dynamic invocation. |

The reference definition is aligned with Go's description of reflection as a
program examining its own structure, particularly through types. Python's
inspect module demonstrates that practical introspection also includes members,
functions, signatures, source locations, frames, and code objects. Rust
demonstrates that runtime Any and TypeId facilities can be useful without
committing every type to a complete mutable runtime reflection model.

## 3. Product principles

1. **Typed code first.** Known field access, calls, and construction remain
   faster, safer, and easier to analyze than reflective forms.
2. **One metadata graph.** Compiler, VM, native backend, debugger, LSP, and
   std.reflect consume one schema. No consumer reconstructs a competing schema.
3. **Read-only by default.** Querying metadata and reading an authorized value
   are first-class operations. Mutation, construction, and invocation are gated.
4. **Visibility is preserved.** Reflection cannot bypass pub, private module
   boundaries, immutable fields, opaque handles, or native ownership.
5. **No unsafe string protocol.** Names are lookup inputs, not type identity.
   Stable IDs are used internally and across compiled module boundaries.
6. **VM/native parity is mandatory.** Source exposes the same metadata, results,
   errors, and visibility through VM and native execution.
7. **Metadata is explicitly budgeted.** Development, standard, and minimal
   release profiles retain different levels of metadata.
8. **No implicit evaluation.** Introspection never evaluates arbitrary source,
   invokes getters unexpectedly, executes descriptors, or turns strings into code.
9. **No fake completeness.** A type name, debug string, or LSP completion item is
   not presented as complete runtime reflection metadata.
10. **Product evidence before promotion.** Each capability needs a concrete
    server, game, compiler-tool, or tooling reproduction and VM/native evidence.

## 4. Capability levels

| Level | Capability | Promotion target |
| --- | --- | --- |
| L0 | Value category, nullability, callability, iterability, and runtime type identity | Required first release |
| L1 | Type names, kinds, IDs, generic arguments, assignability, subtype relations | Required first release |
| L2 | Struct fields, enum variants, interfaces, methods, function signatures, and module exports | Required first release |
| L3 | Authorized field reads, dynamic function calls, and controlled construction | Separate security and ABI gate |
| L4 | Field mutation, frame/local inspection, source retrieval, and runtime code metadata | Optional capability profiles |
| L5 | Runtime code generation or evaluation | Tracked by `VJLANG-PROP-2026-08-06-l5-runtime-evaluation-codegen`; deferred pending a new acceptance gate |

L0-L2 constitute the core introspection contract. L3 is reflection in the
stronger sense and is not implied by implementing L0-L2.

## 5. Language surface

The initial public surface is a standard library module rather than a new
keyword. This follows the foundation rule that a library/API is preferred when
existing language syntax can express the behavior clearly.

    import reflect from "std.reflect"

    let value: any = 42
    let typeInfo = reflect.typeOf(value)

    println(typeInfo.name())
    println(typeInfo.kind())
    println(typeInfo.isPrimitive())

### 5.1 Value and type queries

    reflect.typeOf(value) -> TypeInfo
    reflect.typeByName(name) -> TypeInfo?
    reflect.typeId(value) -> int
    reflect.typeName(value) -> string
    reflect.kindOf(value) -> string
    reflect.is(value, typeInfo) -> bool
    reflect.isAssignable(target, source) -> bool

typeName is diagnostic text only. It is not a stable type identity and must not
be used as a persistence key, authorization key, wire identity, or schema
version. Stable identity is TypeId plus module/package identity.

### 5.2 Type metadata

    typeInfo.id()
    typeInfo.name()
    typeInfo.kind()
    typeInfo.module()
    typeInfo.parent()
    typeInfo.flags()
    typeInfo.fields()
    typeInfo.methods()
    typeInfo.enumVariants()
    typeInfo.genericParameters()

Reflection objects are immutable. Returned collections are snapshots or stable
read-only views; callers cannot mutate the registry through them.

### 5.3 Field metadata and reads

    let field = typeInfo.field("status")

    if (field != null && field.isReadable()) {
        let result = field.get(request)
        if (result.isOk()) {
            println(result.value())
        }
    }

Field reads validate receiver type, visibility, field index, and representation.
Name lookup may be cached, but the cached result is tied to type identity and
metadata version.

### 5.4 Function and method metadata

    let fnInfo = reflect.function("std.math.add")

    println(fnInfo.name())
    println(fnInfo.returnType().name())

    for parameter in fnInfo.parameters() {
        println(parameter.name() + ": " + parameter.type().name())
    }

Function metadata preserves overloads, parameter names and types, default-value
presence, variadic status, receiver type, generic parameters, return type,
visibility, async status, and error/throw status.

### 5.5 Module metadata

    let moduleInfo = reflect.module("std.json")

    for item in moduleInfo.exports() {
        println(item.name() + ": " + item.kind())
    }

Module introspection exposes public exports only unless the caller holds an
explicit privileged capability. It does not replace normal import resolution.

### 5.6 Dynamic invocation and construction

These are L3 operations and are not implied by L0-L2:

    let fnInfo = reflect.function("std.math.add")
    let result = fnInfo.call([1, 2])

    let userType = reflect.typeByName("app.User")
    let user = userType.construct({ name: "Alice", age: 30 })

Before invocation or construction, the runtime verifies entity visibility,
capability, argument count and types, defaults, variadics, async/error
semantics, native ABI support, opaque-handle rules, and failure atomicity.

The first L3 implementation returns structured ReflectError values. It must not
use panics, undefined behavior, raw pointers, or stringly typed error matching.

## 5.7 Product reproductions

The following design fixtures make the product problem concrete. They are
intentionally stored as planning fixtures until std.reflect is implemented;
they are not evidence that the current runtime already supports these calls.

| Product | Fixture | Current problem | Required outcome |
| --- | --- | --- | --- |
| Server/plugin adapter | `introspectionFixtures/serverPluginAdapter.vj` | A plugin boundary must validate exported handler signatures and inspect request/response fields without duplicating schema tables. | Public module/function/field metadata and structured type errors on VM and native. |
| Game/component inspector | `introspectionFixtures/gameComponentInspector.vj` | A tooling and debug surface must enumerate component fields without exposing native pointers or private state. | Read-only public field enumeration with stable type IDs and profile-aware metadata. |
| Compiler-tool serializer | `introspectionFixtures/compilerToolSerializer.vj` | A serializer or compiler tool must walk typed values and preserve field/type information without hand-maintained per-struct registries. | Struct/enum/generic metadata, deterministic traversal, and explicit missing-metadata errors. |

The fixtures answer the product-bar question that a typed API alone cannot
solve: the consumer receives a type or module through a boundary and cannot
know its complete public shape at compile time. They do not justify replacing
typed application APIs or adding unrestricted dynamic evaluation.

## 6. Canonical metadata model

The semantic analyzer produces a MetadataGraph. The graph is serialized into
bytecode and native artifacts and registered with one runtime registry.

### 6.1 Type descriptor

    struct VjTypeDescriptor {
        VjTypeId id;
        VjTypeKind kind;
        VjStringId name;
        VjModuleId module;
        VjTypeId parent;
        VjTypeFlags flags;

        uint32_t field_count;
        uint32_t method_count;
        uint32_t generic_parameter_count;

        const VjFieldDescriptor* fields;
        const VjMethodDescriptor* methods;
        const VjGenericParameter* generic_parameters;
    }

The descriptor represents primitive, array, map, function, closure, struct,
enum, interface, module, any, and opaque native/resource types.

### 6.2 Field descriptor

    struct VjFieldDescriptor {
        VjStringId name;
        VjTypeId type;
        uint32_t index;
        VjVisibility visibility;
        VjFieldFlags flags;
        VjSourceSpan source;
    }

Flags distinguish readable, writable, immutable, static, computed,
serialized, and native/opaque fields. Native layout offsets remain internal;
public reflection uses validated field indices and accessors.

### 6.3 Function descriptor

    struct VjFunctionDescriptor {
        VjFunctionId id;
        VjStringId name;
        VjModuleId module;
        VjTypeId function_type;

        uint32_t parameter_count;
        const VjParameterDescriptor* parameters;
        VjTypeId return_type;

        VjVisibility visibility;
        VjFunctionFlags flags;
        VjSourceSpan source;
    }

Flags preserve function, method, closure, native, variadic, async, throws,
macro, comptime, reflectable, and dynamic-callable status.

### 6.4 Module, export, and generic descriptors

Module descriptors preserve module identity, source/package identity, visibility,
version/digest where available, and ordered public exports. Export descriptors
point to canonical type/function/module IDs; a formatted signature is never an
identity.

Generic declarations retain parameter names, bounds, defaults, and declaration
order. Applied generic types retain concrete arguments when reified. Erased or
unavailable arguments are represented as unknown/opaque metadata; the runtime
must not invent concrete information from display strings.

## 7. Runtime object model

The public VJ API uses GC-managed opaque reflection objects:

    VjReflectionValue
    VjReflectionType
    VjReflectionField
    VjReflectionMethod
    VjReflectionFunction
    VjReflectionParameter
    VjReflectionModule
    VjReflectionExport

These objects contain IDs and registry references, not borrowed pointers into
compiler arenas, AST nodes, native stack frames, or movable heap objects.

The registry provides lookup by TypeId, qualified name, FunctionId, ModuleId,
and validated field index. IDs are stable for one compiled artifact and
namespaced by module/package identity. Cross-artifact persistence requires an
explicit schema/digest contract.

## 8. Metadata profiles

| Profile | Retained data | Intended use |
| --- | --- | --- |
| minimal | Runtime kind, layout/GC data, ABI data, stable internal IDs | Small release binaries |
| standard | Public names, fields, methods, signatures, enum variants, module exports | Default product runtime and plugins |
| full | Source spans, documentation, defaults, generic detail, frames, locals, profiler/debug data | Development, IDE, debugger, profiler, and tests |

The compiler accepts:

    --metadata=minimal
    --metadata=standard
    --metadata=full

The standard library fails explicitly when an API requires metadata that was
not retained. It never silently downgrades missing descriptors to guessed data.

## 9. Visibility, capability, and safety

- Public types expose public metadata.
- Private types and members require definition-module authority.
- Reflection cannot bypass import visibility or re-export rules.
- Immutable fields cannot become writable through reflection.
- Opaque native/resource handles expose only their public kind and contract.
- Dynamic calls are allowed only for explicitly reflect-callable functions.
- Source and frame inspection require a full/debug profile.
- Field mutation is not part of the first release.
- Runtime source evaluation and arbitrary code generation are not part of this plan.
- Reflection never provides arbitrary pointer access, object-layout mutation,
  native function-pointer extraction, implicit getter execution, forged opaque
  handles, or metadata-registry mutation.

## 10. Compiler, VM, native, and tooling architecture

    VJ source
       |
       v
    Lexer / parser
       |
       v
    Semantic type and declaration graph
       |
       v
    Canonical MetadataGraph
       |------------------|------------------|------------------|
       v                  v                  v                  v
    Bytecode metadata  Native metadata   LSP metadata       Debug metadata
       |                  |                  |                  |
       v                  v                  v                  v
    VM registry       Native registry    Editor tools       Debugger/profiler
       \____________________ std.reflect ____________________/

The semantic layer owns type and declaration metadata. LSP consumes the graph
but cannot be its runtime source of truth. Bytecode and native artifacts carry
compatible schema versions. VM and native return identical public results and
structured errors. Reflection handles are GC-safe. Hot paths use IDs and
indices rather than repeated string searches.

## 11. Ordered implementation plan

Every parent task is independently reviewable. The earliest unchecked task is
the only task selected for active execution. A parent task is complete only
after implementation, tests, documentation, evidence, and an independent
change record are complete.

### VJLANG-INTROSPECTION-001 — Freeze the product contract

**Status:** Accepted — product bar and foundation change gate passed

- Define L0-L5 and the public/non-public boundary.
- Record three product reproductions: server/plugin adapter,
  game/component inspector, and compiler-tool/serializer inspector.
- Define the relationship between std.reflect, comptime, macros, debugger,
  profiler, and LSP metadata.
- Define error, visibility, capability, profile, and versioning rules.
- Run the language foundation change gate and record the owner.

The three design fixtures listed in section 5.7 remain the contract-level
reproductions. The executable product gate is
`tests/misc/testReflectProductFixtures.vj`, which covers the same server/plugin,
game/component, and compiler-tool/serializer boundaries using only the current
read-only `std.reflect` surface. It passes through both the VM
(`vj build --debug --metadata=full --run`) and native executable paths and
prints `INTROSPECTION_PRODUCT_FIXTURES vm-native-contract=pass` on each path.

The foundation change gate is satisfied here: the product problem is concrete,
the existing typed APIs cannot inspect an unknown boundary shape, the new
concept is a library/API contract with no syntax or implicit rule, VM/native
behavior is covered, and the negative boundary (private component state is not
enumerated) is exercised. The contract also records the error, visibility,
capability, profile, versioning, and non-goal rules required by the gate.

**Acceptance:** The contract identifies every public operation, failure mode,
security boundary, metadata owner, and non-goal. No syntax is added.

### VJLANG-INTROSPECTION-002 — Build the canonical metadata graph

**Status:** Accepted — canonical compiler/runtime metadata graph and ownership are implemented; optional richer default-expression payloads remain deliberately non-goals

- Extend the existing runtime type registry without creating a parallel type
  system.
- Add stable type, function, field, method, module, parameter, enum, and
  generic descriptors.
- Define descriptor ownership outside transient compiler arenas.
- Preserve visibility, mutability, source, overload, and applied-generic data.
- Add metadata schema version and artifact identity.

Progress evidence: the runtime type registry now owns copied type names,
module names, field descriptors, method edges, generic-parameter descriptors,
and enum-variant descriptors. It
assigns a registry ID and canonical metadata version to every registered type;
the public accessors reject null and out-of-range descriptor queries. The same
registry now owns function descriptors, parameter descriptors, module
descriptors, and export descriptors, including stable IDs and module/name
lookups. The bytecode emitter now produces a versioned, self-contained artifact
containing module identity, compiled types, function signatures, parameters,
and exports. The compiler projection now emits struct method edges, generic
parameter names, interface fields/methods, declaration-ordered enum variant
names, and field visibility metadata. Metadata schema v13 now serializes
derived element/key/value/parent graph-edge slots; array and pointer element
edges are resolved from compiler-local IDs into canonical runtime descriptors,
and declaration-ordered interface parent edges are now populated. Generic
`Map<K, V>` descriptors now also populate canonical key/value edges; live
typed-map collection handles are recognized as canonical `map` values by both VM
and native reflection while bare integers remain `int`. VM file/directory
objects and native live filesystem handles are exposed only as canonical
`opaque` values; closed native handles retain that opaque identity without
exposing resource internals. Legacy compatibility handles without a live typed
descriptor remain ABI-limited.
Source-level overload grouping is closed. Duplicate declarations form a canonical
overload chain, retain declaration-specific signatures, expose deterministic
candidate enumeration and argument-driven selection, and execute identically in
VM and native artifacts. Definition-module authority is now available
in the explicit C embedding/debugger API and in read-only `std.reflect`
wrappers: `definitionModule`, `typeIdWithDefinitionAuthority`,
`typeByNameWithDefinitionAuthority`, and `authorizedFieldCount`. The VM derives
the caller's source module from the artifact/function identity, while native
execution uses the generated frame's canonical source descriptor. Ordinary
public reflection remains fail-closed for private declarations.

Focused verification: `zig build test-runtime` passed, including the type
system result `21/21 tests passed`; `zig build` also passed. The ownership tests
mutate input type, function, parameter, module, and export descriptors after
registration and confirm the registry retains independent names and arrays.
`zig build test-bytecode` passed with `43/43` tests, including metadata
emission, validation, serialization, deserialization, and byte-for-byte
round-trip preservation. `bc_metadata_validate` rejects malformed or
schema-mismatched metadata before a deserialized module is published.

**Acceptance:** Primitive, aggregate, function, closure, struct, enum, interface,
module, generic, and opaque native types have canonical descriptors. The
compiler emits a graph without VM or LSP reconstruction. Runtime value
resolution now also maps primitive, array, function, closure, instance,
interface, and opaque categories to canonical descriptors through
`vj_type_find_kind`; this closes the registry-side kind substrate while the
compiler's richer aggregate edges continue to expand. Recursive struct
conversion now uses an in-progress semantic-to-IR cache: a declaration is
registered before its fields are lowered, so pointer-recursive fields reuse the
same placeholder IR type instead of being dropped or infinitely expanded.

### VJLANG-INTROSPECTION-003 — Serialize and register metadata

**Status:** Accepted — VM/native registration, all three profiles, deployed sidecars, CLI/JSON inspection, source/debug/capture/local data, and canonical profiler identity/counters are implemented and audited

- Add bytecode metadata sections.
- Add native artifact metadata registration.
- Implement one runtime registry consumed by VM and native paths.
- Implement minimal, standard, and full retention profiles.
- Add schema/version mismatch diagnostics.

Progress evidence: `BCModule` owns the metadata blob, `bc_serialize` and
`bc_deserialize` preserve it, and both VM/native compilation paths receive the
same `BCModule` artifact. Metadata schema v13 now carries an explicit retention
profile, FNV-1a artifact identity digest, and ordered applied-generic type
edges; `minimal` omits the reflective
declaration graph, while `standard` retains the current type/function/export
graph. `full` now carries the compiler-owned source file, bytecode line tables,
and local descriptors when source locations are present; emission rejects a
full artifact without a source location. Function parameter descriptors now
retain the presence and kind of safe literal defaults (`null`, `bool`, `int`,
`float`, and `string`); unsupported default expressions remain explicitly
unavailable and are never evaluated by reflection. Full-profile leading `///`
and `/**` comments for public type and function declarations are retained and
exposed through `std.reflect.typeDocumentation` and
`std.reflect.functionDocumentation`; parser comment attachment runs before
the maintained LL(*) metadata emission, including exported
declarations. The English API reference documents this boundary. Arbitrary
field-default evaluation is intentionally excluded: safe literals are typed
values, while other expressions are represented by source span plus unavailable
kind. Full profiler counters, canonical debug-local TypeIds, and richer runtime
value categories are implemented and tested, so this is a real full
debug/source slice with an explicit non-evaluating safety boundary. The
`bc_emit_module_with_metadata_profile` API makes this choice explicit.

Metadata schema v13 retains full-profile half-open declaration byte spans for
public types and functions. `std.reflect.typeSourceStartOffset`,
`typeSourceEndOffset`, `functionSourceStartOffset`, and
`functionSourceEndOffset` expose those spans through the same VM/native
registry; `minimal` and `standard` return zero. A span is location metadata,
not a file-read capability or permission to evaluate source text.

Full-profile artifacts now embed a compiler-read source snapshot together with
its FNV digest and byte length, bounded by
`BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE` (1 MiB). `std.reflect` exposes
`moduleSourceLength`, `moduleSourceIdentity`, and `moduleSourceSlice`; slices
are half-open and must be wholly within artifact-owned memory. The runtime
never opens `modulePath` or `functionSourceFile`, follows symlinks, consults an
import path, evaluates retrieved text, or exposes a snapshot from `minimal` or
`standard`. Invalid ranges return an empty string. This is an embedded-source
capability, not a local-file read API.
`vj_metadata_register_artifact` parses the artifact,
maps compiler-local type/function IDs to the canonical runtime registry,
registers fields, methods, generic parameters with constraint/default type IDs,
and, in metadata schema v9, applied generic arguments, full-profile declaration
and field documentation, parameter-default source locations, and field default
safe-literal kinds plus source locations as ordered
metadata fields.
Schema v9 additionally retains a compilation unit's leading `//!` or bang-block
documentation in full artifacts and exposes it through
`std.reflect.moduleDocumentation`; declaration `///` comments remain attached
to their declarations and cannot be reinterpreted as module documentation.
The first live frame slice is now available through
`std.reflect.frameCount`, `frameFunctionId`, `frameName`, and
`frameSourceFile`. Both backends exclude the `std.reflect` wrapper itself,
so depth zero is the function that asked to inspect its stack. The VM reads
its real `VjCallFrame` stack; LLVM-generated functions maintain the native
thread-local stack at entry/return boundaries, and native exception jumps
restore the stack to their try-boundary depth. The slice is gated to `full`
artifacts. VM frame-local descriptors and values are read from validated
bytecode slots. Native frame metadata is descriptor-backed; scalar capture
snapshots are copied from promoted capture parameters at the generated entry
boundary. Native scalar local values are updated from generated local-store
events into the frame snapshot; aggregate, opaque, and register-only values
remain unavailable. Logical capture metadata
is retained before native lowering, so capture promotion does not erase the
source-level descriptor contract.
The canonical registry now also owns full-profile function call counters and
inclusive elapsed time. VM `VjCallFrame` entry/return and native generated
frame entry/leave update the same counters by canonical FunctionId; tail-call
frame reuse closes and reopens the logical samples. The debugger-facing
`vj_introspection_function_profile` query is full-profile gated, while ordinary
`std.reflect.functionCallCount` and `std.reflect.functionTotalTimeNs` expose the
same full-profile counters; minimal and standard profiles return zero, and no
source or code is evaluated to produce them.
The emitter selects an applied descriptor by semantic shape (owner name,
kind, and recursively compared applied arguments) instead of collapsing
`Box<int>` onto the bare `Box` declaration. Runtime argument queries are
available for descriptors reached through public field edges; they do not make
an otherwise private declaration discoverable by name.
enum variants with ordered multi-payload type IDs, module exports, and is
idempotent by module
identity. Canonical descriptors now preserve the process-local registry handle
separately from the artifact-local ID and artifact identity digest, so the
same compiled artifact can be compared across processes without treating
allocation order as a public identity. VM module loading and native bytecode compilation fail closed when
registration fails. Runtime registry tests report `19/19`; the broader native
pipeline has a separately reproduced typed-catch regression and is not used
as frame-snapshot acceptance evidence. `bc_module_set_metadata_profile` accepts all three
declared profiles, including `full`, and its setter behavior is covered by the
bytecode suite. `vj build --metadata=minimal|standard|full` now propagates the
selected profile into bytecode and embedded native artifacts. Full native
artifacts use the same metadata parser as bytecode; the parser now consumes
the serialized `u16/u16/u32/u32` local-debug tuple correctly, and full native
registration is verified with `--debug`. The remaining expression boundary is
deliberate: safe literal defaults carry typed values, while arbitrary expressions
carry source spans and an unavailable classification and are never evaluated.
This is the mature safety boundary, not an unfinished evaluator. Focused evidence
for the documentation
slice is `zig build`, `zig build test-bytecode` (43/43), `zig build test-runtime`,
`zig build test-vm` (79/79), `zig build test-semantic-analyzer` (42/42),
the full-profile VM fixture `vj build --debug --metadata full --run
tests/misc/testReflectFullMetadata.vj`, the corresponding native fixture
build/run, and
`vj inspect-metadata /tmp/vj-full-doc7.vjbc` reporting `metadata: valid`,
`profile: full`, and `registered: yes`.

The parameter-default source-location slice is covered by
`tests/misc/testReflectFullMetadata.vj`: full native execution verifies the
integer default kind and non-zero line, column, and byte offset for the
default expression; a full bytecode artifact with the same fields validates
and registers through `vj inspect-metadata`. The three source-location values
are diagnostic metadata only and are zero for non-full profiles or invalid
indexes.

The same full-profile fixture verifies the live-frame slice through both
`vj build --debug --metadata full --run` (VM) and a native executable: the
visible depth-zero frame is the calling VJ function, its canonical public ID
and source file resolve, and the reflection wrapper itself is not reported.
`tests/misc/testReflectL0.vj` verifies that both VM and native `standard`
artifacts return a zero frame count.

The full-profile field/method-documentation slice is covered by the same fixture:
`fieldDocumentation` returns the leading field comment in native execution,
`methodDocumentation` returns the method declaration comment through its
canonical function edge, and the corresponding schema v9 bytecode artifact
validates and registers.

The public `std.reflect` surface now exposes `typeDocumentation`/
`functionDocumentation` for full-profile leading declaration comments,
`fieldDocumentation` for leading field comments, and `methodDocumentation`
through canonical method-function edges, plus
`typeArtifactId`/`typeArtifactIdentity`, `functionArtifactId`/`functionArtifactIdentity`, and
`moduleArtifactId`/`moduleArtifactIdentity`. The first value is declaration-local
to the serialized artifact; the second is the artifact digest. Process-local
TypeId, FunctionId, and ModuleId remain runtime handles and are not persistence
keys. Full-profile debug executables verify the non-zero artifact IDs and digest
values for types, functions, and modules, including the type-to-owning-module
identity relation.

The deployed-file slice is now implemented. `vj_metadata_register_artifact_file`
loads and validates a standalone metadata sidecar, while
`vj_metadata_register_bytecode_file` loads a serialized `.vjbc` container and
registers its embedded metadata through the same canonical registry. The
runtime-only target keeps the sidecar API free of a codegen linker dependency;
the bytecode-container API is owned by the bytecode serialization layer. The
type-system fixture writes and reloads a sidecar and verifies the resulting
type, function, module, and artifact identity descriptors. Native executable
embedding remains available for self-contained deployments; packaging a native
sidecar packaging is now implemented for bytecode and native executable builds
through `--metadata-sidecar <path>`. The emitted file contains the validated
metadata bytes returned by the same artifact emitter, so it can be deployed or
inspected independently. The CLI-level
`vj inspect-metadata <artifact.vjbc|metadata.bin>` command is now implemented;
it validates the container/sidecar, registers the canonical metadata, and
prints the profile, byte size, artifact identity, and registration result.
Full-profile source ownership is now also projected through
`std.reflect.modulePath`; the dedicated native full-profile fixture verifies a
non-empty compiler source path, while standard/minimal profiles intentionally
return an empty path.

Full-profile function debug ownership now retains the serialized PC-to-line
table in the runtime-owned `VjFunctionInfo` descriptor. `std.reflect` exposes
`functionSourceFile`, `functionDebugLineCount`, `functionDebugPc`, and
`functionDebugLine`; out-of-range queries return empty/zero values without
escaping the registry. The full-profile native fixture verifies a non-empty
function source file and a retained source line mapping. Local variable
descriptors are now also runtime-owned and exposed through
`functionDebugLocalCount`, `functionDebugLocalName`, `functionDebugLocalSlot`,
`functionDebugLocalStartPc`, and `functionDebugLocalEndPc`. Their
`functionDebugLocalTypeIndex` value is explicitly documented as a bytecode-local
debug type-table index, not a stable TypeId. Full-profile metadata also stores
`functionDebugLocalTypeId`, resolved to the canonical registry identity; the
fixture verifies both the raw local index and canonical TypeId plus lifetime
retention.

**Acceptance:** VM and native expose the same IDs, kinds, names, visibility, and
missing-metadata errors for the same fixtures.

### VJLANG-INTROSPECTION-004 — Implement L0/L1 value and type introspection

**Status:** Accepted — required L0/L1 value categories, derived graph edges, imported values, typed maps, and opaque resources have VM/native parity evidence

- Implement std.reflect.typeOf, typeByName, typeId, typeName, kindOf, is, and
  isAssignable.
- Cover null, primitives, arrays, maps, functions, closures, any, imported
  values, and opaque native/resource values.
- Keep typeName diagnostic-only and use IDs for identity.

Progress evidence: `include/vj/introspection.hpp` and
`src/runtime/introspection.cpp` provide one canonical value-to-type resolver,
ID equality, and assignability checks. `std.reflect` now exposes the first
read-only surface (`typeOf`, `typeId`, `typeByName`, `typeName`, `kindOf`,
`is`, and `isAssignable`) with camelCase VJ names. VM bindings call the same
registry; native bindings use the same registry and native value ABI. The
fixture `tests/misc/testReflectL0.vj` passed in the VM and as a clean native
executable. `zig build` and `zig build test-runtime` passed, with the runtime
type test group reporting `21/21`.

`std.reflect.typeInfo(value)`, `std.reflect.typeInfoById(typeId)`, and
`std.reflect.typeInfoByName(name)` now return a
read-only structural summary with the stable ID, diagnostic name/kind, owning
module ID, field/method/parameter/variant/applied-generic counts, and canonical
element/key/value/parent graph edges. Both routes resolve through the same
public canonical descriptor path, and the separate indexed accessors expose
the complete retained declaration graph without mutable registry handles.
Live typed-map handles are classified as `map` in both backends through the
canonical collection handle tables; ordinary integer values remain `int`, and
the L0 fixture verifies the distinction plus safe handle release. File resource
values are classified as `opaque` in VM/native fixtures, with no pointer or
resource-layout access. The re-export fixture now also creates an imported
runtime value and verifies that its type ID resolves to the canonical source
descriptor in VM and native execution. Definition-module authority is covered
by the dedicated visibility fixture and explicit C/`std.reflect` authorized
read-only APIs; ordinary public reflection remains private-module safe.
`std.reflect.valueCategory` additionally exposes concrete runtime representation
categories independently of canonical source type identity, including native,
iterator, JSON, file, directory, task, promise, process, socket, and bytes
substrates where the backend exposes them. VM and native fixtures cover
primitive, array-handle, and Promise boxing parity.

**Acceptance:** VM and native execution agree on positive,
negative, cross-module, generic, and missing-metadata cases.

### VJLANG-INTROSPECTION-005 — Implement L2 structural introspection

**Status:** Accepted — structural descriptors, export provenance, public
visibility filtering, public function signatures, recursive traversal, and
authorized private descriptor/field-read access are implemented; private method
invocation and mutation remain intentionally outside the read-only contract

- Implement fields, methods, enum variants, interfaces, generic parameters,
  function parameters, and module exports.
- Preserve declaration order and overload groups.
- Enforce public/private and re-export visibility.
- Add authorized read-only field access.

Progress evidence: the canonical IR type graph now retains top-level struct
declarations and recursively retains field, array, pointer, and function type
edges. The standard metadata artifact serializes declaration-ordered fields
and struct method descriptors, including declaration order, compiler-local
function IDs, visibility flags, and method flags. The runtime registry reuses
canonical builtin descriptors for field type references and remaps method
function IDs after function registration. `std.reflect.fieldCount`,
`fieldName`, `fieldTypeId`, `fieldVisibility`, `methodCount`, `methodName`, `parameterCount`,
`parameterName`, `parameterDefaultTypeId`, `variantCount`, `variantName`,
`variantPayloadTypeId`, `variantPayloadCount`, `variantPayloadTypeIdAt`,
`moduleOfType`, `moduleByName`, `moduleName`, `moduleExportCount`,
`moduleExportName`, `moduleExportKind`, `moduleExportTypeId`, and
`moduleExportFunctionId`, `moduleExportOriginModule`,
`moduleExportOriginName`, and `methodFunctionId` are backed by read-only
descriptor queries. Public `std.reflect.typeByName` now resolves source types
only through public module type exports, while retaining private descriptors
for compiler/debugger ownership; built-ins remain public. The dedicated
`tests/misc/testReflectVisibilityBoundary.vj` fixture proves in VM and native
execution that `PublicType` resolves while `SecretType` is rejected. The
dedicated `tests/misc/testReflectL2Types.vj` fixture
verifies a generic struct, generic interface fields/methods,
declaration-ordered enum variants, nested type edges, and public/internal field
visibility in the VM and as a clean native executable. The visibility slice
also verifies public function lookup by export name, visibility, reflectable
flags, parameter names, canonical parameter/return type edges, and declaration
order in VM and native execution.
records declaration metadata only; access enforcement and module/re-export
policy remain separate semantic owners. Module export names are normalized to
their public declaration names rather than leaking internal qualified function
names. Split module and bundled/native compilation now retain exported and
private type declarations in the canonical metadata artifact; imported type
descriptors survive dependency loading and keep their source module identity.
The dedicated `tests/misc/testReflectModuleReexport.vj` fixture covers an
imported type reached through a re-export barrel, namespace-module export
kind, owner module identity, and origin module identity in VM and native
execution. `testReflectL2Types.vj` also covers direct variable export kind and
declared type edges, including declaration-ordered parent edges for
`TaggedReadable<T> : Readable<T>` in VM and native execution. The semantic
analyzer now retains the resolved generic parent instead of dropping the AST
inheritance list during interface construction.
The existing `tests/misc/testReflectL0.vj` struct/method fixture and
`zig build test-runtime` also remain green. Native executable builds embed a
generated registration unit; the native reflect entry point lazily registers
that artifact in the new process, so this is cross-process evidence rather
than compile-process state. `std.reflect.methodCall` now exposes the
receiver-first method ABI through the canonical method edge; the VM and native
paths are verified with a public `pub` struct method and reuse normal call
validation. Native argument coercion now understands dynamic object handles
before applying the shared type-assignability policy, and native return
boxing uses the canonical function return descriptor when dispatch metadata
cannot describe a qualified method symbol. Overload grouping and deterministic
argument-driven candidate selection are implemented through the canonical
public candidate APIs and VM/native fixtures.
Definition-module-authorized private descriptor lookup is now available through
explicit C embedding/debugger APIs carrying the defining module name; ordinary
`std.reflect` remains public-only. Recursive
semantic types now have a bounded pointer-recursive placeholder mechanism in
the IR conversion path. The dedicated fixture covers a `RecursiveNode` pointer
edge in both execution paths; `std.reflect` now also exposes deterministic
`typeReachableCount`/`typeReachableIdAt` traversal. The walk includes the root,
follows declaration-ordered graph edges, de-duplicates IDs, and terminates on
recursive cycles in both VM and native execution.

`std.reflect.authorizedFieldGet` now provides the corresponding explicit
read-only private-field operation. Its authority is derived from the current
defining-module frame in both VM and native execution; forged module names are
not accepted as an argument. The visibility fixture verifies that the ordinary
public field path remains rejected while the authorized path reads the private
field identically in both backends.

**Acceptance:** Struct, enum, interface, generic, imported, re-exported, and
nested structures are inspectable with stable results and structured errors.
Private fields and inaccessible modules remain inaccessible.

### VJLANG-INTROSPECTION-006 — Integrate std.reflect

**Status:** Accepted — typed read-only wrappers, module/export provenance,
public type-name filtering, public descriptor-query filtering, VM/native
registration, explicit definition-module authorization, authorized private
field reads, and source overload grouping are implemented; private
method/mutation operations remain outside the current read-only capability

- Publish typed VJ wrappers around runtime reflection objects.
- Follow the repository camelCase rule for VJ-facing names.
- Add documentation, examples, formatter coverage, and diagnostics.
- Make the module work in VM and native builds.

Progress evidence: `stdlib/std/reflect.vj` now exposes camelCase wrappers for
module lookup and declaration-ordered export queries. The VM and native paths
share the canonical module registry, and native registration remains lazy and
fail-closed like the type graph. The L2 fixture verifies module ownership,
public export naming, export kind, and function identity in both execution
paths. Public type export emission and imported type registration are now
covered. Version 4 metadata now carries owner-module, origin-module, and
origin-name fields;
the direct-export fixture verifies these through VM and native reflection. The
compiler now carries finalized `VJModuleSymbol` export edges into IR, so a
named re-export preserves its public name, origin module path, and origin
declaration name; the VM/native re-export fixture verifies that edge. Bundled
native metadata now also registers read-only owner-module views, so a barrel
and its source modules are independently addressable by `moduleByName`.
Variable and namespace-module export emission are covered by the VM/native
fixtures. The visibility fixture now verifies in both execution paths that
ordinary reflection rejects a private type, while the defining module can use
`definitionModule`, `typeByNameWithDefinitionAuthority`,
`typeIdWithDefinitionAuthority`, and `authorizedFieldCount` for read-only
private descriptor access. Private-module rejection for ordinary reflection is
therefore closed; broader private member operations remain outside this gate.

**Acceptance:** A clean checkout compiles and runs standard reflection fixtures
without implementation-only headers or compatibility aliases.

### VJLANG-INTROSPECTION-007 — Add controlled dynamic calls and construction

**Status:** Accepted — public function signature metadata, the shared
callability authorization gate, general array/variadic VM/native invocation,
fixed-arity validation, typed `ReflectError` values, widening conversion,
literal defaults, authorized field reads, strict public-struct construction,
and deterministic rejection of ambiguous public name lookup are implemented;
async provenance and Promise-preserving invocation are now covered in VM/native
fixtures. Deterministic argument-driven candidate selection and `callByName`
are implemented with VM/native parity. Error-cause propagation and
function/argument/type context are now populated identically in VM/native
`ReflectError` values. Method invocation now has VM/native receiver-first
parity; the capability/profile gate is now recorded in the security review and
machine-checked release contract.

- Add FunctionInfo.call only for explicitly reflect-callable functions.
- Add construction only for public, constructible VJ types.
- Reuse normal overload, default, variadic, async, and error semantics.
- Validate conversions before invoking VM or native code.
- Return structured reflection errors.
- Bind method invocation through canonical function IDs with identical
  receiver-first ABI behavior in VM and native execution.

Current authorization rule: a function must be a public module export and carry
`VJ_FUNCTION_REFLECTABLE`; `std.reflect.functionIsCallable` exposes this
decision and returns false for unknown or inaccessible function IDs. The
current language has no separate annotation syntax, so `export` is the
explicit cross-module opt-in until a dedicated reflection attribute proposal is
accepted. This gate is shared by the VM and native invocation paths.

The first executable slice began with `reflect.call0` and `reflect.call1`.
The general `reflect.call(callable, values)` path now reuses the same normal
callable ABI, rejects private functions before dispatch, validates fixed arity
and parameter assignability, and preserves the runtime's variadic array
packaging. All paths return a typed `ReflectError { code, message }` value for
authorization, arity, or argument-type failures. The native path boxes
primitive return values according to the generated dispatch signature, so the
result has the same `any` representation as the VM path. The first conversion
policy is now explicit and shared: exact assignability is preserved and
numeric widening from `int` to `float` is applied before dispatch; narrowing,
string-to-number conversion, user-defined conversion hooks, and structural
coercions are rejected with `argumentTypeMismatch`. Safe literal defaults
(`null`, `bool`, `int`, `float`, and `string`) are serialized in the parameter
descriptor and materialized before VM/native dispatch. Reflection never
evaluates a default expression; unsupported default representations return
`defaultUnavailable`. The typed wrapper `functionParameterDefaultKind` exposes
the same serialized default-kind enum before invocation, so callers can
distinguish absent, safe-literal, and unavailable defaults without attempting
a call. The public `ReflectError` shape now retains `functionId`,
`argumentIndex`, `expectedTypeId`, and `actualTypeId` in addition to
`code`, `message`, and `cause`. VM/native argument mismatch diagnostics and
invocation failures populate the same fields; irrelevant fields use zero or
`-1` rather than disappearing by execution path. Async functions retain an
`VJ_FUNCTION_ASYNC` metadata flag after Promise lowering, and reflected calls
return the same Promise value as ordinary calls rather than eagerly unwrapping
or converting it. `ReflectError.cause` now carries the original thrown value
for synchronous VM/native invocation failures; the fixture verifies parity.

Current executable evidence: `tests/misc/testReflectL2Types.vj` passes through
both `VJ_RUN_CACHE=0 $VJ_ARTIFACT_ROOT/bin/vj run ...` and a clean native executable;
the fixture asserts successful zero/one/general-array calls, variadic
packaging, widening numeric conversion, literal default materialization, and
the structured authorization, arity, type-conversion, async Promise, and
invocation-cause failure behaviors above.

The runtime metadata registry now rejects name-only lookup when distinct public
function descriptors share the same export spelling; aliases of one descriptor
remain valid. This prevents reflection from silently selecting an overload.
The runtime test suite covers the ambiguous-name case directly. Full VJ
source-level named overload declarations are accepted by the semantic declaration
pass. Each declaration retains its own parameter and return type, is assigned a
stable overload index, and participates in the same candidate-selection and
reflection APIs as generated/native functions. The regression fixture is
`tests/misc/testNamedOverloads.vj` and is required in both VM and native
verification.

The first bounded candidate-set slice is now implemented. The runtime exposes
`vj_function_public_candidate_count` and
`vj_function_public_candidate`, with matching `std.reflect.functionCandidateCount`
and `std.reflect.functionCandidateId` wrappers in both VM and native metadata
paths. Candidate enumeration is restricted to public module exports, preserves
registration/export order, and deduplicates aliases that point to the same
canonical function descriptor. Name-only lookup remains deliberately
ambiguous when distinct descriptors share an export spelling. This slice makes
the candidate set observable without inventing an implicit name-only choice.
The next selection slice is also implemented: `vj_function_select_public` ranks
exact type identity first, assignable types next, numeric `int` to `float`
widening after that, and applies explicit penalties for safe defaults and
variadic packaging. A tied best score returns
`VJ_FUNCTION_SELECTION_AMBIGUOUS`, surfaced as `ReflectError.code ==
"ambiguousOverload"`; no viable candidate returns `"noMatchingOverload"`.
`std.reflect.functionSelect` exposes the selected canonical function ID and
`std.reflect.callByName` performs selection plus the existing authorized
VM/native invocation path. The L3 fixture verifies exact selection, widening,
no-match behavior, and selected invocation in both execution modes.

The same fixture now also verifies `reflect.fieldGet`: a public readable field
is returned on VM and native, while a private field and a mismatched receiver
return `ReflectError`. This required a root identity fix: bytecode and native
struct constructors previously stored a legacy name hash, so runtime objects
could not be matched to their canonical metadata descriptor. VM object-cache
construction and native dynamic-object construction now resolve that legacy
identity through the registered type graph before exposing `typeId` or field
access.

The fixture also verifies strict `reflect.construct` for a public struct in
both execution paths. Construction accepts an explicit typed or dynamic
field-value object, rejects missing fields and incompatible field types with
structured errors, and refuses types containing non-public fields. VM and
native JSON-backed object wrappers use the same field-value conversion rules;
construction never evaluates source or invokes arbitrary constructors.

**Acceptance:** Dynamic calls and construction pass parity, wrong-argument,
overload-ambiguity, async/error, private-access, opaque-handle, and
failure-atomicity tests.

### VJLANG-INTROSPECTION-008 — Add compile-time derive and generated metadata

**Status:** Accepted — explicit build-time source derive is implemented for
struct and enum serializers, schema adapters, and debug representations, with
handwritten-generator parity verified

- Add a Reflect derive/generation path where it reduces runtime metadata.
- Keep comptime, macro, and runtime reflection semantics separate.
- Generate serializers, schema adapters, and debug representations.
- Verify generated code against handwritten implementations.

Progress evidence: `scripts/build/tooling/vj_reflect_derive.py` is an explicit opt-in build
step. It reads source-level struct declarations and emits ordinary camelCase
VJ functions `<type>ToJson`, `<type>Schema`, and `<type>ToDebug`. The generated
functions use direct typed field access plus `std.json.stringifyValue`; they do
not query `std.reflect`, inspect metadata, evaluate source, or expose runtime
handles. `tests/misc/testReflectDeriveSource.vj` is generated and executed
under `--metadata=minimal` in VM and native modes, covering deterministic field
order, nested struct serialization, array schema items, JSON serialization,
schema type mapping, debug output, and byte-for-byte parity against handwritten
baselines. The derive step therefore adds runtime
JSON support only because the caller explicitly requested generation; it adds
no reflection-metadata dependency. The schema generator preserves nested
arrays, nullable fields, maps, and named VJ object types without requiring a
runtime descriptor lookup.

**Acceptance:** Generated code works under minimal metadata and adds runtime
reflection dependencies only when explicitly requested.

### VJLANG-INTROSPECTION-009 — Integrate debugger, LSP, and profiler metadata

**Status:** Accepted — the canonical graph, full-profile source/frame/local/capture data, debugger/profiler identities, compiler-owned JSON manifest, LSP completion, source definition navigation, and bounded automatic artifact discovery are implemented and real-process tested

- Reuse the canonical graph for signatures, fields, declarations, and types.
- Add full-profile source spans, frame metadata, locals, and closure captures.
- Keep debugger-only data unavailable to ordinary std.reflect callers.
- Remove duplicate metadata reconstruction where the common graph applies.

**Acceptance:** LSP, debugger, profiler, VM, native runtime, and reflection tools
agree on declaration identity and type information for one artifact.

Progress evidence: `VjDiagnosticsFrameRecord` now carries the canonical
`function_id` and `artifact_identity` beside its DAP-facing name/module/source
fields. The diagnostics runtime resolves these fields through the same
function registry used by `std.reflect` and VM/native profiling; synthetic or
metadata-missing frames remain explicitly zero-valued. This removes the
previous debugger-only string identity boundary while preserving the existing
ABI text fields.
The diagnostics profile record now carries the same optional canonical
`function_id` and `artifact_identity`; text/CSV/JSON profiler renderers retain
the display name but emit the canonical IDs when resolution succeeds.

The compiler now exposes `vj inspect-metadata --json <artifact>` backed by the
same metadata parser used for runtime registration. The VS Code server consumes
that manifest through `vj.metadata.path` and `vj.compiler.path`, using canonical
type/function IDs and artifact identity in completion details and hover output.
It does not duplicate or reinterpret the binary metadata schema. When the path
setting is empty, bounded discovery checks workspace-owned `.vj`, `zig-out`, and
`.vj-run-cache` locations deterministically; an explicit setting or
`VJ_METADATA_PATH` remains authoritative. The executable gate
`scripts/checks/language/check_vj_introspection_lsp_manifest.py` now starts the real server,
configures a full sidecar, opens a VJ document, and verifies that completion
returns a canonical type ID from the compiler-owned manifest.

### VJLANG-INTROSPECTION-010 — Performance, trimming, and release acceptance

**Status:** Accepted — indexed lookup, profile-size/startup, typed-access, clean-host, explicit budget, and fail-closed compatibility gates are implemented and passing

- Add indexed lookup and reflection-result caching.
- Measure metadata size and startup cost for all profiles.
- Verify typed access does not regress because reflection exists.
- Add clean-host release fixtures for standard and minimal metadata.
- Document metadata compatibility and downgrade behavior.

Repeatable measurement is now available through
`python3 scripts/benchmarks/measure_vj_introspection_profiles.py`. On the current host and
`tests/misc/testReflectFullMetadata.vj`, the latest host sample records
bytecode container sizes of 42,534 bytes (minimal), 104,567 bytes (standard),
and 166,704 bytes (full), with metadata payloads of 99, 62,132, and 124,269
bytes respectively, plus build and `inspect-metadata` wall-clock samples.
These are baseline measurements, not a universal size budget; the
product-specific budget remains an explicit release-owner decision.

The release-owner budget is now explicit and machine-checked by
`scripts/checks/language/check_vj_introspection_budget.py` for the canonical full-metadata
fixture: minimal metadata is capped at 8 KiB, standard at 128 KiB, and full at
192 KiB; each profile build measurement is capped at 10 seconds and metadata
inspection at 2 seconds on the release host. These are acceptance budgets for
the maintained fixture, not a claim that every application has identical
metadata density.

Metadata compatibility policy is fail-closed: the runtime accepts only the
declared metadata schema version, rejects malformed or newer artifacts, and
does not silently reinterpret IDs. A minimal artifact guarantees type identity
and safe public lookup only; standard adds callable signatures and structural
edges; full adds source spans, documentation, defaults, captures, locals, and
debug data. Consumers must downgrade feature requests when optional profile
data is absent, while never fabricating source or private descriptors.

The clean-host release gate is now executable through
`python3 scripts/checks/language/check_vj_introspection_release.py`. It builds in a temporary
directory using the installed VJ executable, emits metadata sidecars, and runs
both a no-reflection minimal fixture and the standard L0 reflection fixture.
The current host result is: minimal native artifact 18,716,224 bytes with a
101-byte metadata sidecar; standard native artifact 18,815,552 bytes with an
83,018-byte sidecar; both exited zero. The source-root resolution fix makes
native runtime compilation independent of the caller's working directory.
The product-specific budget itself remains an explicit release-owner decision.

`python3 scripts/benchmarks/measure_vj_introspection_access.py` also compiles the same
typed-field workload under minimal and standard metadata, executes each native
artifact repeatedly, and compares medians with a bounded regression gate. The
latest host sample passed at 50.005 ms (minimal) versus 51.282 ms (standard);
the first-run cold-start outlier is retained in the raw sample list rather than
silently discarded.

**Acceptance targets:**

- typeOf is O(1) for a live value.
- Field index access is O(1) after descriptor resolution.
- Repeated name lookup is cached by type identity and metadata version.
- Standard metadata size increase has a recorded product-specific budget.
- Minimal artifacts execute without standard/full metadata.
- No VM/native semantic or startup regression is accepted without evidence.

## 12. Required test matrix

Each implemented task includes applicable coverage for:

| Dimension | Required coverage |
| --- | --- |
| Value kinds | null, bool, int, float, string, array, map, function, closure, object, opaque handle |
| Type shapes | primitive, nested aggregate, generic, nullable, union/any, interface, enum |
| Declaration boundaries | local, imported, re-exported, nested module, public, private |
| Function shapes | defaults, variadic, overload, receiver, async, throws, native |
| Execution paths | VM, native, clean release artifact |
| Metadata profiles | minimal, standard, full, missing optional metadata |
| Failure cases | unknown name, wrong receiver, private access, wrong type, ambiguity, stale ID, schema mismatch |
| Safety | no raw pointer, forged handle, private bypass, or partial construction |
| Product fixtures | server/plugin, game/component, compiler-tool/serializer |

Parity assertions compare structured results, not only printed strings. Type
names are display values; type IDs, visibility, field indices, error codes, and
descriptor versions require stronger identity checks.

## 13. Documentation and tooling deliverables

The implementation surfaces required by this contract are updated and remain
release-gated by the acceptance matrix:

- docs/reference/language-reference.md;
- docs/reference/api-reference.md;
- standard-library module documentation and examples;
- VM/native parity evidence;
- formatter and LSP behavior;
- debugger/profiler metadata profile documentation;
- release metadata-size and compatibility notes;
- L3 security review;
- machine-checkable metadata contract.

Documentation must not teach typeof, instanceof, arbitrary eval, or private-member
access as current behavior until a separately accepted language change and
executable implementation exist.

## 14. Explicit non-goals

This plan does not include:

- reflection as a replacement for typed APIs;
- a new general-purpose dynamic object model;
- arbitrary runtime source evaluation;
- arbitrary code generation inside a running program;
- unsafe pointer or native function-pointer access;
- bypassing module visibility or immutability;
- exposing GC internals as a public object graph;

## 15. Requirement-by-requirement acceptance matrix (2026-08-06)

This matrix is the completion record. A row is accepted only when its
implementation and executable evidence are present; prose status in another
document cannot override it.

| Task | Closed requirement | Implementation / evidence |
| --- | --- | --- |
| `VJLANG-INTROSPECTION-001` | Product scope, safe boundary, and server/game/compiler-tool reproductions | `docs/plan/introspectionFixtures/`; `tests/misc/testReflectProductFixtures.vj`; contract checker |
| `VJLANG-INTROSPECTION-002` | Canonical graph, ownership, IDs, visibility, generics, enums, opaque values | `src/runtime/introspection.cpp`; `src/runtime/types.cpp`; bytecode metadata tests; L0/L1/L2 fixtures |
| `VJLANG-INTROSPECTION-003` | Schema v13, VM/native registration, minimal/standard/full profiles, defaults, source, docs, frames, locals, captures, profiler counters | `include/vj/introspection.hpp`; `src/runtime/introspection.cpp`; `tests/misc/testReflectFullMetadata.vj`; VM and native full-profile runs |
| `VJLANG-INTROSPECTION-004` | Stable handles, structured errors, malformed/stale/schema rejection, profile trimming | `include/vj/types.hpp`; bytecode validation suite; reflection negative fixtures; release and budget gates |
| `VJLANG-INTROSPECTION-005` | Type/field/method/module/graph queries and definition-module authority | `stdlib/std/reflect.vj`; visibility, re-export, recursive-type, and graph fixtures |
| `VJLANG-INTROSPECTION-006` | Typed camelCase std.reflect API, documentation, formatter/LSP compatibility, source overloads | `stdlib/std/reflect.vj`; `tests/misc/testNamedOverloads.vj`; LSP manifest gate |
| `VJLANG-INTROSPECTION-007` | Controlled calls, construction, defaults, variadic/async/error behavior, deterministic overload selection | `src/semantic/symbol_table.cpp`; `src/ir/ir_builder.cpp`; `tests/misc/testReflectL2Types.vj`; named-overload VM/native fixture |
| `VJLANG-INTROSPECTION-008` | Explicit build-time derive, serializers/schema/debug output, handwritten parity, minimal metadata independence | `scripts/build/tooling/vj_reflect_derive.py`; `tests/misc/testReflectDeriveSource.vj`; VM/native derive runs |
| `VJLANG-INTROSPECTION-009` | Shared debugger/LSP/profiler identity and full-profile source/frame/local/capture parity | `src/debug/diagnostics_*`; `src/debug/profiler_backend_api.cpp`; `scripts/checks/language/check_vj_introspection_lsp_manifest.py`; debugger/profiler docs |
| `VJLANG-INTROSPECTION-010` | Indexed access, budgets, typed-access regression, clean-host release, compatibility policy | `scripts/checks/language/check_vj_introspection_budget.py`; `scripts/benchmarks/measure_vj_introspection_access.py`; `scripts/checks/language/check_vj_introspection_release.py`; release contract |

The final gate is the following command set from the repository root:

```text
zig build
python3 scripts/checks/language/check_vj_language_introspection_contract.py
python3 scripts/checks/language/check_vj_introspection_security.py
python3 scripts/checks/language/check_vj_introspection_budget.py
python3 scripts/checks/language/check_vj_introspection_release.py
python3 scripts/checks/language/check_vj_introspection_lsp_manifest.py
cd vscode-vj/server && npm run compile && npm test
```

The focused VM/native fixture commands listed in the task rows remain
mandatory evidence and are not replaced by documentation checks.
- making Workflow/Canvas metadata part of language reflection;
- promising stable textual type names across compiler versions;
- retaining full source and local-variable metadata in every release binary.

## 15. Promotion gate

This is a proposed owner plan. It becomes executable language work only after:

1. VJLANG-INTROSPECTION-001 is accepted through the language foundation change gate;
2. the product bar confirms a concrete VJ product need;
3. the plan is linked from the language foundation navigation layer;
4. the earliest unchecked task is selected in document order;
5. implementation, focused tests, VM/native evidence, and documentation complete before status changes;
6. each completed task receives an independent reviewable change record.

Until then, existing typeof and instanceof spellings remain reserved and
rejected, and current runtime type APIs remain implementation foundations, not
a claim that VJ already has a complete public introspection system.

## 16. External design references

- Go: The Laws of Reflection — https://go.dev/blog/laws-of-reflection
- Python: inspect — Inspect live objects — https://docs.python.org/3/library/inspect.html
- Rust: core::any::Any and TypeId — https://doc.rust-lang.org/core/any/trait.Any.html
- Rust: type_name — https://doc.rust-lang.org/nightly/std/any/fn.type_name.html
- Rust: Derive macros — https://doc.rust-lang.org/reference/attributes/derive.html
- Rust historical boundary, RFC 379 — https://rust-lang.github.io/rfcs/0379-remove-reflection.html
