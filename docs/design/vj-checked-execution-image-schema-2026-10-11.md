# Checked Execution Image Schema

## Retained wire format

The current format version is defined in
[checked_artifact_format.hpp](../../include/vj/checked_artifact_format.hpp).
The encoder and decoder own the section order and bounds. The envelope
checks the paired producer and a content digest over the artifact.
[Artifact encoder and decoder](../../engine/cpp/include/vj/checked_program_artifact.hpp)

The decoder requires a construction catalog and explicit execution order.
It links the catalog, compares the derived tables and type facts with the
serialized data, and restores the component from the decoded layouts and
execution image. A malformed optional native section rejects the artifact.

Source launch freezes a checked component in memory. Artifact production
writes the component through the encoder. Both routes publish a component
for the shared runtime.
[Source preparation and artifact production](../../engine/cpp/src/cpp_product_artifact.cpp) ·
[Round-trip and retired-section tests](../../tests/doctest/engine/component_product_session_test.cpp)

## Historical v9 migration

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
