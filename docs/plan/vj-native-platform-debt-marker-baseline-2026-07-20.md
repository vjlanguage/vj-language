# VJ Native Platform Core Debt-Marker Baseline

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-20  
**Owner:** `vj-native-platform-product-audit-plan-2026-07-18.md`  
**Status:** Active classification baseline. This file supplies evidence and
ordering for Phase C; it does not independently promote any product claim.

## Why this baseline exists

The native-platform audit recorded `32` core implementation files with explicit
debt markers, but did not retain the original file list. A current literal scan
of `src/` and `include/` finds `45` files because it also matches intentional
diagnostic text, bytecode backpatch slots, HTML `placeholder` attributes, API
documentation, and compatibility-boundary text. Treating every literal match as
a product defect would create false release blockers.

This is a reconstructed, reproducible `32`-file source baseline. It preserves
the original audit size while documenting the excluded non-debt matches. It is
not evidence that any listed marker is safe or closed.

## Reproduction boundary

Start from the source-only literal candidate set:

```bash
rg -l -i '\\b(placeholder|stub|not implemented)\\b' src --glob '!src/vendor/**' | sort
```

The source-only candidate set contains `41` files. The following nine files
are explicitly excluded because their matched text is not an unfinished product
capability:

| Excluded file | Reason |
| --- | --- |
| `src/codegen/backend.cpp` | Error-enum display string only. |
| `src/codegen/bytecode_emitter.cpp` | Deliberate bytecode offset/function-table backpatch positions. |
| `src/codegen/bytecode_serial.cpp` | Deliberate header checksum and file-size backpatch positions. |
| `src/codegen/llvm_backend.cpp` | Opaque field identifiers named `placeholder`; not an unimplemented backend path. |
| `src/docgen/docgen_html.cpp` | HTML input `placeholder` attribute. |
| `src/ir/ir_builder.cpp` | Historical/recovery comments; no standalone unimplemented feature claim. |
| `src/package/vjpm.cpp` | Explicit Beta-only package-product boundary and fail-closed diagnostic text. |
| `src/stdlib/stdlib.cpp` | Compatibility initialization no-op retained by the existing initialization contract. |
| `src/stdlib/string_lib.cpp` | Literal-template substitution terminology. |

Public-header matches are not included in this implementation-file count. They
remain subject to public-ABI review when a related implementation item is
classified.

## Controlled 32-file inventory

`Priority` means the required audit order, not a claim that the marker is live.
`State` remains `unclassified` until the named product path and focused proof
are recorded. A marker can become only `fixed`, `intentional/internal`,
`excluded-publicly`, or `release-blocker`; unsupported live behavior must fail
explicitly and cannot be hidden behind a fallback.

| ID | File | Marker surface | Priority | State | Required proof |
| --- | --- | --- | --- | --- | --- |
| NPD-001 | `src/stdlib/db_sqlite.cpp` | custom SQLite function registration | P1 | fixed | Scalar and aggregate registration through SQLite-owned lifecycle adapters, value conversion, and focused execution evidence. |
| NPD-002 | `src/stdlib/http.cpp` | HTTP helper returns `Not implemented` | P1 | excluded-publicly | Removed the uncalled mock C client ABI; real VJ HTTP remains owned by `std.net`/`std.http` and its runtime backend. HTTP unit coverage, live VJ HTTP regression, and the full build passed. |
| NPD-003 | `src/runtime/vj_native_runtime.cpp` | native std/net operations fail `not implemented` | P0 | fixed | Removed unsupported operations from the public contract and proved the remaining native `std.net` contract. |
| NPD-004 | `src/tools/test_runner.cpp` | lifecycle hooks marked stub | P1 | excluded-publicly | VJ lifecycle API removal, formal `vj test` contract evidence, and release-stage exclusion proof. |
| NPD-005 | `src/tools/test_cli.cpp` | watch mode marked stub | P2 | excluded-publicly | Removed the uncalled C test-watch CLI surface, including its help, parser state, and stub entry point. The real `vj test --help` exposes no watch option, and the full build passed. |
| NPD-006 | `src/codegen/linker_diagnostics.cpp` | symbol/resolution/inclusion diagnostics placeholders | P1 | excluded-publicly | Real LLD failure diagnostics remain supported; synthetic trace/dump APIs are excluded. |
| NPD-007 | `src/codegen/linker_symbols.cpp` | native-link symbol collection placeholder | P1 | fixed | Removed the uncalled duplicate symbol-resolution subsystem; LLD is the sole native-link resolution owner. |
| NPD-008 | `src/codegen/native.cpp` | unsupported architecture emits placeholder bytes | P0 | fixed | Unsupported targets reject without output; formal release targets use LLVM output. |
| NPD-009 | `src/codegen/object_file_ar.cpp` | archive member placeholder | P2 | fixed | Removed the uncalled, incomplete archive-inspection ABI; LLD remains the native archive owner. |
| NPD-010 | `src/codegen/optimizer.cpp` | declared passes report not implemented | P2 | fixed | Default levels schedule only wired passes; unavailable pass requests now fail explicitly. |
| NPD-011 | `src/codegen/partial_eval.cpp` | specialization not implemented | P2 | fixed | Removed the uncalled partial-evaluation prototype and its incomplete public ABI. |
| NPD-012 | `src/codegen/wasm_optimizer.cpp` | optimizer transforms return placeholder false | P2 | fixed | Removed the unconnected WASM optimizer prototype and its incomplete public ABI. |
| NPD-013 | `src/ir/calling_convention.cpp` | calling-convention branch returns `Not implemented` | P1 | fixed | Removed the unconnected pseudo-ABI layer; target ABI ownership remains with native backend/FFI. |
| NPD-014 | `src/ir/ir_serial.cpp` | text-format stub implementation | P2 | fixed | Retained only supported diagnostic IR emission; removed incomplete persistence and parsing ABI. |
| NPD-015 | `src/parser/expression.cpp` | reserved `typeof/new/delete/instanceof` rejected | P1 | intentional/internal | The executable language contract deliberately reserves and rejects these expression forms; the legacy recursive parser matches the public reference. |
| NPD-016 | `src/parser/llstar_parser.cpp` | LL(*) reserved-operator rejection | P1 | intentional/internal | The active LL(*) parser enforces the same reserved-expression contract as NPD-015, with grammar-gate evidence. |
| NPD-017 | `src/parser/ast.cpp` | struct AST display says not implemented | P2 | fixed | `DECL_STRUCT` debug printing now reports generic parameters, fields/defaults, methods, and accessors recursively. AST visitor coverage and the full build passed. |
| NPD-018 | `src/parser/ast_compare.cpp` | node-kind comparisons not implemented | P2 | fixed | Expression, statement, declaration, type, and pattern comparator switches cover every defined kind and reject unknown values explicitly. AST comparison coverage and the full build passed. |
| NPD-019 | `src/parser/ast_interop.cpp` | future C interop bridge placeholder | P2 | excluded-publicly | Removed the empty bridge translation unit and its build/docs/policy references. `include/vj/ast.hpp` plus `src/parser/ast.cpp` directly own the stable AST C ABI. AST clone coverage and the full build passed. |
| NPD-020 | `src/parser/lookahead_dfa.cpp` | DFA construction phase stubs | P1 | fixed | Removed the uncalled generic DFA/LL(1) prototype and its false public API; active LL(*) adaptive prediction remains the sole owner. |
| NPD-021 | `src/repl/repl.cpp` | AST toggle placeholder | P2 | fixed | `:ast` controls the existing AST visualization path and now reports its real state. REPL command coverage and the full build passed. |
| NPD-022 | `src/runtime/ffi.cpp` | simplified FFI placeholder | P1 | fixed | Bounded direct-call ABI matrix, scalar value-conversion contract, dynamic-library proof, and no fabricated callback API. |
| NPD-023 | `src/semantic/semantic_analyzer.cpp` | Pass 1 forward alias body | P1 | fixed | Pass 1 forward declaration plus Pass 2 body/constraint/default resolution, parser/semantic coverage, and real cross-module VM execution proof. |
| NPD-024 | `src/stdlib/collections.cpp` | no-VM collection stub | P2 | excluded-publicly | Removed the unconfigured duplicate VM registration ABI and its false no-VM return path. `collections.cpp` owns standalone C collections; `vm_stdlib_collections.cpp` owns VM registration. Collection/VM coverage and the full build passed. |
| NPD-025 | `src/vm/fast_interp.cpp` | fast interpreter placeholder branch | P1 | fixed | Removed the uncalled experimental FastVM with incomplete call execution; the supported main interpreter remains verified. |
| NPD-026 | `src/vm/jit.cpp` | JIT emitter placeholder | P1 | fixed | Removed the unusable JIT product path; VM execution remains owned by the verified bytecode interpreter. |
| NPD-027 | `src/vm/jit_optimized.cpp` | optimized JIT placeholder paths | P1 | fixed | Removed the unconnected optimized-JIT/deoptimization layer with the baseline JIT boundary. |
| NPD-028 | `src/vm/net_backend_libhv.cpp` | WebSocket thin stub | P1 | fixed | Corrected the stale delegation contract: HTTP uses libhv, while the selected platform WebSocket backend owns `ws://`; unsupported `wss://` now fails explicitly. |
| NPD-029 | `src/vm/osr.cpp` | OSR register/frame recovery stubs | P1 | fixed | Removed OSR because no VM-frame transition or state-recovery contract existed. |
| NPD-030 | `src/vm/tier_manager.cpp` | LLVM compilation stub | P1 | fixed | Removed tier scheduling and speculative compilation tied to the removed JIT path; LLVM remains the AOT backend. |
| NPD-031 | `src/vm/vm.cpp` | VM execution placeholder comment | P2 | fixed | `vj_vm_run` owns VM state/dispatch and delegates the bytecode loop to `interpreter.cpp`. VM coverage and the full build passed. |
| NPD-032 | `src/vm/vm_debug.cpp` | debug-info-dependent placeholder | P1 | intentional/internal | `BCDebugInfo` owns function-local metadata, not a source-location table; the public debugger ABI explicitly reports file/line only when available. VM debugger coverage passed breakpoint, frame, local, relative-PC, profiling, and control contracts. |

## Required completion order

1. Classify `NPD-003`, `NPD-008`, then `NPD-006..008` against the shipped
   native-build and runtime paths.
2. Classify the JIT/OSR group `NPD-025..030` with real execution evidence.
3. Classify test lifecycle `NPD-004`, then parser/language entries
   `NPD-015..016,020` without changing grammar-task authority. All three are
   classified.
4. Classify the remaining P1 rows, then P2 rows.

No row may be marked closed merely because its source comment disappears.
Each conclusion must name the supported public surface, the implementation
owner, a focused execution or rejection proof, and any release-claim wording
changed as a consequence.

## NPD-018 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** AST expression, statement, and declaration comparators
  retained defensive default branches that reported their node kind as "not
  implemented", despite every currently defined enum member already having a
  structural comparison branch. Type and pattern comparators also lacked a
  corresponding default rejection branch.
- **Upstream cause:** AST enums and their comparator switches had evolved
  independently, leaving a stale implementation-status message instead of an
  explicit unknown-kind contract.
- **Resolution:** retained complete structural comparison for all defined
  expression, statement, declaration, type, and pattern kinds; renamed the
  three defensive branches to unknown-kind rejection and added the missing
  type/pattern rejection branches. No VJ language syntax or public AST shape
  changed.
- **Observed verification (2026-07-20):** enum/switch and clone coverage audit
  found all `25` expression, `15` statement, and `12` declaration kinds have
  comparator branches matching clone ownership. `zig build test-ast-compare`
  passed `42/42`, and `zig build` passed with LLVM `18.1.8`.

## NPD-019 classification evidence (2026-07-20)

**Classification:** `excluded-publicly`.

- **Direct cause:** `src/parser/ast_interop.cpp` was an empty `extern "C"`
  translation unit compiled into AST tooling without exporting a bridge symbol,
  declaring a public API, or serving a caller.
- **Upstream cause:** the C++ migration retained a planned future bridge as a
  current build input, which made it appear to be a supported ABI owner even
  though `include/vj/ast.hpp` already exposes the AST C ABI directly.
- **Resolution:** removed the empty source from AST tooling, the active interop
  inventory, parser architecture docs, and C++ ownership-policy registry.
  `include/vj/ast.hpp` and `src/parser/ast.cpp` remain the sole public ABI and
  implementation owners; no unsupported future bridge is advertised.
- **Observed verification (2026-07-20):** `zig build test-ast-clone` passed
  `40/40`, and `zig build` passed with LLVM `18.1.8`.

## NPD-021 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** the `:ast` REPL command toggled `show_ast`, while its status
  output still claimed the feature was not implemented.
- **Upstream cause:** AST visualization was added to `repl_execute` without
  synchronizing the older command-status text and without a command-level
  toggle regression.
- **Resolution:** `:ast` now reports its actual on/off state, and focused REPL
  coverage verifies explicit `on`, explicit `off`, and no-argument toggling.
  When enabled, the established `repl_execute` AST visualization path emits
  the parsed program before semantic analysis.
- **Observed verification (2026-07-20):** `zig build test-repl` passed `28/28`,
  including the AST-toggle regression, and `zig build` passed with LLVM
  `18.1.8`.

## NPD-024 classification evidence (2026-07-20)

**Classification:** `excluded-publicly`.

- **Direct cause:** `collections.cpp` exposed a second
  `vj_stdlib_register_collections` API that returned `false` whenever
  `VJ_WITH_VM` was absent; no build path defines that macro.
- **Upstream cause:** standalone `VjList`/`VjSet`/`VjMap` C containers and the
  real VM native-registration layer evolved independently, leaving a
  configuration-gated duplicate registration ABI with no caller.
- **Resolution:** removed the duplicate declaration and conditional
  registration/stub implementation. `collections.cpp` remains the standalone
  C collection owner; `src/vm/vm_stdlib_collections.cpp` remains the sole VM
  registration owner. The focused test target also now links its real
  `workflow_ir.cpp` dependency required by `src/ir/ir.cpp`.
- **Observed verification (2026-07-20):** `zig build test-collections` passed
  `20/20`, `zig build test-vm` passed `58/58`, and `zig build` passed with LLVM
  `18.1.8`.

## NPD-031 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** `vm.cpp` labelled its execution-dispatch section as a
  placeholder even though `vj_vm_run` validates VM state and calls the active
  `vj_interpret` bytecode loop.
- **Upstream cause:** an older migration comment treated separation of VM state
  ownership from interpreter-loop ownership as unfinished implementation.
- **Resolution:** the execution section now documents the real boundary:
  `vm.cpp` owns lifecycle/state and dispatch, while `interpreter.cpp` owns the
  bytecode loop. No execution behavior or public VM ABI changed.
- **Observed verification (2026-07-20):** `zig build test-vm` passed `58/58`,
  including bytecode execution, native dispatch, and closure execution; `zig
  build` passed with LLVM `18.1.8`.

## NPD-015 and NPD-016 classification evidence (2026-07-20)

**Classification:** `intentional/internal`.

- **Direct cause:** both the legacy recursive expression parser and the active
  LL(*) parser reject executable `typeof`, `instanceof`, `new`, and `delete`
  expression forms. `new` and `delete` remain permitted only as contextual
  member/function names, not as operators.
- **Upstream cause:** these spellings have lexer/parser reservation but no
  semantic, IR, code-generation, or runtime owner. Exposing them as supported
  expressions would be a false language claim.
- **Public contract:** `docs/reference/language-reference.md` and
  `docs/design/grammar.md` declare the forms reserved/rejected. The sole
  grammar-status authority, `vj-language-grammar-contract-audit.md`, has no
  unchecked `VJLANG-GRAMMAR-*` task; its task status is not changed by this
  marker classification.
- **Verification:** `zig build test-vj-grammar-contract` passed: source
  inventory `121` tokens / `83` rules; LL(*) parser `128 total / 256 passed /
  0 failed`; grammar runtime `13 total / 26 passed / 0 failed`.

## NPD-020 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** `lookahead_dfa.cpp` exported a Phase 1 DFA/LL(1) builder
  that always selected alternative zero. It was built and publicly declared,
  but no production parser caller invoked it.
- **Upstream cause:** the active LL(*) parser owns prediction through
  `llstar_predict_alternative()` and `llstar_adaptive_predict()`; the generic
  builder was obsolete scaffolding that falsely suggested a second prediction
  implementation.
- **Resolution:** removed the unused source, public header, prototype-only
  test target, build wiring, and dead `DecisionState` fields. Retained the
  active token stream, memoization, DFA-state utilities, and adaptive parser
  predictor.
- **Verification:** `zig build test-vj-grammar-contract` passed: source
  inventory `121` tokens / `83` rules; LL(*) parser `128 total / 256 passed /
  0 failed`; grammar runtime `13 total / 26 passed / 0 failed`. `zig build`
  also completed successfully.

## NPD-025 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** `fast_interp.cpp` defined a separate opcode and `FastVM`
  model, had no production caller, and left `OP_CALL` as a placeholder rather
  than executing VJ functions.
- **Upstream cause:** the experiment was compiled into the core library and
  exposed through a public header despite not sharing the main VM's bytecode,
  call-frame, or runtime contract.
- **Resolution:** removed the experimental source and public API, removed its
  build toggle, and corrected product/stage documentation to name the supported
  main interpreter only.
- **Verification:** `zig build test-vm` passed `58/58`. The target now stages
  and executes from the same `bin/` plus `lib/vj/` layout used by the portable
  bundle, with explicit `vj_core` and network-backend dependencies.

## NPD-004 classification evidence (2026-07-20)

**Classification:** `excluded-publicly`.

- **Direct cause:** `src/tools/test_runner.cpp` discovers functions named
  `beforeAll`, `beforeEach`, `afterEach`, and `afterAll`, but every lifecycle
  execution loop is empty. The legacy runner therefore provides no lifecycle
  behavior.
- **Upstream cause:** `src/main.cpp` implements the shipped `vj test` command
  by executing each selected VJ file through `vj run`; it does not call this
  runner. `docs/reference/api-reference.md` nevertheless documented a VJ
  `std.testing` module and closure-based lifecycle APIs that no shipped VJ
  module implements. `src/stdlib/testing.cpp` is a separate C/C++ unit-test
  facility and is not a VJ module.
- **Public boundary:** The release manifest publishes only `std` and `express`
  VJ modules and the stable tools `vj`, `vjc`, `vjbuild`, `vjfmt`, and `vjdoc`.
  It does not stage a VJ testing module or a test-runner binary.
- **Resolution:** Removed the fictitious VJ `std.testing` and
  benchmark documentation. The supported VJ test contract remains an
  executable VJ file with `main()` and `assert(...)`, invoked through
  `vj test` or `vj run`.
- **Observed verification (2026-07-20):** `zig build` completed with LLVM
  `18.1.8`. The focused documentation scan found no former positive
  `std.testing` import, registration, or lifecycle-hook signature. With the
  built `$VJ_ARTIFACT_ROOT/bin/vj`, `vj test` returned `0` for a temporary VJ file whose
  `main()` assertion passed and returned `1` for a temporary VJ file whose
  assertion failed. The formal release manifest independently lists only
  `std` and `express` VJ module roots and no test-runner executable.

## NPD-003 classification evidence (2026-07-20)

**Classification:** `fixed` for native parity.

- **Direct cause:** `src/runtime/vj_native_runtime.cpp` exports real
  `not implemented` failures for `serve_dir`, `url_parse`, TCP connect/send/
  receive, TLS initialization/listening, and HTTP-to-HTTPS redirect. Several
  HTTP and WebSocket operations additionally fail when `VJ_USE_LIBHV` is not
  present.
- **Upstream cause:** `stdlib/std/net.vj` and `stdlib/std/http.vj` expose those
  operations as ordinary public functions with success-oriented documentation
  and examples. The native pipeline currently codifies the mismatch by
  expecting `net.createRedirect(...)` to compile, execute, and print the
  `not implemented` error. `build.zig` also compiles the bundled libhv layer
  with `HV_WITHOUT_SSL`, so the TLS documentation cannot be treated as a
  supported release capability.
- **Affected contract:** a user can write legal VJ source that appears to be a
  supported standard-library operation but produces a fabricated failure only
  after native compilation. This violates the native-output truthfulness gate.
- **Required resolution:** choose one coherent product boundary per operation:
  implement it through the bundled native backend with VM/native parity, or
  remove it from public `std.net`/`std.http`, examples, editor completion, and
  semantic builtin exposure. Keeping a public wrapper that intentionally fails
  is not an acceptable compatibility mode.
- **Resolution and observed verification (2026-07-20):** Unsupported public
  operations were removed from `std.net`/`std.http`, examples, editor
  completion, semantic contracts, VM backend registration, and the native
  pipeline expectation. A public-export scan found no `serveDir`, `urlParse`,
  TCP, keepalive, pool, TLS, or redirect operation in those modules. `zig build
  test-native-pipeline` completed with exit code `0`; its 263-case pipeline
  included `native_pipeline_runs_std_net_supported_contract`. The first run
  exposed a separate test-build defect: the target compiled `src/ir/ir.cpp`
  without `src/workflow/ir/workflow_ir.cpp`, leaving workflow IR destruction
  and validation undefined. Adding that owning implementation fixed the link
  graph without weakening any test.
- **Evidence inspected:** `stdlib/std/net.vj`, `stdlib/std/http.vj`,
  `src/runtime/vj_native_runtime.cpp`, `src/vm/network_backend_abi.hpp`,
  `src/semantic/net_mw_builtin_contracts.hpp`, `build.zig`, and
  `tests/codegen/test_native_pipeline.cpp`.

## NPD-008 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause (prior):** the legacy native emitter accepted unsupported
  architectures and unsupported opcodes by emitting placeholder bytes while
  reporting success.
- **Resolution:** unsupported architecture and opcode paths now set a direct
  error and return failure. The formal `vj build` path remains LLVM-backed;
  this legacy API cannot manufacture pseudo-native output if reached by a
  developer or test consumer.
- **Observed verification (2026-07-20):** `zig build test-native` passed
  `25/25`. The added `unsupported_target_fails_without_placeholder_output`
  test creates a minimal public `BCModule` for `VJ_TARGET_WASM`, asserts that
  `vj_native_compile_bytecode` fails, asserts the target-architecture error,
  and asserts that the text section stays zero bytes. The initial test build
  exposed the same workflow-IR dependency omission as the native pipeline;
  `test-native` now links `src/workflow/ir/workflow_ir.cpp` when it compiles
  `src/ir/ir.cpp`.

## NPD-006 classification evidence (2026-07-20)

**Classification:** `excluded-publicly` for synthetic symbol provenance.

- **Direct cause (prior):** `linker_diagnostics_dump_symbols`,
  `linker_diagnostics_trace_symbol`, and `linker_diagnostics_why_included`
  fabricated placeholder reports rather than reflecting real linker state.
- **Upstream cause:** the bundled LLD execution path retains real stderr on
  failure but does not retain the symbol-resolution and archive-inclusion
  provenance needed to produce those reports truthfully.
- **Resolution:** the three legacy C entry points now fail closed and emit no
  synthetic data. Their public native-linker documentation now explicitly
  excludes trace, inclusion, and dump reports. Real failed-link diagnostics
  remain the `NativeLinker` stderr capture propagated through `VjNativeResult`
  to `vj build`.
- **Observed verification (2026-07-20):** `zig build test-linker-diagnostics`
  passed `25/25` and `zig build test-error-handling` passed `33/33`. A minimal
  VJ program built under `PATH=/nonexistent VJ_USE_SYSTEM_LINKER=1` failed
  nonzero and reported `Native compilation failed: Linker failed with exit
  code 127` plus `clang: command not found`; no synthetic symbol report was
  emitted.

## NPD-007 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** `linker_collect_symbols`, `linker_resolve_symbols`,
  `linker_detect_conflicts`, and `linker_validate_inputs` exposed successful
  placeholder behavior while no formal native-link path called them.
- **Upstream cause:** an unfinished in-process symbol-resolution design was
  compiled beside the LLD backend, creating a duplicate, unowned linker
  contract in the public C ABI.
- **Resolution:** removed `src/codegen/linker_symbols.cpp`, its public
  `include/vj/linker_symbols.h` contract, and every formal-build or maintenance
  script reference. `NativeLinker` continues to pass input objects and
  archives to LLD, which is the sole owner of symbol resolution, archive
  member selection, conflict detection, and native-link diagnostics.
- **Observed verification (2026-07-20):** a repository-wide caller scan found
  no caller outside the removed implementation/header. `zig build` passed with
  LLVM `18.1.8`. `$VJ_ARTIFACT_ROOT/bin/vj build examples/demos/hello.vj --emit exe
  -o /tmp/vj-npd007-native-build/hello` succeeded, and the generated native
  executable ran successfully.

## NPD-009 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** the archive-inspection API declared archive extraction and
  symbol lookup, but `archive_extract_member` was never implemented and the
  parser substituted placeholder names for GNU long archive members.
- **Upstream cause:** the uncalled archive parser was compiled beside the LLD
  backend even though `NativeLinker` passes archive paths directly to LLD.
  This created a second, incomplete archive contract with no product owner.
- **Resolution:** removed `src/codegen/object_file_ar.cpp`, archive-only public
  types/functions, format recognition, build and maintenance-script entries,
  the archive pseudo-test, and the misleading native-linker documentation.
  `native_linker_add_archive` remains supported and delegates archive handling
  to LLD.
- **Observed verification (2026-07-20):** a repository-wide scan found no
  remaining archive-inspection ABI or build references. `zig build` passed with
  LLVM `18.1.8`. `$VJ_ARTIFACT_ROOT/bin/vj build examples/demos/hello.vj --emit exe
  -o /tmp/vj-npd009-native-build/hello` succeeded, and the generated native
  executable ran successfully.

## NPD-010 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** the unified optimizer recorded `inline`, `devirtualize`,
  `mem2reg`, `bc-jump-opt`, and `bc-const-pool` as successfully run even when
  no implementation was dispatched. `inline` and unsupported bytecode passes
  were also included in default optimization-level schedules.
- **Upstream cause:** the pass enumeration and default-level configuration
  were allowed to drift from the executable dispatcher, so registration was
  incorrectly treated as implementation evidence.
- **Resolution:** removed unavailable passes from the O3/Os default schedules.
  The unified IR and bytecode dispatchers now reject every unavailable pass
  with a diagnostic instead of returning successful zero-transform execution.
  The performance guide and README now describe only the verified core
  optimizer pipeline. `test-optimizer` now links its real Workflow IR
  dependency rather than relying on an incomplete test build graph.
- **Observed verification (2026-07-20):** `zig build test-optimizer` passed
  `27/27`, including explicit IR `inline` and bytecode `bc-jump-opt` rejection
  regressions. `vj build --help` confirms the current CLI does not expose an
  optimization-level option, so no unsupported `-O3` product contract is
  claimed.

## NPD-011 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** partial evaluation publicly promised function
  specialization, branch elimination, and loop specialization while its
  specialization function returned `nullptr` and its transformation paths
  contained no rewrite implementation.
- **Upstream cause:** an uncalled prototype was compiled and scheduled by the
  unified O3 optimizer, allowing registration to look like a delivered product
  optimization.
- **Resolution:** removed the partial-evaluation implementation, public ABI,
  default O3 scheduling, build and maintenance-script references, and the
  stale Stage 7 completion claim. Explicit `VJ_PASS_PARTIAL_EVAL` requests now
  fail through the unified optimizer's unavailable-pass diagnostic.
- **Observed verification (2026-07-20):** `zig build test-optimizer` passed
  `27/27`, including the explicit partial-evaluation rejection regression;
  `zig build` passed with LLVM `18.1.8`; and a repository-wide product-source
  scan found no remaining partial-evaluation implementation or ABI reference.

## NPD-012 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** the WASM optimizer advertised O2/O3 transforms including
  memory optimization, unused-import/function removal, and inlining, but those
  functions returned `false` without transforming the module. Its tests
  accepted several operations merely not crashing.
- **Upstream cause:** the standalone optimizer was neither called by
  `src/codegen/wasm.cpp` nor by any VJ product path, yet its public ABI and
  documentation claimed it as part of WASM code generation.
- **Resolution:** removed the unconnected optimizer implementation, public
  ABI, pseudo-test target, migration-script references, and product claims.
  The actual WASM backend, its public `wasm.h` contract, and its dedicated
  backend test remain in place.
- **Observed verification (2026-07-20):** `zig build test-wasm` passed `33/33`
  after its test target was corrected to compile the real `src/codegen/wasm.cpp`
  dependency. `zig build` passed with LLVM `18.1.8`; a repository-wide product
  scan found no remaining WASM optimizer implementation or ABI reference.

## NPD-013 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** the public calling-convention API exposed ABI descriptors
  and lowering functions although it did not persist a function convention,
  did not emit lowering IR, and exposed several convention enum values with no
  descriptor at all.
- **Upstream cause:** an isolated descriptor prototype was compiled beside the
  actual native backend, while no compiler, FFI, or codegen path consumed it.
  Its self-referential tests and historical documentation falsely represented
  conceptual analysis as target ABI implementation.
- **Resolution:** removed the unconnected calling-convention source, public
  ABI, build entries, and pseudo-tests. The IR specification now states the
  real ownership boundary: target ABI lowering belongs to the native
  backend/LLVM and a future verified FFI path.
- **Observed verification (2026-07-20):** `zig build test-ir` passed after the
  target's omitted `src/workflow/ir/workflow_ir.cpp` dependency was restored.
  `zig build` passed with LLVM `18.1.8`; a strict non-vendor scan found no
  remaining VJ calling-convention implementation or API reference.

## NPD-014 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** the public IR serialization contract promised binary and
  text roundtrips, parsing, caching, and interchange although deserialization
  only created an empty module and text parsing explicitly returned `not yet
  implemented`.
- **Upstream cause:** the one real consumer, `vjc --emit-ir`, only needed a
  one-way diagnostic listing, but an unfinished persistence prototype was
  exposed as a general IR file format and covered by permissive pseudo-tests.
- **Resolution:** retained only `ir_serialize_text` as a documented diagnostic
  emission API for `vjc --emit-ir`; removed binary reader/writer, parsing,
  persistence, roundtrip ABI, and the corresponding test target. CLI help,
  README, Stage 4 documentation, and the product audit now call this output a
  diagnostic IR listing rather than a portable format.
- **Observed verification (2026-07-20):** `zig build vjc -- --emit-ir
  examples/tutorial/01HelloWorld.vj -o /tmp/vj-npd014.ir` succeeded. The
  generated file begins `; VJ diagnostic IR listing` and contains the `main`
  function listing. A strict non-vendor scan found no removed persistence or
  parser API reference, and `zig build` passed with LLVM `18.1.8`.

## NPD-026, NPD-027, NPD-029, and NPD-030 classification evidence (2026-07-20)

**Classification:** `fixed` by removal from the current product boundary.

- **Direct cause:** the baseline JIT emitter produced native buffers but marked
  every compiled entry `VJ_JIT_ENTRY_UNSUPPORTED`; `vj_jit_execute()` therefore
  always deoptimized rather than executing through a VM-frame ABI. Optimized
  JIT, tiering, speculation, OSR, deoptimization, and compile scheduling all
  depended on that missing execution and state-recovery contract. Native
  codegen also exposed a JIT branch whose compile function always returned
  `false`.
- **Upstream cause:** prototype registration and self-referential tests were
  treated as delivery evidence, although the default VM disabled JIT and its
  nominal execution tests skipped when no JIT instance existed.
- **Resolution:** removed the JIT/OSR source cluster, public C ABI, VM and
  runtime configuration fields, C++ result-wrapper entries, compile-scheduling
  API, tests, benchmarks, and build registrations. The VM now has one runtime
  execution owner, the bytecode interpreter; LLVM/LLD remains the separate
  ahead-of-time native compilation owner.
- **Observed verification (2026-07-20):** a strict non-vendor source/build
  scan found no JIT, OSR, deoptimization, tier-manager, or compile-optimizer
  product references. `zig build test-vm` passed `58/58`; `zig build
  test-cpp20-vm` passed `176/176`; `zig build test-native` passed `25/25`; and
  `zig build` passed with LLVM `18.1.8`.

## NPD-028 classification evidence (2026-07-20)

**Classification:** `fixed`.

- **Direct cause:** `net_backend_libhv.cpp` contained a stale "thin stub"
  comment even though WebSocket ownership is selected independently by
  `build.zig`: uWebSockets on macOS/Linux and libhv WebSocket support on
  Windows. The public `std.net` documentation incorrectly attributed both
  protocols to libhv, and `wss://` was routed to an explicitly no-SSL backend.
- **Upstream cause:** the HTTP and WebSocket implementation files were treated
  as one backend instead of one protocol boundary with a selected backend per
  target. The plugin was also compiled with a different allocator mode from
  core, so a network string could cross a libc/mimalloc free boundary.
- **Resolution:** documented explicit protocol delegation; corrected the VJ
  API to expose `ws://` only and reject `wss://` with an actionable TLS-proxy
  message; and made the portable build default to one libc allocator across
  core and loaded modules. The optional mimalloc build is now clearly local
  experimental work, not a portable-release configuration.
- **Observed verification (2026-07-20):** default `zig build test-vm` passed
  `58/58`, default `zig build` passed with LLVM `18.1.8`, and a real
  `$VJ_ARTIFACT_ROOT/bin/vj run` program importing `std.net` printed `-1` plus
  `WebSocket TLS is not supported; use ws:// behind a TLS-terminating proxy`,
  then completed successfully without an allocator abort.
