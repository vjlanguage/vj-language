# Stage 6: Advanced Features & Tooling

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical stage record.** This document preserves pre-C++20-convergence planning and evidence. It does not define current source paths, grammar status, product priority, or release scope; use the current product and grammar authorities instead.

## Overview
Implement advanced language features, developer tools, module system, and ecosystem infrastructure to make vjlanguage production-ready.

## Duration
Estimated: 10-14 weeks

## Implementation Goals

### Primary Goals
- [x] Implement module system
- [x] Build package manager
- [x] Create IDE/editor support (VS Code complete, others pending)
- [x] Add advanced language features
- [x] Build comprehensive tooling
- [x] Establish ecosystem infrastructure

### Secondary Goals
- [x] Create language server protocol (LSP)
- [x] Build debugger interface
- [x] Implement formatter ✅ 67/67 tests
- [x] Add linting tools

## Jobs & Tasks

### 1. Module System
**Priority: Critical** ✅ COMPLETED
- [x] Design module architecture
- [x] Implement module declaration syntax
- [x] Create import/export system
- [x] Support module resolution
- [x] Handle circular dependencies
- [x] Implement module caching
- [x] Support nested modules
- [x] Create module documentation
- [x] Write module system tests

### 2. Package Manager
**Priority: Critical** ✅ COMPLETED
- [x] Design package manifest format (JSON/TOML)
- [x] Implement dependency resolution
- [x] Create package installation
- [x] Support version constraints
- [x] Implement package registry client
- [x] Add dependency locking
- [x] Support private packages
- [x] Create package publishing tools
- [x] Handle transitive dependencies
- [x] Write package manager tests

### 3. Build System
**Priority: High** ✅ COMPLETED
- [x] Design build configuration
- [x] Implement incremental compilation
- [x] Support build targets (debug/release)
- [x] Create build cache
- [x] Support parallel compilation
- [x] Implement build scripts
- [x] Add build hooks
- [x] Create build optimization
- [x] Write build system tests

### 4. Language Server Protocol (LSP)
**Priority: High** ✅ COMPLETED
- [x] Implement LSP server
- [x] Add code completion
- [x] Implement go-to-definition
- [x] Add find references
- [x] Implement hover information
- [x] Add signature help
- [x] Implement diagnostics
- [x] Support document symbols
- [x] Add workspace symbols
- [x] Implement code actions (quick fixes)
- [x] Support formatting
- [x] Write LSP tests

### 5. IDE/Editor Integration
**Priority: High** ✅ COMPLETE
- [x] Create VSCode extension
- [x] Implement syntax highlighting
- [x] Add code snippets
- [x] Create debug adapter
  - [x] Phase 1: MVP Debug Adapter
    - [x] Implement DAP session handler
    - [x] Add launch configuration support
    - [x] Implement line breakpoints
    - [x] Add step over/in/out execution
    - [x] Implement stack trace viewing
    - [x] Add variable inspection (locals/globals)
    - [x] Implement mock debug mode (fallback)
    - [x] Register debugger in package.json
  - [x] Phase 2: VJ Runtime Integration
    - [x] Add `--debug` flag to VJ CLI
    - [x] Create debug server in C (JSON over stdio)
    - [x] Bridge debug server to VjDebugger API
    - [x] Test with real VJ programs
  - [x] Phase 3: Enhanced Debugging
    - [x] Implement expression evaluation (Watch panel)
    - [x] Add debug console REPL
    - [x] Support exception breakpoints
    - [x] Add conditional breakpoints
    - [x] Implement hover evaluation
  - [x] Phase 4: Advanced Features
    - [x] Add function breakpoints
    - [x] Implement data breakpoints (watchpoints)
    - [x] Support attach to running process (TCP)
    - [x] Add hot reload support
    - [x] Implement remote debugging (via TCP)
- [x] Document editor setup
- [x] Test editor integrations
  - [x] Phase 1: VS Code Extension Testing ✅ COMPLETED
    - [x] Test syntax highlighting accuracy
    - [x] Test code completion functionality
    - [x] Test go-to-definition navigation
    - [x] Test hover information display
    - [x] Test diagnostics/error reporting
    - [x] Test code formatting
    - [x] Test code snippets insertion
    - [x] Test debug adapter (mock mode)
  - [x] Phase 2: LSP Server Testing ✅ COMPLETED
    - [x] Test LSP initialization/shutdown
    - [x] Test document synchronization
    - [x] Test workspace symbols
    - [x] Test find references
    - [x] Test signature help
    - [x] Test code actions/quick fixes
    - [x] Test multi-file project support
  - [x] Phase 3: Performance & Edge Cases ✅ COMPLETED
    - [x] Test with large files (10k+ lines)
    - [x] Test with many open files
    - [x] Test rapid editing/typing
    - [x] Test memory usage over time
    - [x] Test error recovery scenarios
    - [x] Document known limitations

### 6. Advanced Language Features
**Priority: High**
- [x] Implement generics/templates ✅ COMPLETED
  - [x] Phase 1: AST & Parser
    - [x] Add ASTType node for structured type expressions
    - [x] Add ASTTypeParam for type parameter declarations
    - [x] Extend ASTFuncDecl with type_params
    - [x] Extend ASTStructDecl with type_params
    - [x] Parse `<T, U>` type parameter syntax
    - [x] Parse applied types `List<int>`
    - [x] Handle `<` disambiguation (compare vs generic)
    - [x] Support generic methods on structs
  - [x] Phase 2: Type System
    - [x] Implement type_instantiate() function
    - [x] Add type substitution algorithm
    - [x] Create instantiation cache
    - [x] Update type equality for generics
    - [x] Add default type parameter support `<T = int>`
  - [x] Phase 3: Semantic Analysis
    - [x] Resolve type parameter references
    - [x] Type-check generic function bodies
    - [x] Infer type arguments at call sites (stub)
    - [x] Report generic-specific errors
  - [x] Phase 4: Code Generation
    - [x] Monomorphize generic functions
    - [x] Generate specialized struct layouts
    - [x] Deduplicate identical instantiations
  - [x] Phase 5: Testing & Documentation ✅ COMPLETED
    - [x] Write parser tests
    - [x] Write type system tests
    - [x] Write semantic tests (test_generics_semantic.c)
    - [x] Write integration tests (test_generics_integration.c)
    - [x] Document generic syntax (docs/generics.md)
- [x] Add traits/interfaces
  - [x] Add constraint syntax `<T: Comparable>` (deferred from generics)
- [x] Support pattern matching
- [x] Implement destructuring
- [x] Add operator overloading
- [x] Support property accessors (get/set)
- [x] Remove parser-only decorators/attributes; reserve `@name(...)` for macro calls
- [x] Add compile-time evaluation
- [x] Support macros/metaprogramming
- [x] Write advanced features tests

### 7. Standard Library Expansion
**Priority: High** ✅ COMPLETED
- [x] Implement collections (list, set, map) ✅ 20/20 tests
- [x] Add regex support ✅ 23/23 tests
- [x] Create JSON/XML parsers ✅ JSON 24/24, XML 21/21 tests
- [x] Implement HTTP client/server ✅ 37/37 tests
- [x] Add database connectors ✅ 27/27 tests (SQLite driver, connection pooling)
- [x] Create testing framework ✅ 26/26 tests
- [x] Implement logging library ✅ 31/31 tests
- [x] Add cryptography functions ✅ 42/42 tests
- [x] Create path/filesystem library ✅ 46/46 tests
- [x] Document standard library ✅ docs/stdlib-reference.md
- [x] Write library tests ✅ 145/145 stdlib tests passing

### 8. Code Formatter (only vscode)
**Priority: Medium** ✅ COMPLETED
- [x] Design formatting rules (only vscode)
- [x] Implement AST-based formatter (only vscode)
- [x] Support configuration file (only vscode)
- [x] Add CLI interface 
- [x] Integrate with editors (only vscode)
- [x] Support format-on-save (only vscode)
- [x] Create formatting benchmarks (only vscode) ✅ All thresholds pass
- [x] Write formatter tests (only vscode) ✅ 67/67 tests passing
### 9. Linter (only vscode)
**Priority: Medium** ✅ COMPLETED
- [x] Design linting rules
- [x] Implement common checks (unused variables, dead code)
- [x] Add style checks
- [x] Create custom rule API
- [x] Support rule configuration
- [x] Add auto-fix capabilities
- [x] Integrate with build system
- [x] Document linting rules
- [x] Write linter tests

### 10. Documentation Generator
**Priority: Medium** ✅ COMPLETED
- [x] Design doc comment syntax
- [x] Implement doc parser
- [x] Create HTML generator
- [x] Support Markdown output
- [x] Generate API documentation
- [x] Add examples in docs
- [x] Create search functionality
- [x] Support custom themes
- [x] Write doc generator tests ✅ 19/19 tests passing

### 11. Testing Framework
**Priority: Medium** ✅ COMPLETED
- [x] Design test discovery around `test*`, lifecycle, and `benchmark*` function names
- [x] Implement test runner (vj_test_runner_create/run/discover)
- [x] Add assertion library (VJ_ASSERT_*, VJ_EXPECT_*)
- [x] Support mocking (vj_mock_create, vj_mock_expect)
- [x] Implement code coverage (VjCoverageContext, HTML/LCOV/JSON export)
- [x] Add benchmark support through `benchmark*` function discovery
- [x] Create test reporting (text, JSON, JUnit XML, TAP, Markdown)
- [x] Support parallel test execution (VjTestRunnerConfig.parallel)
- [x] Write testing framework tests ✅ 23/23 tests passing (test-test-runner)

### 12. Debugger
**Priority: Medium** ✅ COMPLETED (Covered by Section 5 Debug Adapter)
- [x] Implement debug information generation (BCDebugInfo in include/vj/bytecode.hpp)
- [x] Create debugger interface (VjDebugger in include/vj/vm_debug.hpp, 816 lines)
- [x] Add breakpoint support (line, function, conditional, watchpoints in vm_debug.c)
- [x] Implement step execution (step_into, step_over, step_out in vm_debug.c)
- [x] Support variable inspection (VjVarInfo - locals, upvalues, globals, arguments)
- [x] Add watch expressions (expression evaluation via debug server)
- [x] Create stack trace viewing (VjStackTrace, vj_debugger_get_stack_trace)
- [x] Support remote debugging (TCP mode in debug_server.c, attach support)
- [x] Write debugger tests ✅ tests/vm/test_vm_debug.c (825 lines, all passing)

### 13. REPL Enhancements ✅ COMPLETED
**Priority: Low**
- [x] Add multi-line editing ✅ linenoise integration with bracket/string detection
- [x] Implement history ✅ Persistent history with ~/.vj_history, arrow key navigation
- [x] Add auto-completion ✅ Keywords, builtins, commands, user identifiers, files
- [x] Support syntax highlighting ✅ Real-time hints/suggestions during input
- [x] Add help system ✅ Comprehensive help for keywords, operators, types, functions
- [x] Create save/load session ✅ JSON-based session save/load with replay
- [x] Support magic commands ✅ :type, :ast, :ir, :time, :mem, :dump, :paste, :load, :save
- [x] Write REPL tests ✅ tests/test_repl.c (27 tests, all passing)

**Implementation Summary:**
- `include/vj/linenoise.hpp` - Line editing library header (97 lines)
- `src/repl/linenoise.c` - Full linenoise implementation (~780 lines)
- `include/vj/repl.hpp` - Enhanced REPL API (400+ lines)
- `src/repl/repl.c` - Core REPL with linenoise integration (~950 lines)
- `src/repl/repl_completion.c` - Auto-completion engine (~300 lines)
- `src/repl/repl_highlight.c` - Syntax hints and suggestions (~340 lines)
- `src/repl/repl_help.c` - Comprehensive help system (~280 lines)
- `src/repl/repl_session.c` - Session save/load (~300 lines)
- `src/repl/repl_magic.c` - Magic commands (~600 lines)
- `tests/test_repl.c` - Test suite (27 tests, 540+ lines)

### 14. Cross-Platform Support ( use zig build ) ✅
**Priority: Medium** - COMPLETED
- [x] Ensure Linux support
- [x] Ensure macOS support
- [x] Ensure Windows support
- [x] Test on different architectures (x86, ARM)
- [x] Create platform-specific builds
- [x] Document platform differences
- [x] Write cross-platform tests

**Files Created:**
- `include/vj/platform.hpp` - Platform abstraction header (~440 lines)
- `src/platform/platform.c` - Platform implementation (~750 lines)
- `docs/cross-platform.md` - Cross-platform documentation
- `tests/test_platform.c` - Platform tests (32 tests)

**Features:**
- OS detection: Windows, macOS, Linux, BSD, POSIX
- Architecture detection: x86_64, ARM64, x86, ARM, RISC-V
- Cross-compilation targets: linux-x86_64, linux-aarch64, windows-x86_64, macos-x86_64, macos-aarch64
- Build commands: `zig build release-all`, `zig build release-<platform>`
- Platform APIs: timing, threading (mutex/rwlock/condvar), sockets, filesystem, terminal

## Success Criteria

✅ **Module System**
- Clean and intuitive module syntax
- Fast module resolution
- Proper dependency handling
- Works with package manager

✅ **Tooling Quality**
- LSP works smoothly in major editors
- Formatter produces consistent output
- Linter catches common issues
- Documentation is comprehensive

✅ **Developer Experience**
- Easy to start new projects
- Fast compilation times
- Good error messages
- Rich ecosystem

## Deliverables

1. **Core Systems**
   - Module system
   - Package manager
   - Build system

2. **Developer Tools**
   - Language server
   - Code formatter
   - Linter
   - Documentation generator
   - Testing framework
   - Debugger

3. **Editor Support**
   - VSCode extension
   - Vim plugin
   - IntelliJ plugin
   - Other editor support

4. **Standard Library**
   - Expanded standard library
   - Comprehensive documentation
   - Example code

5. **Documentation**
   - Language specification
   - Standard library reference
   - Tooling guides
   - Editor setup guides
   - Best practices guide

6. **Tests**
   - Tool tests (400+ cases)
   - Integration tests
   - Cross-platform tests
   - End-to-end tests

## Dependencies & Prerequisites

### Completed in Previous Stages
- Complete language implementation
- Runtime system
- Code generation

### Required Knowledge
- Language server protocol
- Package management systems
- IDE plugin development
- Cross-platform development

## Risks & Mitigations

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| LSP complexity | High | Medium | Start with basic features, iterate |
| Package manager security | Medium | High | Implement checksums, code signing |
| Cross-platform issues | Medium | Medium | Test on all platforms regularly |
| Tool performance | Medium | Medium | Profile and optimize |

## Notes

- Study existing package managers (npm, cargo, pip)
- Follow LSP specification closely
- Keep tooling fast and responsive
- Focus on developer experience
- Build community around the language

## Next Stage Preview

Stage 7 will focus on:
- Performance optimization
- Native compilation
- Ecosystem growth
- Community building
- Production readiness
