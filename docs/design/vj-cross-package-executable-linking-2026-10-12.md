# VJ Cross-Package Executable Linking Design

## Decision

A semantic interface pack is a compile-time input. It is not an executable owner. A published executable package must contain, or reference through an authenticated package manifest, the complete body owner for every reachable function. Runtime admission must consume one linked execution image with relocations already resolved. It must not rebuild a source graph or discover dependency bodies on a request path.

This replaces the current single-`CheckedComponentProgram` assumption that every function body and every call target share one local index space. The fail-closed rejection of declaration-only owners remains in force until this linker exists.

## Root cause

The current component runtime stores function, frame, call-site, root-liveness, and operation metadata in one program-local index space. A semantic pack can restore declarations and type identities, but it has no executable function owner that `ComponentJobFrames` can enter. `ComponentCallSite` also requires caller and target frames to have the same owner. Therefore an installed pack can be authenticated for static checking but cannot safely supply a callee body. Relaxing the check would create invalid function indices, missing root maps, and owner-lifetime violations.

This boundary causes repeated source admission when a dependency body is needed. The durable fix is a package linker and a stable executable image, not another `CALL_DIRECT` fast path.

## Package model

Each published package has four immutable sections:

1. **Manifest**: package identity, compiler/runtime ABI, dependency identities, exported symbol identities, required capabilities, and content digests.
2. **Interface**: exported names, signatures, type graph identities, effect/async attributes, and visibility. This is sufficient for import checking.
3. **Body store**: complete checked function bodies, frame descriptors, root-liveness maps, operation plans, and tier certificates for reachable code.
4. **Relocation table**: symbolic references from body records to package/function/type/global/call-site identities.

The manifest and interface may be shared independently. The body store and relocation table are required for executable admission.

A package identity is a content identity, not a filesystem path. The identity covers the ABI version, semantic interface digest, body digest, dependency closure identities, and capability schema. Paths are only resolution hints and never runtime ownership keys.

## Linker output

`CheckedLinkedProgram` is the only executable owner consumed by the scheduler. It owns:

- a `PackageTable` retaining every authenticated package in the closure;
- a global `TypeTable` with canonical type identities and per-package remaps;
- a `FunctionTable` keyed by stable `FunctionId { package, export_or_local_symbol }`;
- a `FrameTable` and `RootMapTable` keyed by `FunctionId`;
- a `CallTable` whose entries contain caller `FunctionId`, target `FunctionId`, signature identity, argument moves, receiver/result shape, and async completion shape;
- a `GlobalTable` and capability bindings;
- a compact local-index view for each package used only after relocation.

Local function indices remain an encoding detail inside one body store. They are never exposed as cross-package identities.

## Linking algorithm

1. Read and authenticate the root package manifest.
2. Resolve the declared dependency closure by package identity and reject duplicates with conflicting identities.
3. Authenticate every interface and body digest before publishing any linker state.
4. Build one canonical type table. Each package records a remap from local type words to linked type identities; equal structural types are interned only under the language's nominal/structural rule.
5. Assign stable `FunctionId`s to exported and reachable local bodies. Reject an import whose interface symbol has no body owner in the executable closure.
6. Decode each body store into a package-local builder. Relocate type, global, function, call-site, and capture references through the remap tables.
7. Construct frame layouts and root maps against linked type identities.
8. Validate every relocated call: target owner, signature, parameter moves, result shape, async completion, closure captures, and capability requirements.
9. Freeze a single `CheckedLinkedProgram` and publish its digest. Runtime startup only authenticates the linked image and binds host capabilities.

No source parsing, semantic-pack hydration, dependency graph construction, or call-target search is permitted after step 9.

## Runtime ownership

`ComponentJobFrames::Execution` changes from `(CheckedComponentProgram*, local_function)` to `(CheckedLinkedProgram*, FunctionId, linked_function_index)`. The linked index is an internal lookup result retained in the execution record. A frame retains the linked program owner, so package bodies, frame layouts, and root maps outlive all active calls.

`ComponentCallTarget` stores a `FunctionId` and linked frame owner. `ComponentCallSite` checks that the signature and relocation entry match the linked call table; it no longer requires caller and callee to originate from the same component object. The existing same-owner check remains valid for an individual component until the linker path is in production, then is replaced by linked-owner equality.

## Five execution strategies

The five strategies become tier implementations over the same linked image:

- interpreter: linked instruction stream;
- native baseline: linked frame and call tables;
- optimized native: linked certificate and relocation facts;
- JIT/trace: linked `FunctionId` and deoptimization maps;
- aggregate/host fast path: linked capability and shape contracts.

A tier may reject a function and fall back to another tier, but no tier may create a second package graph or alternative function identity. Tier selection is publication-time metadata plus runtime counters, not dependency discovery.

## Migration order

1. Add authenticated package/function/type identity records without changing execution.
2. Add a linker that can link one root package plus one body-complete dependency and emit relocation diagnostics.
3. Convert `ComponentCallSite` and `ComponentJobFrames` to linked identities behind an explicit `CheckedLinkedProgram` owner.
4. Link the standard library and one small application; keep declaration-only packs static-only.
5. Switch Express and Blog product entry points to linked artifact admission. Remove source-owner fallback and old cross-component adapters only after the representative correctness gate passes.
6. Retire the local-index-only component owner and measure source-cold, artifact, and steady-state paths.

## Acceptance gates

- A dependency function can be called from the root package with no source parse or semantic graph rebuild at startup.
- All exported reachable functions have authenticated body owners.
- Relocated direct, indirect, closure, async, global, and host calls pass semantic and runtime tests.
- GC root enumeration works across package boundaries and preserves owner lifetime.
- The linked artifact is deterministic for the same package closure and compiler identity.
- Product entry points use the linked artifact through ordinary `vj run`; no benchmark-only path is allowed.
- Only after these gates pass may new Node.js parity measurements be published.


## Mature implementation evidence

This boundary follows established separations rather than treating a declaration cache as executable code:

- Node.js caches a resolved module instance and can persist V8 compile cache entries for later loads, while invalidating them by runtime/compiler identity: <https://nodejs.org/api/modules.html> and <https://nodejs.org/api/module.html>.
- Go export data is the compile-time package interface; the compiler still consumes compiled package output separately: <https://go.dev/src/cmd/compile/README>.
- Rust crate linkage keeps compiler metadata and crate artifacts as explicit linkage inputs: <https://doc.rust-lang.org/reference/linkage.html>.

The transferable rule is that interface metadata, compiled bodies, and the linker's resolved ownership are separate artifacts with explicit compatibility identities. VJ adopts that rule while retaining its own checked CFG and capability contracts.
