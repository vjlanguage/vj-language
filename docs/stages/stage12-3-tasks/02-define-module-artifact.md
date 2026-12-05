# Stage12.3 Task 02: Define Immutable Module Artifact

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

Status: complete

## Objective

Define the thread-safe result exchanged between compiler workers and the main
thread.

## Output

`VjCompiledModuleArtifact` containing canonical path, generation, source and
API fingerprints, bytecode ownership, imports, exports, initializer metadata,
diagnostics, and compile timings.

## Implementation Evidence

- `include/vj/compiler_worker.hpp` defines the C ABI for immutable module
  artifacts, owned payloads, generation status, and worker submission.
- `src/compiler/compiler_worker.cpp` implements artifact lifetime without
  depending on a worker arena after publication.

## Acceptance

- Artifact lifetime does not depend on a worker arena after publication.
- Success and failure ownership is explicit.
- Artifact serialization is compatible with the Stage12.2 cache format.
- A focused construction/destruction test covers success, failure, and cancel.
