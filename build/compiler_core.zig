const std = @import("std");
const artifact_layout = @import("artifact_layout.zig");

pub fn linkInstalledVjCore(
    artifact: *std.Build.Step.Compile,
    vj_core: *std.Build.Step.Compile,
) void {
    artifact.root_module.linkLibrary(vj_core);
}

/// Link the compiler core into a product. The maintained product graph owns
/// one static core; no dynamic split or compatibility wrapper is supported.
pub fn getPlatformLibs(target: std.Target) []const []const u8 {
    const os = target.os.tag;
    if (os == .windows) {
        return &.{ "kernel32", "api-ms-win-core-synch-l1-2-0", "ws2_32", "psapi", "shlwapi", "iphlpapi", "winmm", "dbghelp", "bcrypt", "gdi32", "version" };
    } else if (os == .linux or os == .macos) {
        return &.{ "pthread", "dl", "m" };
    }
    return &.{ "pthread", "m" };
}
// Shared compiler-core source selection (C++ single-track)
// ============================================================================

pub fn addCompilerCoreArenaOnly(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addIncludePath(b.path("src"));
    exe.root_module.addIncludePath(b.path("src/utils"));
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/arena.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/arena_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreUtils(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
    include_vector: bool,
    include_buffer: bool,
    include_debug: bool,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/arena.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/arena_interop.cpp"), .flags = cpp_flags });
    if (include_vector) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/vector.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/vector_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/hashtable.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/hashtable_interop.cpp"), .flags = cpp_flags });
    if (include_buffer) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/buffer.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/buffer_interop.cpp"), .flags = cpp_flags });
    }
    if (include_debug) {
        exe.root_module.addIncludePath(b.path("src"));
        exe.root_module.addIncludePath(b.path("src/utils"));
        exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/debug.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/debug_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/platform/platform.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/platform/platform_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreLexer(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/lexer/token.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/lexer/token_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/lexer/lexer.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/lexer/lexer_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreParser(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
    include_ast_tooling: bool,
    _: bool,
) void {
    // LL(*) is the only supported parser. Keep the helper signature stable
    // for existing build targets, but never select a legacy parser set.
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/memo_table.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/memo_table_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/dfa_state.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/dfa_state_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parse_state.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parse_state_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parse_state_handle.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/token_stream.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/token_stream_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parser_session.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parser_config.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parser_comments.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/parser_comments_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_visitor_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_type.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_type_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_program.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_program_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_patterns.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_patterns_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_expr.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_expr_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_workflow.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_workflow_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_stmt.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_stmt_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_decl_core.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_decl_core_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_decl_types.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_decl_types_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_decl_generic.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_decl_generic_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_type_names.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_type_names_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_print_interop.cpp"), .flags = cpp_flags });
    if (include_ast_tooling) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_clone.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_clone_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_mutate.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_mutate_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_visualizer.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_visualizer_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreParseSupport(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    _: bool,
    include_preprocessor: bool,
    include_error_suggest: bool,
    include_ast_visitor: bool,
    include_module_parser: bool,
) void {
    // Parser debugging is provided by LL(*) tracing/statistics APIs.
    if (include_preprocessor) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/lexer/preprocessor.cpp"), .flags = cpp_flags });
    }
    if (include_error_suggest) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/error_suggest.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/error_suggest_interop.cpp"), .flags = cpp_flags });
    }
    if (include_ast_visitor) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/ast_visitor.cpp"), .flags = cpp_flags });
    }
    // Module import/export syntax is owned by the LL(*) grammar. The old
    // Parser* module helper is intentionally not part of any product target.
    if (include_error_suggest or include_ast_visitor or include_preprocessor or include_module_parser) {
        exe.root_module.linkSystemLibrary("c++", .{});
    }
}

pub fn addCompilerCoreLlstarGrammar(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_error_recovery: bool,
    _: bool,
) void {
    const grammar_files = [_][]const u8{
        "src/parser/grammar.cpp",
        "src/parser/grammar_interop.cpp",
        "src/parser/vj_grammar.cpp",
        "src/parser/vj_grammar_interop.cpp",
        "src/parser/vj_grammar_core.cpp",
        "src/parser/vj_grammar_core_interop.cpp",
        "src/parser/vj_grammar_decls.cpp",
        "src/parser/vj_grammar_decls_interop.cpp",
        "src/parser/vj_grammar_stmts.cpp",
        "src/parser/vj_grammar_stmts_interop.cpp",
        "src/parser/vj_grammar_exprs.cpp",
        "src/parser/vj_grammar_exprs_interop.cpp",
        "src/parser/vj_grammar_types.cpp",
        "src/parser/vj_grammar_types_interop.cpp",
        "src/parser/vj_grammar_patterns.cpp",
        "src/parser/vj_grammar_patterns_interop.cpp",
        "src/parser/vj_grammar_actions.cpp",
        "src/parser/vj_grammar_actions_interop.cpp",
        "src/parser/llstar_parser.cpp",
        "src/parser/llstar_parser_interop.cpp",
        "src/parser/llstar_parse_interop.cpp",
        "src/parser/llstar_engine_interop.cpp",
        "src/parser/llstar_util_interop.cpp",
        "src/parser/llstar_rule_interop.cpp",
    };
    for (grammar_files) |path| {
        exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
    }
    if (include_error_recovery) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/llstar_error_recovery.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/parser/llstar_error_recovery_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreSemantic(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
    include_linter: bool,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/scope.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/scope_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/symbol_table.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/symbol_table_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/resolver.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/resolver_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_impl_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_infer.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_infer_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_compat.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_compat_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_checker.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_checker_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic_analyzer.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic_analyzer_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_guard.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_guard_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic_error.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic_error_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_environment.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/comptime_eval.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/comptime_eval_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/macro_expand.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/macro_expand_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_interner.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_interop.cpp"), .flags = cpp_flags });
    if (include_linter) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/linter.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/linter_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreSymbolSupport(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/scope.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/scope_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/symbol_table.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/symbol_table_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreIrMain(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_target.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_target_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_builder.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_builder_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_algo.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_algo_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreIrBase(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/workflow/ir/workflow_ir.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRegallocOnly(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_algo.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_algo_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_target.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/regalloc_target_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreIrSsa(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
    include_cfg: bool,
    include_ssa: bool,
    include_ssa_opt: bool,
    include_ir_utils: bool,
    include_ir_serial: bool,
) void {
    if (include_cfg) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/cfg.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/cfg_interop.cpp"), .flags = cpp_flags });
    }
    if (include_ssa) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ssa.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ssa_interop.cpp"), .flags = cpp_flags });
    }
    if (include_ssa_opt) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ssa_opt.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ssa_opt_interop.cpp"), .flags = cpp_flags });
    }
    if (include_ir_utils) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_utils.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_utils_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_utils_interp.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_utils_interp_interop.cpp"), .flags = cpp_flags });
    }
    if (include_ir_serial) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_serial.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/ir/ir_serial_interop.cpp"), .flags = cpp_flags });
    }
    if (include_cfg or include_ssa or include_ssa_opt or include_ir_utils or include_ir_serial) {
        exe.root_module.linkSystemLibrary("c++", .{});
    }
}

pub fn addCompilerCoreCodegen(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: []const []const u8,
    cpp_flags: []const []const u8,
    include_opt: bool,
    include_passes: bool,
    include_passes2: bool,
    include_passes3: bool,
    include_bytecode: bool,
    include_backends: bool,
) void {
    addCompilerCoreCodegenWithBytecodeRuntime(
        b,
        exe,
        cpp_flags,
        include_opt,
        include_passes,
        include_passes2,
        include_passes3,
        include_bytecode,
        include_backends,
        true,
    );
}

/// Compiler-only bytecode emission may share its artifact representation with
/// the application runtime.  The shared runtime image supplies the bytecode
/// container in production; focused compiler/test targets remain self-contained
/// through the public wrapper above.
pub fn addCompilerCoreCodegenWithBytecodeRuntime(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_opt: bool,
    include_passes: bool,
    include_passes2: bool,
    include_passes3: bool,
    include_bytecode: bool,
    include_backends: bool,
    include_bytecode_runtime: bool,
) void {
    if (include_opt) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/optimizer.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/optimizer_interop.cpp"), .flags = cpp_flags });
    }
    if (include_passes) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/tail_call.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/tail_call_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/copy_prop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/copy_prop_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/strength_reduce.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/strength_reduce_interop.cpp"), .flags = cpp_flags });
    }
    if (include_passes2) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bc_peephole.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bc_peephole_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/inline.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/inline_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/devirt.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/devirt_interop.cpp"), .flags = cpp_flags });
    }
    if (include_passes3) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/constant_fold.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/constant_fold_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/dce.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/dce_interop.cpp"), .flags = cpp_flags });
    }
    if (include_bytecode) {
        if (include_bytecode_runtime) {
            addCompilerCoreBytecodeRuntime(b, exe, cpp_flags, false, false);
        }
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_emitter.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_emitter_interop.cpp"), .flags = cpp_flags });
    }
    if (include_backends) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/native.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/native_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/wasm.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/wasm_interop.cpp"), .flags = cpp_flags });
    }
    if (include_opt or include_passes or include_passes2 or include_passes3 or include_bytecode or include_backends) {
        exe.root_module.linkSystemLibrary("c++", .{});
    }
}

/// Bytecode artifact support shared by the compiler and the production
/// application runtime. This slice deliberately excludes emission and
/// retained-IR ownership: those operations require compiler IR and must not
/// pull parser, semantic, or IR dependencies into an artifact-only host.
pub fn addCompilerCoreBytecodeRuntime(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_serial: bool,
    include_verify: bool,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_interop.cpp"), .flags = cpp_flags });
    if (include_serial) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial_interop.cpp"), .flags = cpp_flags });
    }
    if (include_verify) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_verify.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_verify_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreCodegenSupport(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_opt_passes: bool,
    include_opt_pass: bool,
    include_bytecode_serial: bool,
    include_bytecode_verify: bool,
    include_linker: bool,
    include_monomorph: bool,
    _: bool,
) void {
    if (include_opt_passes) {
        const opt_files = [_][]const u8{
            "src/codegen/const_prop.cpp",
            "src/codegen/const_prop_interop.cpp",
            "src/codegen/cse.cpp",
            "src/codegen/algebraic.cpp",
            "src/codegen/algebraic_interop.cpp",
            "src/codegen/cse_interop.cpp",
            "src/codegen/loop_opt.cpp",
            "src/codegen/loop_opt_interop.cpp",
            "src/codegen/lambda_opt.cpp",
            "src/codegen/lambda_opt_interop.cpp",
            "src/codegen/escape.cpp",
            "src/codegen/escape_interop.cpp",
            "src/codegen/pgo.cpp",
            "src/codegen/pgo_interop.cpp",
        };
        for (opt_files) |path| {
            exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        }
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/codegen_passes.cpp"), .flags = cpp_flags });
    }
    if (include_opt_pass) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/opt_pass.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/opt_pass_interop.cpp"), .flags = cpp_flags });
    }
    if (include_bytecode_serial) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial_interop.cpp"), .flags = cpp_flags });
    }
    if (include_bytecode_verify) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_verify.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_verify_interop.cpp"), .flags = cpp_flags });
    }
    if (include_linker) {
        const linker_files = [_][]const u8{
            "src/codegen/linker.cpp",
            "src/codegen/linker_interop.cpp",
            "src/codegen/native_linker.cpp",
            "src/codegen/native_linker_interop.cpp",
            "src/codegen/native_linker_lld.cpp",
            "src/codegen/native_linker_lld_interop.cpp",
            "src/codegen/linker_diagnostics.cpp",
            "src/codegen/linker_diagnostics_interop.cpp",
            "src/codegen/object_file.cpp",
            "src/codegen/object_file_interop.cpp",
            "src/codegen/object_file_elf.cpp",
            "src/codegen/object_file_elf_interop.cpp",
            "src/codegen/object_file_macho.cpp",
            "src/codegen/object_file_macho_interop.cpp",
            "src/codegen/object_file_coff.cpp",
            "src/codegen/object_file_coff_interop.cpp",
            "src/codegen/backend.cpp",
            "src/codegen/backend_interop.cpp",
            "src/codegen/backend_targets.cpp",
            "src/codegen/backend_targets_interop.cpp",
        };
        for (linker_files) |path| {
            exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        }
    }
    if (include_monomorph) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/monomorph.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/codegen/monomorph_interop.cpp"), .flags = cpp_flags });
    }
    if (include_opt_passes or include_opt_pass or include_bytecode_serial or include_bytecode_verify or
        include_linker or include_monomorph)
    {
        exe.root_module.linkSystemLibrary("c++", .{});
    }
}

pub fn addLibBcrypt(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    // This archive is part of the native-build runtime payload. It must not
    // acquire a sanitizer runtime dependency that `vj build` does not ship.
    const c_flags = [_][]const u8{ "-std=c11", "-DNDEBUG", "-D_POSIX_C_SOURCE=200809L", "-fno-sanitize=all" };
    const root = "third_party/vendor/libbcrypt";

    const sources = [_][]const u8{
        "bcrypt.c",
        "crypt_blowfish/crypt_blowfish.c",
        "crypt_blowfish/crypt_gensalt.c",
        "crypt_blowfish/wrapper.c",
    };
    for (sources) |rel| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("{s}/{s}", .{ root, rel })), .flags = &c_flags });
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_bcrypt.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_bcrypt_interop.cpp"), .flags = cpp_flags });
}

/// Compile owner-selected raylib from git submodule sources (never Homebrew).
/// Path: third_party/vendor/raylib (raysan5/raylib).
pub fn addRaylibSources(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    target: std.Target,
) bool {
    const root = "third_party/vendor/raylib";
    if (std.Io.Dir.cwd().access(std.Options.debug_io, b.fmt("{s}/src/raylib.h", .{root}), .{})) |_| {} else |_| {
        return false;
    }

    exe.root_module.addIncludePath(b.path(b.fmt("{s}/src", .{root})));
    exe.root_module.addIncludePath(b.path(b.fmt("{s}/src/external/glfw/include", .{root})));

    const ray_c_flags = [_][]const u8{
        "-std=c99",
        "-DPLATFORM_DESKTOP_GLFW",
        "-DGRAPHICS_API_OPENGL_33",
        "-Wno-missing-braces",
        "-fno-strict-aliasing",
        "-fno-sanitize=all",
    };
    const sources = [_][]const u8{
        "src/rcore.c",
        "src/rshapes.c",
        "src/rtextures.c",
        "src/rtext.c",
        "src/rmodels.c",
        "src/raudio.c",
    };
    for (sources) |rel| {
        exe.root_module.addCSourceFile(.{
            .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
            .flags = &ray_c_flags,
        });
    }

    // GLFW amalgamation needs Objective-C on macOS. Zig ignores `-x objective-c`
    // on `.c` inputs, so compile a thin `.m` wrapper over the submodule source.
    if (target.os.tag == .macos) {
        const glfw_flags = [_][]const u8{
            "-std=c99",
            "-DPLATFORM_DESKTOP_GLFW",
            "-DGRAPHICS_API_OPENGL_33",
            "-Wno-missing-braces",
            "-fno-strict-aliasing",
            "-fno-sanitize=all",
        };
        exe.root_module.addCSourceFile(.{
            .file = b.path("src/stdlib/raylib_rglfw_macos.m"),
            .flags = &glfw_flags,
        });
        exe.root_module.linkFramework("OpenGL", .{});
        exe.root_module.linkFramework("Cocoa", .{});
        exe.root_module.linkFramework("IOKit", .{});
        exe.root_module.linkFramework("CoreVideo", .{});
        exe.root_module.linkFramework("CoreAudio", .{});
        exe.root_module.linkFramework("AudioToolbox", .{});
        exe.root_module.linkFramework("CoreFoundation", .{});
        exe.root_module.linkFramework("CoreGraphics", .{});
        exe.root_module.linkFramework("AppKit", .{});
        exe.root_module.linkFramework("Foundation", .{});
        exe.root_module.linkSystemLibrary("objc", .{});
    } else if (target.os.tag == .linux) {
        const linux_glfw_flags = ray_c_flags ++ [_][]const u8{"-D_GLFW_X11"};
        exe.root_module.addCSourceFile(.{
            .file = b.path(b.fmt("{s}/src/rglfw.c", .{root})),
            .flags = &linux_glfw_flags,
        });
        exe.root_module.linkSystemLibrary("GL", .{});
        exe.root_module.linkSystemLibrary("X11", .{});
        exe.root_module.linkSystemLibrary("pthread", .{});
        exe.root_module.linkSystemLibrary("dl", .{});
        exe.root_module.linkSystemLibrary("m", .{});
    } else {
        exe.root_module.addCSourceFile(.{
            .file = b.path(b.fmt("{s}/src/rglfw.c", .{root})),
            .flags = &ray_c_flags,
        });
    }
    return true;
}

pub fn addRaylibSubmodule(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    target: std.Target,
    cpp_flags: []const []const u8,
) void {
    if (!addRaylibSources(b, exe, target)) {
        // Submodule not checked out: keep host bridge stubs (no VJ_HAS_RAYLIB).
        exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/host_raylib.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/host_raylib_interop.cpp"), .flags = cpp_flags });
        return;
    }
    exe.root_module.addCMacro("VJ_HAS_RAYLIB", "1");
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/host_raylib.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/host_raylib_interop.cpp"), .flags = cpp_flags });
}

/// Compile owner-selected libuv from git submodule sources (never Homebrew).
/// Path: third_party/vendor/libuv (libuv/libuv).
pub fn addMacOSFrameworkSearchPath(
    b: *std.Build,
    module: *std.Build.Module,
    target: std.Target,
) void {
    if (target.os.tag != .macos) return;
    const sdk_root = b.graph.environ_map.get("SDKROOT") orelse blk: {
        if (b.graph.host.result.os.tag != .macos) break :blk null;
        const sdk_result = std.process.run(b.allocator, b.graph.io, .{
            .argv = &.{ "xcrun", "--sdk", "macosx", "--show-sdk-path" },
        }) catch break :blk null;
        defer b.allocator.free(sdk_result.stdout);
        defer b.allocator.free(sdk_result.stderr);
        if (switch (sdk_result.term) {
            .exited => |code| code != 0,
            else => true,
        }) break :blk null;
        const trimmed = std.mem.trim(u8, sdk_result.stdout, " \t\r\n");
        // sdk_result.stdout is released when this block exits. The SDK path is
        // retained by the build graph and must therefore have build-allocator
        // lifetime rather than borrowing the subprocess output buffer.
        break :blk b.allocator.dupe(u8, trimmed) catch break :blk null;
    };
    if (sdk_root) |path| {
        // The SDK's framework stubs reference absolute system libraries such
        // as /usr/lib/libobjc.A.dylib. Zig must resolve those against the SDK
        // sysroot as well as search its framework directory.
        b.sysroot = path;
        module.addFrameworkPath(.{
            .cwd_relative = b.fmt("{s}/System/Library/Frameworks", .{path}),
        });
    }
}

pub fn addLibuvSources(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    target: std.Target,
) bool {
    const root = "third_party/vendor/libuv";
    if (std.Io.Dir.cwd().access(std.Options.debug_io, b.fmt("{s}/include/uv.h", .{root}), .{})) |_| {} else |_| {
        return false;
    }

    exe.root_module.addIncludePath(b.path(b.fmt("{s}/include", .{root})));
    exe.root_module.addIncludePath(b.path(b.fmt("{s}/src", .{root})));

    const uv_c_flags = [_][]const u8{
        "-std=c11",
        "-D_GNU_SOURCE",
        "-D_FILE_OFFSET_BITS=64",
        "-D_LARGEFILE_SOURCE",
        "-Wno-unused-parameter",
        "-fno-strict-aliasing",
        "-fno-sanitize=all",
    };

    const common = [_][]const u8{
        "src/fs-poll.c",
        "src/idna.c",
        "src/inet.c",
        "src/random.c",
        "src/strscpy.c",
        "src/strtok.c",
        "src/thread-common.c",
        "src/threadpool.c",
        "src/timer.c",
        "src/uv-common.c",
        "src/uv-data-getter-setters.c",
        "src/version.c",
    };
    for (common) |rel| {
        exe.root_module.addCSourceFile(.{
            .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
            .flags = &uv_c_flags,
        });
    }

    const unix_common = [_][]const u8{
        "src/unix/async.c",
        "src/unix/core.c",
        "src/unix/dl.c",
        "src/unix/fs.c",
        "src/unix/getaddrinfo.c",
        "src/unix/getnameinfo.c",
        "src/unix/loop-watcher.c",
        "src/unix/loop.c",
        "src/unix/pipe.c",
        "src/unix/poll.c",
        "src/unix/process.c",
        "src/unix/random-devurandom.c",
        "src/unix/signal.c",
        "src/unix/stream.c",
        "src/unix/tcp.c",
        "src/unix/thread.c",
        "src/unix/tty.c",
        "src/unix/udp.c",
    };

    if (target.os.tag == .macos) {
        addMacOSFrameworkSearchPath(b, exe.root_module, target);
        for (unix_common) |rel| {
            exe.root_module.addCSourceFile(.{
                .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
                .flags = &uv_c_flags,
            });
        }
        exe.root_module.addCMacro("_DARWIN_UNLIMITED_SELECT", "1");
        exe.root_module.addCMacro("_DARWIN_USE_64_BIT_INODE", "1");
        const darwin = [_][]const u8{
            "src/unix/proctitle.c",
            "src/unix/bsd-ifaddrs.c",
            "src/unix/kqueue.c",
            "src/unix/random-getentropy.c",
            "src/unix/darwin-proctitle.c",
            "src/unix/darwin.c",
            "src/unix/fsevents.c",
        };
        for (darwin) |rel| {
            exe.root_module.addCSourceFile(.{
                .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
                .flags = &uv_c_flags,
            });
        }
        exe.root_module.linkFramework("CoreFoundation", .{});
    } else if (target.os.tag == .linux) {
        for (unix_common) |rel| {
            exe.root_module.addCSourceFile(.{
                .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
                .flags = &uv_c_flags,
            });
        }
        const linux = [_][]const u8{
            "src/unix/proctitle.c",
            "src/unix/linux.c",
            "src/unix/procfs-exepath.c",
            "src/unix/random-getentropy.c",
            "src/unix/random-getrandom.c",
            "src/unix/random-sysctl-linux.c",
        };
        for (linux) |rel| {
            exe.root_module.addCSourceFile(.{
                .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
                .flags = &uv_c_flags,
            });
        }
        exe.root_module.linkSystemLibrary("pthread", .{});
        exe.root_module.linkSystemLibrary("dl", .{});
        exe.root_module.linkSystemLibrary("m", .{});
    } else if (target.os.tag == .windows) {
        exe.root_module.addCMacro("WIN32_LEAN_AND_MEAN", "1");
        exe.root_module.addCMacro("_CRT_DECLARE_NONSTDC_NAMES", "0");
        const windows = [_][]const u8{
            "src/win/async.c",
            "src/win/core.c",
            "src/win/detect-wakeup.c",
            "src/win/dl.c",
            "src/win/error.c",
            "src/win/fs.c",
            "src/win/fs-event.c",
            "src/win/getaddrinfo.c",
            "src/win/getnameinfo.c",
            "src/win/handle.c",
            "src/win/loop-watcher.c",
            "src/win/pipe.c",
            "src/win/thread.c",
            "src/win/poll.c",
            "src/win/process.c",
            "src/win/process-stdio.c",
            "src/win/signal.c",
            "src/win/snprintf.c",
            "src/win/stream.c",
            "src/win/tcp.c",
            "src/win/tty.c",
            "src/win/udp.c",
            "src/win/util.c",
            "src/win/winapi.c",
            "src/win/winsock.c",
        };
        for (windows) |rel| {
            exe.root_module.addCSourceFile(.{
                .file = b.path(b.fmt("{s}/{s}", .{ root, rel })),
                .flags = &uv_c_flags,
            });
        }
        const windows_libraries = [_][]const u8{
            "kernel32",
            "api-ms-win-core-synch-l1-2-0",
            "psapi",
            "user32",
            "gdi32",
            "advapi32",
            "iphlpapi",
            "userenv",
            "ws2_32",
            "dbghelp",
            "ole32",
            "version",
            "shell32",
        };
        for (windows_libraries) |library| {
            exe.root_module.linkSystemLibrary(library, .{});
        }
    } else {
        return false;
    }
    return true;
}

pub fn addModernUuid(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const root = "third_party/vendor/modern-uuid";
    if (std.Io.Dir.cwd().access(std.Options.debug_io, b.fmt("{s}/src/nanoid.cpp", .{root}), .{})) |_| {} else |_| return;

    exe.root_module.addIncludePath(b.path(b.fmt("{s}/inc", .{root})));
    exe.root_module.addCMacro("MUUID_BUILDING_MUUID", "1");
    exe.root_module.addCMacro("MUUID_BUILD_DATE_TIME", "\"vj-build\"");

    const muuid_c_flags = [_][]const u8{ "-std=c11", "-DNDEBUG" };
    const cpp_sources = [_][]const u8{
        "src/nanoid.cpp",
        "src/uuid.cpp",
        "src/random_generator.cpp",
        "src/clocks.cpp",
        "src/node_id.cpp",
        "src/ulid.cpp",
        "src/cuid2.cpp",
    };
    const c_sources = [_][]const u8{
        "src/external/md5.c",
        "src/external/sha1.c",
        "src/external/sha3.c",
    };

    for (cpp_sources) |rel| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("{s}/{s}", .{ root, rel })), .flags = cpp_flags });
    }
    for (c_sources) |rel| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("{s}/{s}", .{ root, rel })), .flags = &muuid_c_flags });
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/modern_uuid_bridge.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/modern_uuid_interop.cpp"), .flags = cpp_flags });
}

pub fn configureCmarkGfmHeaders(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
) void {
    const root = "third_party/vendor/cmark-gfm";
    // cmark-gfm normally generates these headers through CMake. Keep the
    // generated configuration in Zig's build cache so the parent repository
    // contains only the cmark-gfm GitHub submodule, never copied third-party
    // headers.
    const generated = b.addWriteFiles();
    _ = generated.add("cmark-gfm_export.h", "#ifndef CMARK_GFM_EXPORT_H\n" ++
        "#define CMARK_GFM_EXPORT_H\n\n" ++
        "#define CMARK_GFM_EXPORT\n" ++
        "#define CMARK_GFM_NO_EXPORT\n\n" ++
        "#if defined(_MSC_VER)\n" ++
        "#define CMARK_GFM_DEPRECATED __declspec(deprecated)\n" ++
        "#elif defined(__GNUC__) || defined(__clang__)\n" ++
        "#define CMARK_GFM_DEPRECATED __attribute__((deprecated))\n" ++
        "#else\n" ++
        "#define CMARK_GFM_DEPRECATED\n" ++
        "#endif\n\n" ++
        "#define CMARK_GFM_DEPRECATED_EXPORT CMARK_GFM_EXPORT CMARK_GFM_DEPRECATED\n" ++
        "#define CMARK_GFM_DEPRECATED_NO_EXPORT CMARK_GFM_NO_EXPORT CMARK_GFM_DEPRECATED\n\n" ++
        "#endif\n");
    _ = generated.add("cmark-gfm_version.h", "#ifndef CMARK_GFM_VERSION_H\n" ++
        "#define CMARK_GFM_VERSION_H\n\n" ++
        "#define CMARK_GFM_VERSION ((0 << 24) | (29 << 16) | (0 << 8) | 13)\n" ++
        "#define CMARK_GFM_VERSION_STRING \"0.29.0.gfm.13\"\n\n" ++
        "#endif\n");
    _ = generated.add("config.h", "#ifndef CMARK_CONFIG_H\n" ++
        "#define CMARK_CONFIG_H\n\n" ++
        "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n" ++
        "#if !defined(__cplusplus)\n" ++
        "#ifndef __bool_true_false_are_defined\n" ++
        "#define __bool_true_false_are_defined 1\n" ++
        "typedef _Bool bool;\n#define true 1\n#define false 0\n" ++
        "#endif\n#endif\n\n" ++
        "#if defined(__has_builtin)\n" ++
        "#if __has_builtin(__builtin_expect)\n#define HAVE___BUILTIN_EXPECT 1\n#endif\n" ++
        "#elif defined(__GNUC__) || defined(__clang__)\n" ++
        "#define HAVE___BUILTIN_EXPECT 1\n#endif\n\n" ++
        "#if defined(__has_attribute)\n" ++
        "#if __has_attribute(__unused__)\n#define HAVE___ATTRIBUTE__ 1\n#endif\n" ++
        "#elif defined(__GNUC__) || defined(__clang__)\n" ++
        "#define HAVE___ATTRIBUTE__ 1\n#endif\n\n" ++
        "#ifdef HAVE___ATTRIBUTE__\n#define CMARK_ATTRIBUTE(list) __attribute__(list)\n" ++
        "#else\n#define CMARK_ATTRIBUTE(list)\n#endif\n\n" ++
        "#ifndef CMARK_INLINE\n" ++
        "#if defined(_MSC_VER) && !defined(__cplusplus)\n#define CMARK_INLINE __inline\n" ++
        "#else\n#define CMARK_INLINE inline\n#endif\n#endif\n\n" ++
        "#ifdef __cplusplus\n}\n#endif\n\n#endif\n");
    exe.root_module.addIncludePath(generated.getDirectory());
    exe.root_module.addIncludePath(b.path(b.fmt("{s}/src", .{root})));
    exe.root_module.addIncludePath(b.path(b.fmt("{s}/extensions", .{root})));
    exe.root_module.addCMacro("CMARK_INLINE", "inline");
}

pub fn addCmarkGfm(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
) void {
    const c_flags = [_][]const u8{
        "-std=c11",
        "-DNDEBUG",
        "-D__bool_true_false_are_defined=1",
        "-Dbool=_Bool",
        "-Dtrue=1",
        "-Dfalse=0",
    };
    configureCmarkGfmHeaders(b, exe);
    const root = "third_party/vendor/cmark-gfm";

    const core_sources = [_][]const u8{
        "src/arena.c",
        "src/blocks.c",
        "src/buffer.c",
        "src/cmark.c",
        "src/cmark_ctype.c",
        "src/commonmark.c",
        "src/footnotes.c",
        "src/houdini_href_e.c",
        "src/houdini_html_e.c",
        "src/houdini_html_u.c",
        "src/html.c",
        "src/inlines.c",
        "src/iterator.c",
        "src/latex.c",
        "src/linked_list.c",
        "src/man.c",
        "src/map.c",
        "src/node.c",
        "src/plaintext.c",
        "src/plugin.c",
        "src/references.c",
        "src/registry.c",
        "src/render.c",
        "src/scanners.c",
        "src/syntax_extension.c",
        "src/utf8.c",
        "src/xml.c",
    };
    const extension_sources = [_][]const u8{
        "extensions/autolink.c",
        "extensions/core-extensions.c",
        "extensions/ext_scanners.c",
        "extensions/strikethrough.c",
        "extensions/table.c",
        "extensions/tagfilter.c",
        "extensions/tasklist.c",
    };

    for (core_sources) |rel| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("{s}/{s}", .{ root, rel })), .flags = &c_flags });
    }
    for (extension_sources) |rel| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("{s}/{s}", .{ root, rel })), .flags = &c_flags });
    }
}

pub fn linkReleaseCmarkGfm(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: std.Target,
    _: bool,
) void {
    exe.root_module.addCMacro("CMARK_GFM_STATIC_DEFINE", "1");
    exe.root_module.addCMacro("CMARK_GFM_EXTENSIONS_STATIC_DEFINE", "1");
    addCmarkGfm(b, exe);
}

pub fn addThirdPartyCryptoHeaders(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    _: std.Target,
    include_mbedtls: bool,
) void {
    exe.root_module.addCMacro("VJ_USE_LIBSODIUM", "1");
    const libsodium_include = artifact_layout.dependencyPath(b, "libsodium", "include");
    const mbedtls_root = "src/vendor/mbedtls";
    exe.root_module.addIncludePath(.{ .cwd_relative = libsodium_include });
    if (!include_mbedtls) return;
    if (std.Io.Dir.cwd().access(std.Options.debug_io, mbedtls_root ++ "/include", .{})) |_| {
        exe.root_module.addCMacro("VJ_USE_MBEDTLS", "1");
        exe.root_module.addIncludePath(b.path(mbedtls_root ++ "/include"));
        exe.root_module.addIncludePath(b.path(mbedtls_root ++ "/library"));
    } else |_| {
        @panic("VJ crypto requires vendored mbedTLS headers");
    }
}

pub fn addCompilerCoreRuntimeBase(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    const modules = [_][]const u8{
        "memory", "gc", "ffi", "exceptions", "runtime", "allocator", "types", "introspection", "metadata_registry", "vj_core_abi",
    };
    for (modules) |mod| {
        const path = b.fmt("src/runtime/{s}.cpp", .{mod});
        exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        if (runtimeModuleHasInteropBridge(mod)) {
            const interop_path = b.fmt("src/runtime/{s}_interop.cpp", .{mod});
            exe.root_module.addCSourceFile(.{ .file = b.path(interop_path), .flags = cpp_flags });
        }
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/runtime_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRuntimeMemory(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/memory.cpp"), .flags = cpp_flags });
    if (runtimeModuleHasInteropBridge("memory")) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/memory_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRuntimeExtended(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_l5: bool,
) void {
    const modules = [_][]const u8{
        "gen_gc", "runtime_ds", "io", "hot_reload", "hot_reload_hook",
    };
    for (modules) |mod| {
        const path = b.fmt("src/runtime/{s}.cpp", .{mod});
        exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        if (runtimeModuleHasInteropBridge(mod)) {
            const interop_path = b.fmt("src/runtime/{s}_interop.cpp", .{mod});
            exe.root_module.addCSourceFile(.{ .file = b.path(interop_path), .flags = cpp_flags });
        }
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/hot_reload_hook_interop.cpp"), .flags = cpp_flags });
    if (include_l5) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/l5.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/l5_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

/// Runtime services that remain valid for a linked-bytecode application host.
/// Source hot reload and L5 compilation intentionally stay out: both own a
/// parser/semantic/IR/compiler closure and would make a server depend on the
/// development toolchain again.
pub fn addCompilerCoreRuntimeApplicationExtended(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const modules = [_][]const u8{
        "gen_gc", "runtime_ds", "io", "hot_reload_hook",
    };
    for (modules) |mod| {
        const path = b.fmt("src/runtime/{s}.cpp", .{mod});
        exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        if (runtimeModuleHasInteropBridge(mod)) {
            const interop_path = b.fmt("src/runtime/{s}_interop.cpp", .{mod});
            exe.root_module.addCSourceFile(.{ .file = b.path(interop_path), .flags = cpp_flags });
        }
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/hot_reload_hook_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRuntimeDiagnostics(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const modules = [_][]const u8{
        "leak_detect",   "mem_profile",  "perf_tracker", "sandbox",
        "secure_random", "str_compress", "vj_compress",
    };
    for (modules) |mod| {
        const path = b.fmt("src/runtime/{s}.cpp", .{mod});
        exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        if (runtimeModuleHasInteropBridge(mod)) {
            const interop_path = b.fmt("src/runtime/{s}_interop.cpp", .{mod});
            exe.root_module.addCSourceFile(.{ .file = b.path(interop_path), .flags = cpp_flags });
        }
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRuntimeAtomics(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/atomics.cpp"), .flags = cpp_flags });
    if (runtimeModuleHasInteropBridge("atomics")) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/atomics_interop.cpp"), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRuntimeLockfree(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    addCompilerCoreRuntimeAtomics(b, exe, cpp_flags);
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/lockfree.cpp"), .flags = cpp_flags });
    if (runtimeModuleHasInteropBridge("lockfree")) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/lockfree_interop.cpp"), .flags = cpp_flags });
    }
}

pub fn addCompilerCoreRuntimeAsync(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    addCompilerCoreRuntimeLockfree(b, exe, cpp_flags);
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/async.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/async_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/event_loop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/event_loop_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/js_promise.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/js_promise_interop.cpp"), .flags = cpp_flags });
}

pub fn addCompilerCoreRuntimeParallel(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    addCompilerCoreRuntimeAtomics(b, exe, cpp_flags);
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/parallel.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/parallel_interop.cpp"), .flags = cpp_flags });
}

pub fn addCompilerCoreRuntimeConcurrency(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/concurrency.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/concurrency_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreRuntimeModule(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    module: []const u8,
) void {
    const path = b.fmt("src/runtime/{s}.cpp", .{module});
    exe.root_module.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
    if (runtimeModuleHasInteropBridge(module)) {
        const interop_path = b.fmt("src/runtime/{s}_interop.cpp", .{module});
        exe.root_module.addCSourceFile(.{ .file = b.path(interop_path), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

fn runtimeModuleHasInteropBridge(module: []const u8) bool {
    const modules = [_][]const u8{
        "obj_size",
        "metadata_registry",
        "vj_compress",
        "exceptions",
        "io",
        "gc_diagnostics",
        "lazy_init",
        "cache_opt",
        "leak_detect",
        "mem_profile",
        "perf_tracker",
        "sandbox",
        "str_compress",
        "vj_core_abi",
        "secure_random",
        "mem_compact",
        "memory",
        "runtime_ds",
        "gen_gc",
        "atomics",
        "lockfree",
        "hot_reload",
        "introspection",
        "types",
        "allocator",
        "gc",
        "ffi",
        "js_promise",
        "parallel",
        "concurrency",
        "vj_native_markdown",
        "vj_native_regex",
        "vj_native_crypto",
        "vj_native_db",
        "vj_native_l5_budget",
        "vj_native_print",
        "vj_native_math",
        "vj_native_convert",
        "vj_native_string_core",
        "vj_native_string_ops",
        "vj_native_assert",
        "vj_native_iterator",
        "vj_native_array",
        "vj_native_object",
        "vj_native_path",
        "vj_native_log",
        "vj_native_env",
        "vj_native_bytes",
        "vj_native_process_args",
        "vj_native_process",
        "vj_native_promise",
        "vj_native_reflect",
        "vj_native_gc_api",
        "vj_native_runtime_obs",
        "vj_native_runtime_async",
        "vj_native_runtime_roots",
        "vj_native_introspection_frame",
        "vj_native_exception",
        "vj_native_fs",
    };
    for (modules) |name| {
        if (std.mem.eql(u8, module, name)) return true;
    }
    return false;
}

pub fn addCompilerCoreRuntimeMemOpt(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    addCompilerCoreRuntimeModule(b, exe, cpp_flags, "lazy_init");
    addCompilerCoreRuntimeModule(b, exe, cpp_flags, "cache_opt");
}

pub fn addCompilerCoreDocgen(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    comptime with_main: bool,
) void {
    if (with_main) {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/docgen/docgen_main.cpp"), .flags = cpp_flags });
    }
    for (&[_][]const u8{ "docgen", "docgen_html", "docgen_output" }) |mod| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("src/docgen/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCorePlatform(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addIncludePath(b.path("src"));
    exe.root_module.addIncludePath(b.path("src/utils"));
    exe.root_module.addCSourceFile(.{ .file = b.path("src/platform/platform.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/platform/platform_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCorePlatformWithoutFilesystem(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const platform_flags = b.allocator.alloc([]const u8, cpp_flags.len + 1) catch @panic("failed to allocate platform compiler flags");
    std.mem.copyForwards([]const u8, platform_flags[0..cpp_flags.len], cpp_flags);
    platform_flags[cpp_flags.len] = "-DVJ_PLATFORM_EXCLUDE_FILESYSTEM";
    exe.root_module.addIncludePath(b.path("src"));
    exe.root_module.addIncludePath(b.path("src/utils"));
    exe.root_module.addCSourceFile(.{ .file = b.path("src/platform/platform.cpp"), .flags = platform_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/platform/platform_interop.cpp"), .flags = platform_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreModule(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_compilation.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/module/module_semantic_pack.cpp"), .flags = cpp_flags });
    // module_semantic_pack.cpp records compiler-phase timing through the
    // runtime trace owner. Keep that ownership at the shared module boundary
    // so every compiler-bearing standalone target links the same provider.
    exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/startup_trace.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_manifest.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_resolver.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreBuildSystem(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/build/build.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreBenchmark(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addIncludePath(b.path("src"));
    exe.root_module.addIncludePath(b.path("src/utils"));
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/benchmark.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/benchmark_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreVjLogger(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/vj_logger.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/vj_logger_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreXxhashImpl(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    exe.root_module.addCSourceFile(.{ .file = b.path("src/utils/vj_xxhash_impl.cpp"), .flags = cpp_flags });
}

pub fn addCompilerCoreStdlibNative(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_path_helpers: bool,
) void {
    const modules: []const []const u8 = if (include_path_helpers)
        &.{
            "regex",     "collections", "db",           "db_sqlite",    "db_pool",  "json", "io_lib",
            "array_lib", "time_lib",    "path_lexical", "path_resolve", "math_lib",
        }
    else
        &.{
            "regex",     "collections", "db",       "db_sqlite", "db_pool", "json", "io_lib",
            "array_lib", "time_lib",    "math_lib",
        };
    for (modules) |mod| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("src/stdlib/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/collections_stdlib_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/collections_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/regex_nfa_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/regex_stdlib_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/time_lib_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/math_lib_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/array_lib_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/json_stdlib_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/db_pool_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/db_interop.cpp"), .flags = cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/db_sqlite_interop.cpp"), .flags = cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
}

pub fn addCompilerCoreStdlibNativeExtended(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    for (&[_][]const u8{ "stdlib", "string_lib", "math_lib", "path", "http", "xml", "testing" }) |mod| {
        exe.root_module.addCSourceFile(.{ .file = b.path(b.fmt("src/stdlib/{s}.cpp", .{mod})), .flags = cpp_flags });
    }
}
pub fn getPlatformFlags(target: std.Target) []const []const u8 {
    const os = target.os.tag;

    // Base flags for all platforms - using C11 for cross-platform compatibility
    const base_flags: []const []const u8 = &.{
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-Wno-deprecated-declarations",
        "-Wno-date-time",
    };

    // Windows doesn't use POSIX macros
    if (os == .windows) {
        return base_flags ++ &[_][]const u8{
            "-D_CRT_SECURE_NO_WARNINGS",
            "-DWIN32_LEAN_AND_MEAN",
            "-Wno-unknown-pragmas",
        };
    }

    // macOS needs _DARWIN_C_SOURCE for full BSD compatibility
    if (os == .macos) {
        return base_flags ++ &[_][]const u8{
            "-D_DARWIN_C_SOURCE",
        };
    }

    // Linux and other POSIX systems
    return base_flags ++ &[_][]const u8{
        "-D_XOPEN_SOURCE=500",
        "-D_POSIX_C_SOURCE=200809L",
        "-D_DEFAULT_SOURCE",
    };
}

const LinkCryptoOpts = struct {
    /// When true, omit crypto.c (caller links crypto.cpp instead).
    skip_crypto_c: bool = false,
    /// The component host owns crypto primitives directly. Omit the retired
    /// project-owned C++ crypto facades when linking that product graph.
    skip_project_crypto_cpp: bool = false,
    /// The component host also owns UUID generation directly. Omit the
    /// retired modern-uuid bridge from that product graph.
    skip_modern_uuid: bool = false,
    /// The component host uses libsodium primitives and does not expose the
    /// legacy mbedTLS crypto surface.
    skip_mbedtls: bool = false,
    /// Static libraries cannot contain another archive. The native-link
    /// runtime leaves libsodium as a final-link input for vj build.
    skip_external_archives: bool = false,
    /// Native runtime archives are distributed without a host sanitizer
    /// runtime, so their vendored C sources must remain sanitizer-free.
    disable_sanitizers: bool = false,
};

pub fn linkThirdPartyCrypto(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    target: std.Target,
    cpp_flags: []const []const u8,
    use_libsodium: bool,
    opts: LinkCryptoOpts,
) void {
    if (!use_libsodium) {
        @panic("VJ crypto requires vendored libsodium + mbedTLS; run scripts/build/tooling/vendor_phase92.sh (libsodium cannot be disabled)");
    }

    addThirdPartyCryptoHeaders(b, exe, target, !opts.skip_mbedtls);
    // The nested libsodium build runs with its cwd set to src/vendor/libsodium.
    // Keep its install prefix absolute so it remains inside the parent
    // product's target/configuration namespace instead of resolving below the
    // vendored source tree.
    const libsodium_prefix = b.pathFromRoot(artifact_layout.dependencyPrefix(b, "libsodium"));
    const libsodium_lib = b.pathFromRoot(artifact_layout.dependencyPath(
        b,
        "libsodium",
        if (target.os.tag == .windows) "lib/libsodium-static.lib" else "lib/libsodium.a",
    ));
    const archive_key = b.fmt("vj-libsodium-archive-{s}", .{target.zigTriple(b.allocator) catch @panic("unable to determine libsodium target triple")});
    const archive = b.named_lazy_paths.get(archive_key) orelse blk: {
        const libsodium_build = b.addSystemCommand(&.{
            b.graph.zig_exe,
            "build",
            "-Doptimize=ReleaseFast",
            "-Dstatic=true",
            "-Dshared=false",
            "-Dtest=false",
            b.fmt("-Dtarget={s}", .{target.zigTriple(b.allocator) catch @panic("unable to determine libsodium target triple")}),
            "--prefix",
            libsodium_prefix,
        });
        libsodium_build.setCwd(b.path("src/vendor/libsodium"));
        libsodium_build.step.name = "vj-libsodium-build";
        const built_archive: std.Build.LazyPath = if (target.os.tag == .macos) result: {
            const repack = b.addSystemCommand(&.{"scripts/build/repack_macho_archive.sh"});
            repack.addFileArg(.{ .cwd_relative = libsodium_lib });
            repack.step.dependOn(&libsodium_build.step);
            break :result repack.addOutputFileArg("libsodium.a");
        } else result: {
            const copy = b.addWriteFiles();
            copy.step.dependOn(&libsodium_build.step);
            break :result copy.addCopyFile(.{ .cwd_relative = libsodium_lib }, "libsodium.a");
        };
        b.addNamedLazyPath(archive_key, built_archive);
        break :blk built_archive;
    };
    archive.addStepDependencies(&exe.step);
    if (!opts.skip_external_archives) {
        exe.root_module.addObjectFile(archive);
    }

    const mbedtls_root = "src/vendor/mbedtls";
    const mbedtls_include = mbedtls_root ++ "/include";
    if (opts.skip_mbedtls) {
        // The selected component host has no mbedTLS owner.
    } else if (std.Io.Dir.cwd().access(std.Options.debug_io, mbedtls_include, .{})) |_| {
        exe.root_module.addCMacro("VJ_USE_MBEDTLS", "1");
        exe.root_module.addIncludePath(b.path(mbedtls_include));
        exe.root_module.addIncludePath(b.path(mbedtls_root ++ "/library"));
        exe.root_module.addIncludePath(b.path("src/stdlib"));
        const mbedtls_base_flags = getPlatformFlags(target);
        const mbedtls_extra_flags: usize = if (opts.disable_sanitizers) 2 else 1;
        const mbedtls_flags = b.allocator.alloc([]const u8, mbedtls_base_flags.len + mbedtls_extra_flags) catch @panic("oom");
        @memcpy(mbedtls_flags[0..mbedtls_base_flags.len], mbedtls_base_flags);
        mbedtls_flags[mbedtls_base_flags.len] = "-DMBEDTLS_CONFIG_FILE=\"vj_mbedtls_config.hpp\"";
        if (opts.disable_sanitizers) {
            mbedtls_flags[mbedtls_base_flags.len + 1] = "-fno-sanitize=all";
        }
        exe.root_module.addCSourceFiles(.{
            .files = &.{
                "src/vendor/mbedtls/library/bignum.c",
                "src/vendor/mbedtls/library/bignum_core.c",
                "src/vendor/mbedtls/library/bignum_mod.c",
                "src/vendor/mbedtls/library/bignum_mod_raw.c",
                "src/vendor/mbedtls/library/constant_time.c",
                "src/vendor/mbedtls/library/md5.c",
                "src/vendor/mbedtls/library/sha1.c",
                "src/vendor/mbedtls/library/sha256.c",
                "src/vendor/mbedtls/library/sha512.c",
                "src/vendor/mbedtls/library/asn1parse.c",
                "src/vendor/mbedtls/library/asn1write.c",
                "src/vendor/mbedtls/library/base64.c",
                "src/vendor/mbedtls/library/pem.c",
                "src/vendor/mbedtls/library/pk.c",
                "src/vendor/mbedtls/library/pk_wrap.c",
                "src/vendor/mbedtls/library/pkparse.c",
                "src/vendor/mbedtls/library/pk_ecc.c",
                "src/vendor/mbedtls/library/ecp.c",
                "src/vendor/mbedtls/library/ecp_curves.c",
                "src/vendor/mbedtls/library/ecp_curves_new.c",
                "src/vendor/mbedtls/library/ecdh.c",
                "src/vendor/mbedtls/library/ecdsa.c",
                "src/vendor/mbedtls/library/aes.c",
                "src/vendor/mbedtls/library/cipher.c",
                "src/vendor/mbedtls/library/cipher_wrap.c",
                "src/vendor/mbedtls/library/md.c",
                "src/vendor/mbedtls/library/hkdf.c",
                "src/vendor/mbedtls/library/oid.c",
                "src/vendor/mbedtls/library/pkcs5.c",
                "src/vendor/mbedtls/library/rsa.c",
                "src/vendor/mbedtls/library/rsa_alt_helpers.c",
                "src/vendor/mbedtls/library/platform.c",
                "src/vendor/mbedtls/library/platform_util.c",
                "src/vendor/mbedtls/library/ctr_drbg.c",
                "src/vendor/mbedtls/library/entropy.c",
                "src/vendor/mbedtls/library/entropy_poll.c",
                "src/vendor/mbedtls/library/gcm.c",
                "src/vendor/mbedtls/library/x509.c",
                "src/vendor/mbedtls/library/x509_create.c",
                "src/vendor/mbedtls/library/x509_crt.c",
                "src/vendor/mbedtls/library/ssl_ciphersuites.c",
                "src/vendor/mbedtls/library/ssl_client.c",
                "src/vendor/mbedtls/library/ssl_debug_helpers_generated.c",
                "src/vendor/mbedtls/library/ssl_msg.c",
                "src/vendor/mbedtls/library/ssl_tls.c",
                "src/vendor/mbedtls/library/ssl_tls12_client.c",
                "src/vendor/mbedtls/library/error.c",
                "src/vendor/mbedtls/library/version.c",
                "src/vendor/mbedtls/library/version_features.c",
            },
            .flags = mbedtls_flags,
        });
        if (!opts.skip_project_crypto_cpp) {
            exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_mbedtls.cpp"), .flags = cpp_flags });
            exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_mbedtls_interop.cpp"), .flags = cpp_flags });
            exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_jwt.cpp"), .flags = cpp_flags });
            exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_jwt_interop.cpp"), .flags = cpp_flags });
        }
        exe.root_module.linkSystemLibrary("c++", .{});
    } else |_| {
        @panic("-Dlibsodium=true requires vendored mbedTLS source at src/vendor/mbedtls (run scripts/build/tooling/vendor_phase92.sh)");
    }

    if (opts.skip_crypto_c) {
        if (!opts.skip_project_crypto_cpp) {
            exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_third_party.cpp"), .flags = cpp_flags });
            exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_third_party_interop.cpp"), .flags = cpp_flags });
            exe.root_module.linkSystemLibrary("c++", .{});
        }
    } else {
        exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_interop.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_third_party.cpp"), .flags = cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/crypto_third_party_interop.cpp"), .flags = cpp_flags });
        exe.root_module.linkSystemLibrary("c++", .{});
    }
    if (!opts.skip_modern_uuid) addModernUuid(b, exe, cpp_flags);
}
