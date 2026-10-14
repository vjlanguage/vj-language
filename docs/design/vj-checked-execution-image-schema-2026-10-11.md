# Checked Execution Image Schema

## Purpose

The current VJ artifact is an incremental execution-image implementation.
Format version 9 carries the version-5 type-transfer, function-certificate,
and `VLY1` value-layout sections plus an authenticated
pointer-free `EXI1` section for block plans, operation plans and native instruction
metadata. The loader restores block and operation plans without rerunning CFG
or opcode classification. Call-site objects and process-local capability
binding are still runtime-derived, so the complete replacement image is not
implemented yet.

## Image layers

The image is one immutable, self-contained package with four sections:

1. **Identity and manifest**
   - format version and section table;
   - compiler and runtime ABI identities;
   - target architecture and value-layout policy;
   - source/import fingerprints and dependency identities;
   - entry function, initializer list, and maximum frame budget.
2. **Semantic interface**
   - canonical type graph and nominal ownership metadata;
   - host nominal and host signature bindings;
   - function signatures, result types, exported names, globals, captures, and
     literals;
   - package dependency interfaces needed for host and import validation.
3. **Canonical checked program**
   - every admitted function descriptor, parameter, block, instruction, Phi,
     call argument, and type anchor;
   - admitted scalar value and local types;
   - closure and body-materialization status;
   - checked aggregate layout plan and complete type-transfer facts.
4. **Runtime baseline image**
   - `VLY1` value layouts and frame ranges embedded in the `EXI1` image;
   - direct, indirect, and closure call sites;
   - operation plans and host-effect bindings;
   - continuation metadata and optional native baseline sections;
   - root-liveness maps may remain a validated lazy subsection because they are
     execution metadata, not semantic authority.

Every section is length-bounded and independently checksummed. The manifest
binds section versions and offsets to the package identity. No section contains
AST pointers, process addresses, allocator handles, callbacks, or runtime-owned
arena identifiers.

## Loader verifier

The loader must perform these checks before publishing an image:

1. validate the header, target ABI, compiler identity, section bounds, and
   complete package digest;
2. validate canonical type identities, graph edges, nominal ownership, and
   section-local counts;
3. validate that function descriptors, CFG indices, Phi edges, call arguments,
   anchors, captures, signatures, and transfer facts agree in dimensions and
   canonical identities;
4. validate aggregate layouts, host operations, entry constraints, initializer
   constraints, frame word budgets, and fallback metadata;
5. construct the shared immutable owners in one publication transaction.

The verifier must reject malformed or incompatible images. It must not call the
source semantic analyzer, rediscover the source graph, or rerun the complete
raw-table admission pass. A failed optional native or optimized section falls
back to the canonical checked baseline without changing the image owner.

## Producer contract

The producer receives a fully checked `CheckedSourceProgram` and its frozen
`CheckedComponentProgram`. It serializes the exact owners that were already
validated. Serialization is the only place that may translate compiler-owned
identities into image-local indices. The producer must verify that all derived
vectors have the same function count before writing any section.

The source compiler and explicit artifact compiler must use this same producer.
The source launch may build the image when no package exists, but the runtime
must consume the image interface; it must not run a second admission pipeline
after production.

## Migration order

1. Add pointer-free image data structures and bounded section readers. **Done
   for the version-9 table, type-transfer, function-certificate, value-layout,
   block, operation, frame, and native-instruction slices.**
2. Implement encoding and decoding for the semantic interface and canonical
   checked program; round-trip every existing component product fixture.
3. Add the independent verifier and negative malformed-image tests. **The
   function-certificate verifier is implemented; complete negative coverage
   remains open.**
4. Serialize and load operation plans and call-site plans, then remove the
   remaining raw-table runtime freeze work from the product artifact path.
   **Block and operation plans are loaded in v9; call-site plans and the product-owner
   cutover remain open.**
5. Add optional native, tiered, trace, and AOT sections over the same image
   identity and fallback contract.
6. Re-run source-cold, artifact, first-response, and steady-state benchmarks.

This follows the mature split between cheap runtime loading and precomputed
compiler state used by [V8 snapshots](https://v8.dev/blog/lazy-deserialization)
and Go's indexed [export data](https://go.dev/src/cmd/compile/README), while
retaining VJ's requirement for complete static validation before effects.

## Frame hydration (v9)

The execution image includes one frame record per function. Each record stores
its checked value ranges, total payload words, and binding indices. The runtime
validates range bounds, non-overlap, shape ownership, and binding uniqueness,
then constructs the immutable frame owner directly. It does not rebuild ranges
from source type words on the artifact path. The image artifact no longer
serializes or decodes the obsolete `FRM1` frame-baseline section; storing the
same frame state twice added startup work without adding an execution guarantee.
Source publication remains the producer-side derivation path.

Operation records include the host module identity required to validate a
published String plan without reopening the source instruction table. The
module remains checked against the canonical host contract during runtime plan
validation.
