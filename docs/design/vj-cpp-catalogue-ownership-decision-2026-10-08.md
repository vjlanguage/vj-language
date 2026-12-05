# C++ declaration catalogue ownership redesign

Status: implemented shared declaration ownership; historical product measurements do not qualify the current source.

## Historical diagnosis

The October 2026 hashing and startup measurements are retained as historical diagnostics; their evidence directories are unavailable in this checkout.

## Current implementation

Ordinary native-baseline admission computes 455 complete declared-table hashes even though its bootstrap has no external strategy catalogue owner. A subsequent buffer change did not remove the added preparation cost: 8.253417 ms versus 2.097916 ms in an unscored diagnostic pair. The ten-round scored comparison still reports paired startup 1.11976 relative to the predecessor. Evidence: `../plan/evidence/cpp-buffered-identity-startup-diagnosis-20261008T033755Z/` and `../plan/evidence/cpp-buffered-identity-small-read-score-20261008T033421Z/`.

Current source stores shared immutable declaration records in `DeclaredFunctionRecord`; `CheckedSourceProgram` and its admitted function tables own the declaration catalogue. The previous independent catalogue proposal is superseded.

## Ownership boundaries



LLVMContext owns common identity state and prevents arbitrary intermixing of objects from different contexts; see the [LLVM Programmer's Manual](https://llvm.org/docs/ProgrammersManual.html#the-llvmcontext-class). The transferable principle is scoped object identity under a shared owner, not copying LLVM's entire IR or execution design. For VJ, a shared immutable declaration catalogue allows execution policies to reference an admitted owner instead of reconstructing its identity from all instructions. The cost is explicit lifetime management and transactional revision handling.

Current implementation owners:

- [`DeclaredFunctionRecord`](../../engine/cpp/include/vj/declared_function_record.hpp) owns copied immutable declaration tables.
- [`CheckedSourceProgram`](../../engine/cpp/include/vj/checked_source_program.hpp) builds and publishes admitted function declarations.
- [`CheckedComponentProgram`](../../engine/cpp/include/vj/checked_component_program.hpp) consumes the checked source program.

The October 2026 component and product checkpoints below are historical. Their evidence paths are unavailable in this checkout, so they make no current performance or product acceptance claim. Serialization and cache integrity remain separate ownership questions.
