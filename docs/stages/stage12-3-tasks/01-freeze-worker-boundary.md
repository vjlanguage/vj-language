# Stage12.3 Task 01: Freeze Worker Boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

Status: complete

## Objective

Document and encode the ownership boundary between the main thread, compiler
workers, and the live VM.

## Inputs

- Stage12.2 module graph and dirty-closure contract
- Current parser, semantic, IR, bytecode, and VM entrypoints

## Output

- A worker-generation contract
- Explicit compile-only API requirements
- A list of objects that are forbidden from cross-thread sharing

## Acceptance

- The contract names arena, parser, semantic, type, symbol, module loader, IR,
  bytecode, VM, and network ownership.
- A cancelled generation cannot publish results.
- No implementation adds a global compiler mutex as the concurrency model.
