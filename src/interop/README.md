# C/C++ interop layer

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Per-module `extern "C"` bridges expose the stable C API (`include/vj/*.h`) while
implementations live in C++20 (`src/**/*.cpp`).

Build flags are **not** required — interop TUs are always linked in release builds.

## Active interop files

| File | Module | C API surface |
|------|--------|---------------|
| `src/utils/arena_interop.cpp` | Utils | `arena.h` |
| `src/utils/vector_interop.cpp` | Utils | `vector.h` |
| `src/utils/hashtable_interop.cpp` | Utils | `hashtable.h` |
| `src/utils/buffer_interop.cpp` | Utils | `buffer.h` |
| `src/utils/debug_interop.cpp` | Utils | `debug.h` |
| `src/lexer/token_interop.cpp` | Lexer | `token.hpp` |
| `src/lexer/lexer_interop.cpp` | Lexer | `lexer.hpp` |
| `src/semantic/type_interop.cpp` | Semantic | `type.h` |

Each file implements the **existing C function names** from `include/vj/*.h` by
delegating to `namespace vj::…` C++ code. C callers do not include C++ headers.
The parser AST has no separate interop translation unit: `include/vj/ast.hpp` and
`src/parser/ast.cpp` directly own its stable C ABI.

## Shared headers

- `include/vj/interop_guard.hpp` — ABI `static_assert`s for interop `.cpp` files
- `include/vj/cpp_interop.hpp` — reserved `vjcpp_*` opaque-handle API (not wired yet)

## Policy

- **Never reorder C struct fields** that C++ mirrors; verify with `static_assert` in interop TUs.
- Bug fixes land in the C++ implementation first; the C header remains the public ABI.
- Project-owned `.c` twins under `src/` are deleted — vendor/third-party C is out of scope.
