# AGENTS.md

This file provides guidance to Codex (Codex.ai/code) when working with code in this repository.

## Code navigation

For cross-symbol relationships, prefer CodeGraph when `.codegraph/` exists.
Read known files directly. If CodeGraph is unavailable or insufficient, use
ordinary file reads and text search; do not create an index automatically.

## Task scope and completion

Apply task queues only when the user requests work in that queue. Complete the
requested task and its required acceptance checks, then stop; do not start the
next item unless the user requested continued queue execution. Broaden verification
only when new evidence shows it is needed or the task contract requires it.
Existing user authorization covers routine implementation and verification;
ask only for a missing decision or action outside that authorization.

## Product direction and change review (2026-10-02)

Follow [the accepted agent-first direction](docs/design/vj-agent-first-direction-2026-10-02.md).
Prioritize backend services and automation tools. Before expanding scope, reconcile
values/sharing, errors, task lifecycle, and resource-release contracts and validate
real backend and automation tasks. Keep platform features in packages or independent
projects where public composition suffices.

For functional additions, changes, and removals, explicitly assess: (1) benefit to
backend or automation development, (2) agent understanding, verification, and repair,
and (3) placement in core, standard library, third-party package, or platform.
Record the disposition, complexity cost, evidence, and validation proportionately.
Correctness, compatibility impact, and required acceptance checks still apply.

This policy supersedes conflicting older product priorities, not detailed semantic
choices. The dated architecture summaries below are not current acceptance evidence.
Their implementation-language and integration scopes are documented in the
source-state reference; this policy does not choose a different host or build.
Follow [the documentation cleanup plan](docs/plan/vj-documentation-cleanup-2026-10-02.md)
for the completed cleanup scope and maintenance rules. Do not reactivate historical queues.

## Architecture authority and source state

The 2026-09-27 reset retired prior foundation, grammar, workflow, Stage 9/11,
startup, runtime, and standard-library queues. Their records are not current work.
The selected semantic rule checks the entry point's transitive static-import graph,
including uncalled bodies, before main or user-visible effects; see
[the timing decision](docs/design/vj-semantic-validation-timing-decision-2026-09-27.md).

Consult [the current source-state reference](docs/design/vj-current-state-2026-10-02.md)
for implementation scopes. The root guarded Zig build supports the legacy product
and explicit C++ execution strategies; the Rust Cargo package is a separate scope.
The September Rust host decision is a dated decision for that replacement owner,
not a description of all current product builds. Do not infer a new permanent
implementation-language selection from this cleanup or from code existence.

Package identity policy uses explicit manifests, declared dependencies, public
exports, private relative imports, and reserved std modules. Existing resolver
paths have different coverage; consult the source-state reference before claiming
manifest, registry, or lockfile parity. Checked typed CFG is the execution boundary
for the corresponding replacement/selected-product scopes. Full language, runtime,
platform, and release acceptance must be established by applicable evidence.

Fix defects at their owning boundary. Do not preserve replaced production paths
through permanent adapters or duplicate selectors. Retire an owner only after its
replacement passes required semantic and representative-workload gates. Historical
implementations and tests remain behavioral evidence, not target constraints.

## Legacy product overview

The existing product used C++20 under `src/`, embedding headers under
`include/vj/**/*.hpp`, and Zig as its build system. Those choices, product
boundaries, and public APIs are legacy facts, not replacement requirements.

The following repository layout and product description document the legacy
implementation. They are not target architecture constraints.

## Legacy architecture and task records

The compiler, runtime, standard-library, startup-image, grammar, workflow,
Stage 9, Stage 11, and foundation documents describe the existing product and
its former task queues. They are historical evidence only during the clean-
sheet redesign. Their prescribed parser, type policy, APIs, module layers,
Promise/event-loop model, execution tiers, caches, startup artifacts, work
ordering, and acceptance mechanisms do not constrain the replacement. Do not
select work from those queues or update their completion state as part of the
replacement. A mechanism may return only after an explicit comparison shows it
fits the new language contract and representative workloads.

Unselected areas of the replacement remain open design decisions. Legacy
architecture and task queues remain historical evidence only, not
implementation requirements. Keep project-authored documentation in English
and label historical implementation evidence clearly.

Dated runtime records describe their own owner and evidence. Use
[the source-state reference](docs/design/vj-current-state-2026-10-02.md) before
applying a Rust or C++ coverage statement to the current task. Performance and
completion claims require results for the exact implementation and workload.

## Legacy Build Commands

These commands operate the current product while the replacement is designed.
They do not select its build system or implementation language.

## Terminal Command Rules

- Do not truncate command output with pipes like `| head -30`.
- Do not redirect stderr with `2>&1` - let errors display naturally.
- Run commands directly and process full output.
- If output is very large, summarize results in the response instead of truncating command execution.

```bash
# Basic build (debug mode)
scripts/maintenance/vj_build.sh
# OR
make build

# Release builds
make release              # Fast release build
make release-safe         # Release with safety checks

# Cross-platform builds
make release-all          # All platforms
make release-linux        # Linux x86_64
make release-linux-arm    # Linux ARM64
make release-windows      # Windows x86_64
make release-macos        # macOS x86_64
make release-macos-arm    # macOS ARM64

# Clean build artifacts
make clean
```

## Legacy Test Commands

These commands validate the current product; they do not establish replacement
correctness or parity.

```bash
# Run all tests
scripts/maintenance/vj_build.sh test
# OR
make test

# Run specific test categories
scripts/maintenance/vj_build.sh test-unit
scripts/maintenance/vj_build.sh test-integration
```

## Lint Commands

```bash
# Run all linters
./scripts/quality/lint.sh
# OR
make lint

# Individual linters
./scripts/quality/lint.sh build          # Zig build check
./scripts/quality/lint.sh tidy           # clang-tidy
./scripts/quality/lint.sh cppcheck       # cppcheck
./scripts/quality/lint.sh quick          # Quick pattern checks
```

## Other Useful Commands

```bash
# Run REPL through the resource-guarded build entrypoint
scripts/maintenance/vj_build.sh run

# Run with file
$VJ_ARTIFACT_ROOT/bin/vj run program.vj

# Show tokens
$VJ_ARTIFACT_ROOT/bin/vj lex program.vj

# Debug mode
$VJ_ARTIFACT_ROOT/bin/vj debug program.vj

# Format code (Zig files)
make format

# Run benchmarks
make benchmark
make bench-lexer
make bench-parser
```

## Legacy High-Level Architecture

The diagram below describes the existing implementation only. It is not a
proposal or target pipeline.

### Compilation Pipeline

```
Source Code (.vj)
       ↓
   ┌─────────────┐
   │    Lexer    │  Tokenization
   └─────────────┘
       ↓ Tokens
   ┌─────────────┐
   │   Parser    │  AST Generation (LL(*) only)
   └─────────────┘
       ↓ AST
   ┌─────────────┐
   │  Semantic   │  Type Checking, Name Resolution
   │  Analyzer   │
   └─────────────┘
       ↓ Annotated AST
   ┌─────────────┐
   │ IR Builder  │  Intermediate Representation
   └─────────────┘
       ↓ IR
   ┌─────────────┐
   │ Optimizer   │  Various optimization passes
   └─────────────┘
       ↓ Optimized IR
   ┌─────────────┐
   │Code Generator│ Bytecode/Native Code
   └─────────────┘
       ↓
   ┌─────────────┐
   │     VM      │  Interpreter/JIT
   └─────────────┘
```

### Key Architectural Components

**Parser (`src/parser/`)**: Uses one grammar-driven **LL(*)** parser for every
product entry point. The bridge, compiler tools, REPL, diagnostics, formatter,
LSP, debugger, and doc generation all share this contract. Key files:
- `llstar_parser.cpp` - LL(*) parser with recovery and adaptive prediction
- `grammar.cpp` and `vj_grammar*.cpp` - grammar and semantic actions
- `dfa_state.cpp` - DFA prediction support
- `memo_table.cpp` - memoization support
- `parser_bridge.cpp` - sole product parser bridge

**Semantic Analyzer (`src/semantic/`)**: Type checking with gradual typing, name resolution, type inference.

**Code Generator (`src/codegen/`)**: 15+ optimization passes including constant folding, DCE, inlining, loop optimizations, tail call optimization.

**VM (`src/vm/`)**: Stack-based bytecode interpreter with JIT compilation support, tiered compilation, OSR, and deoptimization.

**Runtime (`src/runtime/`)**: Generational GC, FFI, memory management.

## Existing Implementation and VJ Source Conventions

Apply these conventions only when modifying the existing implementation. The
replacement language and repository may define different conventions.

- **Indentation**: 4 spaces for C/H files; match surrounding style for C++ files
- **Line endings**: LF
- **C++ Standard**: C++20 for `src/**/*.cpp` ( `-fno-exceptions` )
- **C++ headers**: C++20 embedding headers live under `include/vj/**/*.hpp`; selected C-linkage boundaries remain implementation-specific. Verify each API's linkage and compatibility contract directly. Do not add project-owned `.c` under `src/`.
- **Implementation-code naming**: for C/C++/Zig/shell and other repository implementation code, keep existing project conventions unless a local owner file says otherwise
- **VJ source naming**: VJ-facing source is `camelCase`-first, not `snake_case`
  - `.vj` files: `lowerCamelCase.vj`
  - VJ functions: `lowerCamelCase`
  - VJ variables and fields: `lowerCamelCase`
  - VJ modules/imported names: `lowerCamelCase`
  - VJ types/structs: `PascalCase`
  - Do not introduce new `snake_case` VJ APIs, VJ filenames, VJ examples, or VJ docs snippets unless the file is an explicitly documented historical fixture
- **Macros**: `UPPER_CASE`
- **Compiler flags**: `-Wall -Wextra -Wpedantic`

## File Organization Guidelines

**Root directory should remain clean** - only essential files:
- `README.md` - Project overview
- `AGENTS.md` - This file (Codex guidance)
- `Makefile` - Build configuration
- `build.zig` - Zig build system
- `vj.json` - Replacement workspace manifest
- `LICENSE` - License file

**Place test files in appropriate locations:**
- Source test files → `tests/unit/`, `tests/integration/`, `tests/misc/`
- Debug test files → `tests/debug/`
- Generated test executables → `$VJ_ARTIFACT_ROOT/bin/` (via build system)

**Place documentation in appropriate locations:**
- Design docs → `docs/design/`
- Completed task/phase summaries → `docs/completed/`
- Planning docs → `docs/plan/`
- Architecture docs → `docs/`

**Place scripts in:**
- `scripts/` - Shell scripts (install, lint, etc.)

## Key Directories

| Directory | Purpose |
|-----------|---------|
| `src/lexer/` | Lexical analysis |
| `src/parser/` | Syntax analysis (LL(*) only) |
| `src/semantic/` | Type checking, name resolution |
| `src/ir/` | Intermediate representation |
| `src/codegen/` | Bytecode/native code generation |
| `src/vm/` | Bytecode interpreter and JIT |
| `src/runtime/` | GC, memory, FFI |
| `src/stdlib/` | Standard library |
| `src/repl/` | Read-eval-print loop |
| `src/utils/` | Utilities (vector, hashtable, arena) |
| `include/vj/` | Public API headers |
| `tests/` | Test suites |
| `tests/debug/` | Debug test files |
| `tests/misc/` | Miscellaneous test files |
| `benchmarks/` | Performance benchmarks |
| `examples/` | Example VJ programs |
| `docs/` | Design documents |
| `docs/completed/` | Completed task/phase summaries |
| `docs/plan/` | Planning and refactoring documents |
| `docs/stages/` | Historical development records |
| `scripts/` | Build, install, and lint scripts |
| `tools/` | Development tools and utilities |

## Documentation

- `README.md` - Project overview
- [Current source state](docs/design/vj-current-state-2026-10-02.md) - Implementation owners and evidence limits
- `docs/design/` - Detailed design documents
- `docs/stages/` - Historical stage records, not current priorities
- Component READMEs in most source directories

### Documentation language and quality

- All project-authored documentation must be written in clear, idiomatic English. This applies to headings, prose, tables, captions, comments, changelogs, plans, research, and examples intended to explain behavior. Do not create bilingual documentation or use non-English prose.
- Retain non-English literals only when they are the subject of a test, API contract, or exact user-facing product copy. Keep the surrounding explanation in English and make the literal's purpose clear.
- Keep claims tied to current source or reproducible evidence. Mark proposals, historical findings, and unverified assumptions explicitly, and do not present a plan or diagnostic sample as an implemented or measured result.
- Vendored and third-party documentation is not project-authored; do not translate or modify it as part of this rule.

## Retired implementation queues

All former grammar-contract, workflow-language, Stage 9, Stage 11, foundation,
and standard-library queues are inactive during the greenfield redesign. Their
remaining task descriptions and checkboxes document the retired implementation;
they do not define current work or acceptance gates. Do not continue or close
those queues as a proxy for replacing the language. Establish the replacement
work order through measured workload evidence and explicit architecture
decisions before implementation.

## Root-cause principle

Fix defects in their owning design or implementation. Do not add compatibility
shims, alternate selectors, benchmark-only paths, or workaround code to make a
legacy design appear to satisfy the replacement contract.

## Performance evidence lifecycle

Raw benchmark reports, logs, commands, input identities, and diagnostic records
are evidence, not rebuildable cache. Write them directly to a unique directory
under `docs/plan/evidence/`, independently of generated binaries and build caches.
Authenticate each completed acquisition and retain failures before releasing its
generated product storage. Do not keep the only copy of these records in
`zig-out`, `.cache`, `.zig-cache`, or temporary build directories.

No running process or open handle proves only that files are not currently open;
it does not prove an experiment is archived or its retained products are no longer
needed. Before removing performance output, inspect its acquisition state and
evidence archive. Preserve unarchived reports and their provenance, verify copied
bytes, and release generated products only after their experiment owner no longer
needs them. If products are rebuilt after removal, record fresh binary identities;
do not attribute the old hashes or missing reports to the rebuilt generation.

## Historical issue records

Resolved-issue notes, workflow status markers, stage queues, and old acceptance
commands remain in the repository as records of the legacy implementation.
They are not an active replacement backlog or a statement of target semantics.
