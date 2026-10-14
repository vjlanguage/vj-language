# C++ namespace conventions (VJ Language)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Module implementations (`vj::<module>`)

| Namespace | Location | Examples |
|-----------|----------|----------|
| `vj::lexer` | `src/lexer/*.cpp`, `include/vj/lexer/` | `Lexer`, `Token` |
| `vj::parser` | `src/parser/*.cpp`, `include/vj/parser/` | `Parser`, `ast_to_string` |
| `vj::semantic` | `src/semantic/*.cpp` | `SemanticAnalyzer` |
| `vj::types` | `type.hpp`, `type_interner.cpp` | `TypeInterner`, `TypeRef` |
| `vj::utils` | `src/utils/*.cpp` | arena/vector impl |
| `vj::vm` | `src/vm/*.cpp` | `Interpreter` |
| `vj::ir` | `src/ir/*.cpp`, `include/vj/ir/` | IR types |
| `vj::codegen` | `src/codegen/*.cpp` | `PassManager` |
| `vj::gc` / `vj::ffi` / `vj::crypto` / `vj::str` | runtime/stdlib | module-specific |

Use **nested namespace syntax**: `namespace vj::lexer { … }` (C++17).

## View wrappers (`namespace vj`)

C++ view types that wrap C structs for gradual migration live in flat `namespace vj`:

- `TypeView`, `SymbolTableView`, `ValueView`, `GcView`, `VmView`, `IrView`, …
- `ArenaGuard`, `VjResult`, `vj::test::TestFixture`

These headers are included from tests and interop TUs; renaming to `vj::semantic::TypeView` etc. is a follow-up (Week 19+).

## Rules

1. **No** `using namespace std` or `using namespace vj` in headers or `.cpp` files.
2. **No** `namespace std { … }` extensions — use `vj::types::type_to_string_cpp` etc.
3. Anonymous `namespace { … }` is fine for file-local helpers.
4. `extern "C"` blocks in `*_interop.cpp` export the stable C API; no C++ namespaces inside `extern "C"`.

## Verification

```bash
./scripts/lib/maintenance/check-namespaces.sh
make check-namespaces   # same, via Makefile
```
