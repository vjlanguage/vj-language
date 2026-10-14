# VJ Language TODO List

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

Total: 120 TODOs extracted from src/ (15 Build System + 9 Code Generation items completed)

## Build System (10)
- [x] `src/build/build.c` - ~~Implement JSON parsing for vj.build.json~~ (DONE: using cJSON)
- [x] `src/build/build.c` - ~~Implement JSON serialization~~ (DONE: using cJSON)
- [x] `src/build/build.c` - ~~Implement cache loading from disk~~ (DONE: build_cache_load)
- [x] `src/build/build.c` - ~~Implement cache serialization~~ (DONE: build_cache_save)
- [x] `src/build/build.c` - ~~Implement proper cache entry allocation~~ (DONE: build_cache_update)
- [x] `src/build/build.c` - ~~Implement dependency tracking~~ (DONE: build_graph_add_dependency)
- [x] `src/build/build.c` - ~~Implement topological sort~~ (DONE: build_graph_sort with Kahn's algorithm)
- [x] `src/build/build.c` - ~~Implement source file discovery~~ (DONE: discover_sources_recursive)
- [x] `src/build/build.c` - ~~Implement dependency analysis~~ (DONE: build_system_analyze_dependencies)
- [x] `src/build/build.c` - ~~Implement actual build logic~~ (DONE: build_system_build with full compilation)
- [x] `src/build/build.c` - ~~Remove build artifacts~~ (DONE: build_system_clean)
- [x] `src/build/build.c` - ~~Implement hook registration~~ (DONE: build_system_add_hook with priority)
- [x] `src/build/build.c` - ~~Implement hook removal~~ (DONE: build_system_remove_hook)
- [x] `src/build/build.c` - ~~Implement script execution with timeout~~ (DONE: build_script_run_timeout)
- [x] `src/build/build.c` - ~~Implement proper recursive globbing~~ (DONE: build_glob with ** support)

## Code Generation (22)
- [x] `src/codegen/backend_targets.c:657` - ~~implement (in generated code)~~ (DONE: C code generation for function bodies)
- [x] `src/codegen/bytecode_emitter.c:694` - ~~Type index for BC_A_NEW~~ (DONE: bc_const_add_type for arrays)
- [x] `src/codegen/bytecode_emitter.c:750` - ~~Type index for BC_O_NEW~~ (DONE: bc_const_add_type for structs)
- [x] `src/codegen/bytecode.c:613` - ~~type support for locals~~ (DONE: bc_debug_add_local_typed)
- [x] `src/codegen/escape.c:418` - ~~Full scalar replacement implementation~~ (DONE: replaces GEP-based field accesses with scalar allocas)
- [x] `src/codegen/inline.c:273` - ~~Full inlining implementation~~ (DONE: clones callee blocks, maps params to args, handles returns)
- [x] `src/codegen/loop_opt.c:466` - ~~Create preheader if needed~~ (DONE: create_preheader function)
- [x] `src/codegen/loop_opt.c:582` - ~~Implement full loop unrolling~~ (DONE: full unroll + partial unroll with IV adjustment)
- [x] `src/codegen/loop_opt.c:644` - ~~Full strength reduction implementation~~ (DONE: create_derived_iv replaces IV*const with add chain)
- [x] `src/codegen/monomorph.c:799` - ~~Resolve default type expression~~ (DONE: monomorph_resolve_type_expr handles all type expression kinds)
- [x] `src/codegen/native.c:422` - ~~Implement full IR to native compilation~~ (DONE: emit_ir_instruction with x86_64/ARM64 support)
- [x] `src/codegen/native.c:441` - ~~Compile all functions in module~~ (DONE: iterates functions, handles externals and globals)
- [x] `src/codegen/native.c:451` - ~~Compile bytecode to native code~~ (DONE: translates bytecode ops to x86_64/ARM64)
- [x] `src/codegen/native.c:473` - ~~Write proper ELF/Mach-O/PE object file~~ (DONE: generates ELF64, Mach-O 64, and COFF formats)
- [x] `src/codegen/native.c:501` - ~~Disassemble and print actual instructions~~ (DONE: x86_64/ARM64 disassembler with symbol labels)
- [x] `src/codegen/optimizer.c:376` - ~~Print IR (before optimization)~~ (DONE: uses ir_print_function)
- [x] `src/codegen/optimizer.c:403` - ~~Print IR (after optimization)~~ (DONE: uses ir_print_function)
- [x] `src/codegen/optimizer.c:412` - ~~Iterate over all functions in module~~ (DONE: iterates first_function linked list)
- [x] `src/codegen/pgo.c:810` - ~~Implement profile serialization~~ (DONE: binary format with VJPG header)
- [x] `src/codegen/pgo.c:819` - ~~Implement profile deserialization~~ (DONE: reads VJPG binary format)
- [x] `src/codegen/pgo.c:825` - ~~Scan profile directory and load all profiles~~ (DONE: POSIX/Windows directory scanning)
- [x] `src/codegen/pgo.c:872` - ~~Implement profile merging for combining training runs~~ (DONE: merges function profiles and stats)
- [x] `src/codegen/pgo.c:911` - ~~Implement validation by checking source hash~~ (DONE: hashes module name, bytecode, functions)
- [x] `src/codegen/tail_call.c:164` - ~~Full tail call implementation~~ (DONE: creates param copies, replaces call with jump, removes return)
- [x] `src/codegen/wasm.c:923` - ~~proper function lookup~~ (DONE: looks up function by name in IR module)

## Debug Server (2)
- [x] `src/debug/debug_server.c:610` - ~~Phase 2.1 - Integrate with full compilation pipeline when ready~~ (DONE: lexer → parser → semantic → IR → bytecode)
- [x] `src/debug/debug_server.c:754` - ~~Implement logpoint support~~ (DONE: stores log messages, outputs via DAP output event, supports {var} interpolation)

## Documentation Generator (1)
- [x] `src/docgen/docgen.c:558` - ~~check for default parameter~~ (DONE: added default_expr to ASTParam, extracts default value as string for docs)

## IR (17)
- Historical calling-convention pseudo-lowering was removed July 2026. It did not generate IR or participate in native codegen; target ABI lowering belongs to the native backend and future verified FFI path.
- [x] `src/ir/cfg.c:356` - ~~Implement post-dominator computation~~ (DONE: iterative algorithm from exit blocks using reverse CFG)
- [x] `src/ir/cfg.c:362` - ~~Implement using post-dominator information~~ (DONE: DFS-based check if all paths to exit go through A)
- [x] `src/ir/cfg.c:378` - ~~Implement natural loop detection using back edges~~ (DONE: identifies back edges, finds loop bodies, builds hierarchy)
- [x] `src/ir/cfg.c:478` - ~~Free block resources~~ (DONE: frees instructions, phi arrays, successors/predecessors, name, block itself)
- [x] `src/ir/ir_builder.c:195` - ~~Handle global variables~~ (DONE: creates IR_VALUE_GLOBAL with initializer, adds to module globals list)
- [x] `src/ir/ir_builder.c:212` - ~~Resolve type from type name~~ (DONE: ir_builder_resolve_type_name handles primitives, pointers, arrays)
- [x] `src/ir/ir_builder.c:223` - ~~Resolve parameter types~~ (DONE: uses ir_builder_resolve_type_name for each param type annotation)
- [x] `src/ir/ir_builder.c:878` - ~~Implement array indexing~~ (DONE: IR_ARRAY_GET/IR_STRING_GET with element type derivation)
- [x] `src/ir/ir_builder.c:885` - ~~Implement member access~~ (DONE: IR_STRUCT_GET with field lookup by name)
- [x] `src/ir/ir_builder.c:953` - ~~Handle array/member assignment~~ (DONE: IR_ARRAY_SET/IR_STRUCT_SET with compound assignment support)
- [x] `src/ir/ir_builder.c:1162` - ~~Implement proper type inference~~ (DONE: full expression type inference for all expression types)
- [x] `src/ir/ir.c:29` - ~~Free function resources~~ (DONE: frees name, params, blocks, instructions, phi arrays, locals)

## Package Manager (6)
- [x] `src/package/package.c:938` - ~~Actually fetch from registry~~ (DONE: registry_fetch_metadata and registry_install_package with local/cache support)
- [x] `src/package/package.c:1220` - ~~Implement package update logic~~ (DONE: pm_update with single/all package updates and lockfile regeneration)
- [x] `src/package/package.c:1236` - ~~Implement script running from package.json scripts~~ (DONE: pm_run with hashtable lookup and system() execution)
- [x] `src/package/package.c:1246` - ~~Implement outdated package check~~ (DONE: pm_outdated with version comparison table output)
- [x] `src/package/package.c:1254` - ~~Implement security audit~~ (DONE: pm_audit with vulnerability scanning and severity levels)
- [x] `src/package/package.c:1264` - ~~Implement cache cleanup~~ (DONE: pm_cache_clean with directory cleanup and statistics)

## Parser (5)
- [x] `src/parser/ast_clone.c:335` - ~~recursive clone for nested patterns~~ (DONE: Recursive cloning of ASTDestructPattern with nested elements)
- [x] `src/parser/ast_visitor.c:401` - ~~Visit struct fields when implemented~~ (DONE: Added struct field/method visiting, DECL_DESTRUCTURE, DECL_MACRO, and expression types)
- [x] `src/parser/ast_visualizer.c:482` - ~~Add struct field visualization when implemented~~ (DONE: Added struct visualization with fields, methods, and type params)
- [x] `src/parser/ast_visualizer.c:1042` - ~~implement compact format~~ (DONE: Added vis_expr_compact, vis_stmt_compact, vis_decl_compact, vis_program_compact functions)
- [x] `src/parser/expression.c:850` - ~~Handle comma expressions for multiple parameters~~ (DONE: Parse binary comma exprs for (a, b, c) => ... lambda params)

## REPL (1)
- [x] `src/repl/repl.c:769` - ~~Parse and evaluate when parser/VM are ready~~ (DONE: Parser integration with AST visualization, ready for VM execution)

## Runtime (5)
- [x] `src/runtime/exceptions.c:178` - ~~Walk VM call stack and capture frames~~ (DONE: get_line_from_pc helper, VjCallStack walking, captures function/file/line)
- [x] `src/runtime/hot_reload.c:1076` - ~~Implement proper AST to bytecode compilation~~ (DONE: Semantic → IR → Optimizer → Bytecode pipeline)
- [x] `src/runtime/parallel.c:723` - ~~True parallel merge sort with parallel merge~~ (DONE: chunk sorting + tournament-style parallel merging)
- [x] `src/runtime/parallel.c:1274` - ~~Blelloch parallel scan~~ (DONE: work-efficient up-sweep and down-sweep phases)
- [x] `src/runtime/perf_tracker.c:152` - ~~Load from JSON~~ (DONE: load_tracker_from_json with cJSON parsing)

## Semantic Analysis (7)
- [x] `src/semantic/linter.c:755` - ~~Use proper JSON parser~~ (DONE: cJSON-based config parsing for rules, extends, env)
- [x] `src/semantic/linter.c:1226` - ~~Implement proper formatting for all formats~~ (DONE: JSON, Checkstyle, SARIF, GitHub, Text)
- [x] `src/semantic/resolver.c:295` - ~~Implement proper module resolution~~ (DONE: mangled name approach for qualified paths)
- [x] `src/semantic/resolver.c:544` - ~~Implement full AST expression resolution~~ (DONE: all EXPR_* types handled)
- [x] `src/semantic/resolver.c:551` - ~~Implement full AST statement resolution~~ (DONE: all STMT_* types with scopes)
- [x] `src/semantic/resolver.c:558` - ~~Implement full AST declaration resolution~~ (DONE: var, func, struct, destruct, macro)
- [x] `src/semantic/resolver.c:565` - ~~Implement full AST program resolution~~ (DONE: two-pass with forward declarations)
- [x] `src/semantic/type_checker.c:2639` - ~~Full implementation requires tracking type params with function types~~ (DONE: type_checker_infer_type_args wired into type_check_call for generic function call-site inference)

## Standard Library - Array (15)
- [x] `src/stdlib/array_lib.c:26` - ~~Get length from VjArray structure~~ (DONE: returns arr->count)
- [x] `src/stdlib/array_lib.c:35` - ~~Implement push~~ (DONE: grows array, adds element, returns new length)
- [x] `src/stdlib/array_lib.c:44` - ~~Implement pop~~ (DONE: removes and returns last element)
- [x] `src/stdlib/array_lib.c:53` - ~~Implement shift~~ (DONE: removes first element, shifts remaining with memmove)
- [x] `src/stdlib/array_lib.c:62` - ~~Implement unshift~~ (DONE: shifts elements, inserts at beginning)
- [x] `src/stdlib/array_lib.c:71` - ~~Implement slice~~ (DONE: handles negative indices, creates new array with range)
- [x] `src/stdlib/array_lib.c:80` - ~~Implement concat~~ (DONE: creates new array with elements from both)
- [x] `src/stdlib/array_lib.c:89` - ~~Implement indexOf~~ (DONE: uses vj_value_equal for comparison)
- [x] `src/stdlib/array_lib.c:103` - ~~Implement reverse~~ (DONE: in-place swap from ends to middle)
- [x] `src/stdlib/array_lib.c:112` - ~~Implement sort~~ (DONE: quicksort with optional user comparator via VM call)
- [x] `src/stdlib/array_lib.c:121` - ~~Implement map~~ (DONE: calls function for each element, returns new array)
- [x] `src/stdlib/array_lib.c:130` - ~~Implement filter~~ (DONE: calls predicate, returns array of matching elements)
- [x] `src/stdlib/array_lib.c:139` - ~~Implement reduce~~ (DONE: folds array with accumulator via VM calls)
- [x] `src/stdlib/array_lib.c:148` - ~~Implement forEach~~ (DONE: calls function for each element)
- [x] `src/stdlib/array_lib.c:157` - ~~Implement find~~ (DONE: returns first element matching predicate)
- [x] `src/stdlib/array_lib.c:166` - ~~Implement fill~~ (DONE: fills range with value, supports negative indices)
- [x] `src/stdlib/array_lib.c:175` - ~~Implement array creation~~ (DONE: vj_array_create with size and optional fill value)

## Standard Library - Collections (1)
- [x] `src/stdlib/collections.c:1028` - ~~Register with VM's native function table when available~~ (DONE: registers 27 functions - List(10), Set(8), Map(9) via vj_vm_register_native)

## Standard Library - IO (12)
- [x] `src/stdlib/io_lib.c:120` - ~~Return file handle object~~ (DONE: VjFile struct wrapping FILE*, vj_file_create, wrap_file)
- [x] `src/stdlib/io_lib.c:129` - ~~Close file handle~~ (DONE: fclose and mark is_closed)
- [x] `src/stdlib/io_lib.c:138` - ~~Read from file handle~~ (DONE: fread with optional size parameter)
- [x] `src/stdlib/io_lib.c:147` - ~~Read line from file handle~~ (DONE: fgets with newline stripping)
- [x] `src/stdlib/io_lib.c:174` - ~~Write to file handle~~ (DONE: fwrite with value-to-string conversion)
- [x] `src/stdlib/io_lib.c:183` - ~~Write line to file handle~~ (DONE: fwrite with newline appended)
- [x] `src/stdlib/io_lib.c:192` - ~~Flush file handle~~ (DONE: fflush)
- [x] `src/stdlib/io_lib.c:201` - ~~Seek in file handle~~ (DONE: fseek with origin support - set/cur/end)
- [x] `src/stdlib/io_lib.c:210` - ~~Get position in file handle~~ (DONE: ftell)
- [x] `src/stdlib/io_lib.c:219` - ~~Check EOF on file handle~~ (DONE: feof)
- [x] `src/stdlib/io_lib.c:282` - ~~Return array of directory contents~~ (DONE: opendir/readdir on POSIX, _findfirst/_findnext on Windows)

## Standard Library - Core (8)
- [x] `src/stdlib/stdlib.c:89` - ~~Get array length from VjArray structure~~ (DONE: returns arr->count)
- [x] `src/stdlib/stdlib.c:204` - ~~Throw AssertionError exception~~ (DONE: vj_vm_throw with VJ_EXCEPTION_ASSERTION_ERROR)
- [x] `src/stdlib/stdlib.c:220` - ~~Throw Error exception~~ (DONE: vj_vm_throw with VJ_EXCEPTION_ERROR)
- [x] `src/stdlib/stdlib.c:231` - ~~Register with VM's native function table~~ (DONE: thread-local VM storage for stdlib)
- [x] `src/stdlib/stdlib.c:300` - ~~Register string library functions~~ (DONE: module system integration)
- [x] `src/stdlib/stdlib.c:306` - ~~Register array library functions~~ (DONE: module system integration)
- [x] `src/stdlib/stdlib.c:312` - ~~Register math library functions~~ (DONE: module system integration)
- [x] `src/stdlib/stdlib.c:318` - ~~Register I/O library functions~~ (DONE: module system integration)
- [x] `src/stdlib/stdlib.c:324` - ~~Register time library functions~~ (DONE: module system integration)

## Standard Library - String (4)
- [x] `src/stdlib/string_lib.c:110` - ~~Implement split - returns array~~ (DONE: splits by delimiter, handles empty delim as char split)
- [x] `src/stdlib/string_lib.c:119` - ~~Implement join - takes array~~ (DONE: joins array elements with separator)
- [x] `src/stdlib/string_lib.c:209` - ~~Implement replace~~ (DONE: replaces all occurrences, handles edge cases)
- [x] `src/stdlib/string_lib.c:290` - ~~Implement format~~ (DONE: {} placeholder substitution with type conversion)

## Standard Library - Time (1)
- [x] `src/stdlib/time_lib.c:203` - ~~Implement time parsing~~ (DONE: parses ISO/common formats, uses strptime on Linux, sscanf fallback on Windows/macOS)

## Tools (3)
- [x] `src/tools/test_coverage.c:198` - ~~Track branch coverage~~ (DONE: branch tracking fields in CoverageFileEntry, vj_coverage_hit_branch)
- [x] `src/tools/test_runner.c:855` - ~~Actual test execution via VM~~ (DONE: VJ_TEST_RUNNER_USE_VM conditional, full VM integration)
- [x] `src/tools/test_runner.c:935` - ~~Run single test~~ (DONE: vj_test_runner_run_single with VM execution)
- [x] `src/tools/test_snapshot.c:333` - ~~Remove snapshots that weren't used~~ (DONE: vj_snapshot_prune with directory scanning)

## VM (17)
- [x] `src/vm/callframe.c:161` - ~~Implement with VM's open upvalue list~~ (DONE: vj_upvalues_close_above walks VM's open upvalue list)
- [x] `src/vm/callframe.c:168` - ~~Implement with VM's open upvalue list~~ (DONE: vj_upvalue_capture with sorted list management)
- [x] `src/vm/compile_opt.c:754` - ~~Use profiling data~~ (DONE: VJ_COMPILE_STRATEGY_PROFILE using VjFunctionProfile)
- [x] `src/vm/interpreter.c:1336` - ~~Get function from constant pool~~ (DONE: OP_CLOSURE reads BCFuncDef, creates VjFunction/VjClosure)
- [x] `src/vm/interpreter.c:1582` - ~~Implement field access~~ (DONE: OP_GET_FIELD with VjObject field lookup)
- [x] `src/vm/interpreter.c:1595` - ~~Implement field setting~~ (DONE: OP_SET_FIELD with VjObject field assignment)
- [x] `src/vm/jit_optimized.c:193` - ~~Implement full bytecode -> IR translation~~ (DONE: build_ir_from_bytecode with SSA IR generation)
- [x] `src/vm/jit_optimized.c:245` - ~~Implement full x86_64 code generation from optimized IR~~ (DONE: generate_x86_64_optimized with IR iteration)
- [x] `src/vm/jit_optimized.c:263` - ~~Implement ARM64 code generation~~ (DONE: generate_arm64_optimized with ARM64 instruction encoding)
- [x] `src/vm/tier_manager.c:847` - ~~Use profile data for optimization decisions~~ (DONE: vj_tier_compile_optimized uses profile.is_hot)
- [x] `src/vm/tier_manager.c:861` - ~~Implement LLVM-based native compilation~~ (DONE: Falls back to optimized tier, documented LLVM integration path)
- [x] `src/vm/vm_debug.c:522` - ~~Implement local variable capture~~ (DONE: BCDebugInfo/BCLocalInfo-based capture in stack trace)
- [x] `src/vm/vm_debug.c:735` - ~~Search locals by name (requires debug info)~~ (DONE: vj_debugger_get_var searches locals via BCLocalInfo)
- [x] `src/vm/vm.c:348` - ~~Implement file loading using bytecode deserialization~~ (DONE: vj_vm_load_file with file read and bc_deserialize)
- [x] `src/vm/vm.c:356` - ~~Implement memory loading using bytecode deserialization~~ (DONE: vj_vm_load_bytes with bc_deserialize)
- [x] `src/vm/vm.c:662` - ~~Implement full GC~~ (DONE: Mark-sweep GC with stack/globals marking and object sweeping)
- [x] `src/vm/vm.c:1080` - ~~Use prefix for auto-registration~~ (DONE: Auto-registration via prefix_register_all convention)

## Scope System Refactoring (6) ✅ COMPLETED 2026-05-03

> Source: 2026-05-03 scope-hierarchy design analysis. See the session analysis report.

- [x] **[HIGH] Add a watermark scope stack to IR instead of manual save/restore**
  - File: `src/ir/ir_builder.c`
  - Add `ScopeFrame scope_stack[MAX_SCOPE_DEPTH]` and `scope_stack_top` to `IRBuilder`.
  - Implement `ir_push_scope(IRBuilder*)` / `ir_pop_scope(IRBuilder*)` to truncate `symbol_map` and `local_vars` to the watermark when entering or leaving any block.
  - Replace the manual save/restore in if-let (~60 lines) with `ir_push_scope` / `ir_pop_scope` calls.
  - Apply the same approach to all scoped constructs, including for, while, and match arms.
  - Goal: eliminate the root risk of scope leaks caused by a forgotten restore.

- [x] **[MEDIUM] Change `scope_create` to tail-append child scopes**
  - File: `src/semantic/scope.c`, `scope_create()`.
  - Current behavior: `scope->next_sibling = parent->children; parent->children = scope;` (head insertion reverses the child chain).
  - Change to maintaining a `parent->children_tail` pointer for O(1) tail insertion that preserves source order.
  - Alternatively, add a `last_child` field to `Scope`.
  - Goal: keep every child-scope analysis traversal in source order.

- [x] **[MEDIUM] Add the `SCOPE_LOOP` scope type**
  - Files: `include/vj/scope.hpp`, `src/semantic/scope.c`, `src/semantic/semantic_analyzer.c`, `src/semantic/type_checker.c`, `src/ir/ir_builder.c`.
  - Add `SCOPE_LOOP` to the `ScopeType` enum.
  - Enter `SCOPE_LOOP` rather than `SCOPE_BLOCK` for for/while loops.
  - Resolve `break`/`continue` with `scope_find_enclosing(SCOPE_LOOP)` rather than `SCOPE_BLOCK`.
  - Goal: make break/continue find the nearest loop boundary through nested blocks.

- [x] **[LOW] Use `symbol_table_exit_scope()` when leaving a type-checker function scope**
  - File: `src/semantic/type_checker.c`, `type_check_func_decl()`.
  - Current behavior: manually assigning `table->current_scope = saved_scope` bypasses the assertion guard.
  - Change to calling `symbol_table_exit_scope(table)` so assertions validate the invariant.
  - Ensure that enter-scope and exit-scope calls are exactly symmetric.

- [x] **[LOW] Use push/pop scopes for match arms instead of global `clear_local_vars`**
  - File: match-arm handling in `src/ir/ir_builder.c` (the `ir_builder_clear_local_vars` call site).
  - Current behavior: `ir_builder_clear_local_vars()` clears function-level `local_vars` entirely.
  - Change to `ir_push_scope` on entry to each match arm and `ir_pop_scope` on exit.
  - Prerequisite: the HIGH watermark-scope-stack item, which naturally enables this change.
  - Goal: prevent an inner match arm from clearing bindings from an outer match.

- [x] **[LOW] Make `scope_destroy` iterative with an explicit stack**
  - File: `src/semantic/scope.c`, `scope_destroy()`.
  - Current behavior: recursively traverses child scopes, risking stack overflow for very deep nesting.
  - Change to a post-order traversal using an explicit `Scope*` stack and a while loop.
  - Goal: defend against stack overflow from code nested 1,000+ levels deep.

## Design Defect Remediation (Phase 1) 🚧

> Source: 2026-05-03 design-defect review conclusion. Fix reliability and correctness first, then address performance and API consistency.

- [x] **[CRITICAL] Fix broken cross-module struct-field access (root-cause fix; no workaround)** ✅ DONE
  - File: `src/ir/ir_builder.c`.
  - Root cause: `ir_builder_get_expr_type` took the `default` branch for `EXPR_STRUCT` (struct literal) and returned `IR_TYPE_I64`, causing struct variables declared in function bodies to lose field information in their alloca type; every field access then returned index 0.
  - Fix 1: add `case EXPR_STRUCT` to `ir_builder_get_expr_type`, look up `type_name` in the symbol table, and return the correct IR struct type including field names.
  - Fix 2: change the `translate_member_expr` fallback condition from `if (field_index == 0 ...)` to a `bool field_found` flag so index 0 is not mistaken for “not found”.
  - Goal: make field access and initialization stable after an imported module returns a struct.

- [x] **[HIGH] Handle the return value when `hashtable_set` resizing fails**
  - File: `src/utils/hashtable.c`.
  - Goal: prevent silent resize failures from corrupting the data structure.

- [x] **[HIGH] Add fixed-point iteration and cycle detection to recursive type inference** ✅ DONE
  - Files: `src/semantic/type.c`, `src/semantic/type_checker.c`.
  - Fix: add a 1,024-iteration limit to `type_resolve` to prevent infinite VAR cycles; replace recursive chain resolution with iterative resolution in `type_equal`/`type_compatible`; detect cycles before setting `resolved` in `type_var_resolve`; add a 100-level depth guard to `type_checker_resolve_type_expr`.
 
- [x] **[MEDIUM] Unify `TYPE_UNKNOWN` semantics and checking paths** ✅ DONE
  - File: `src/semantic/type_checker.c`.
  - Fix: consistently recover to `TYPE_UNKNOWN` rather than `TYPE_ERROR` after type-annotation parsing fails, preventing cascading errors; cover both `type_expr`/`type_name` paths in var declarations and return/parameter types in function declarations.

- [x] **[MEDIUM] Remove manual `current_scope` writes and make enter/exit symmetric** ✅ DONE
  - Files: `src/semantic/semantic_analyzer.c`, `src/semantic/type_checker.c`.
  - Fix: the `entered_new_func_scope=true` branch failed to restore `saved_scope` after `symbol_table_exit_scope`; restore `current_scope = saved_scope` on both early-return paths and the normal exit path so every path returns to the caller's expected scope.

- [x] **[MEDIUM] Detect same-named types across modules and support qualified names** ✅ DONE
  - File: `src/semantic/semantic_analyzer.c`.
  - Fix: when importing structs, detect whether same-named types come from different modules; emit `SEMANTIC_SEVERITY_WARNING` for same-named structs from different modules and recommend named imports to disambiguate.

- [x] **[LOW] Add a computed-goto VM dispatch optimization with a switch fallback** ✅ DONE
  - File: `src/vm/interpreter.c`.
  - Fix: add the `VJ_USE_COMPUTED_GOTO` macro (enabled automatically for GCC/Clang); add `VJ_CASE`/`VJ_DISPATCH`/`VJ_END_DISPATCH` macros; replace switch lookup with a `static const void* _dsp[256]` dispatch table; map all 102 opcodes to labels; locally suppress pedantic warnings with pragmas; retain the original switch/case/break path for non-GCC/Clang compilers.
  - Goal: improve interpreter hot-path throughput on GCC/Clang.

## Crypto Legacy Interop

> Full checklist: [crypto-legacy-interop-todo.md](./crypto-legacy-interop-todo.md) (2026-06-09)

- [x] **N-1** EdDSA JWT (preferred for new-code JWTs)
- [x] **N-2** Crypto selection guide
- [x] **N-3** VJ language stdlib binding (`stdlib/std/crypto.vj`)
- [x] **L-1** RSA-OAEP SHA-1（legacy interop）
- [x] **L-2** PKCS#1 v1.5 RSA encryption (legacy interoperability)
- [x] **L-5** JWT HS384 / HS512
