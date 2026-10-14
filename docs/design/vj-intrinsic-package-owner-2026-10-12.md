# Compiler-Owned Intrinsic Package

## Finding

The `intrinsic.*` modules are not ordinary library code. Their exported
operations already have compiler-owned host identities, stable ABI contracts,
and native implementations in `compiler_host_contract.hpp`. The current
loader nevertheless reads their embedded VJ source, parses it, creates a
semantic analyzer, and admits it as a source module.

This is a smaller instance of the package-owner failure: a compiler contract
is represented as source text and reconstructed on every source-cold launch.

## Replacement

Publish intrinsic modules directly from the compiler host contract table:

- module identity comes from the intrinsic provider table;
- exported names map to explicit `VJCompilerHostIdentity` records;
- signatures and required nominal types come from the host contract table;
- the owner is marked body-complete because the host implementation is the
  executable body;
- the package carries compiler, runtime, target, value-layout, and ABI
  fingerprints;
- no intrinsic source parser or source semantic analyzer runs on the ordinary
  product path.

The source strings remain only as a compatibility fixture during migration.
They are checked against the contract table and then removed from the runtime
loader after the intrinsic owner passes the product gates.

## Invariants

1. An intrinsic symbol can be executed only when its host identity is present
   in the current compiler contract table.
2. The wrapper name is never authority for native dispatch; the numeric host
   identity and ABI fingerprint are authoritative.
3. Required nominal types must resolve from the canonical std type package;
   intrinsic admission may not load their defining source recursively.
4. The checked graph treats intrinsic functions as package-owned executable
   declarations, not source functions with missing bodies.
5. A host contract or ABI change invalidates the intrinsic package and forces a
   fresh compiler-owned publication.

## Implementation order

1. Add explicit exported-function descriptors to the intrinsic provider table.
2. Build a compiler-owned intrinsic package record from those descriptors and
   host contracts.
3. Teach checked graph and lowering to consume the record without adding a
   source analyzer node.
4. Keep source wrappers in a migration verifier that compares names,
   signatures, and host identities.
5. Delete intrinsic source admission from the ordinary source path after the
   VJ Blog and Express correctness gates pass.

This is the first body-complete package owner to implement because it already
has executable host contracts and a stable ABI. It reduces the dependency
closure without inventing a second runtime or treating an interface cache as
executable code.
