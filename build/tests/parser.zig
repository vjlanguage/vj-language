const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");
const doctest = @import("doctest.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    aggregate_test_step: *std.Build.Step,
    doctest_step: *std.Build.Step,
};

pub const Result = struct {
    vj_grammar_run: *std.Build.Step,
    llstar_parser_run: *std.Build.Step,
};

fn addTestModule(
    context: *const Context,
    executable: *std.Build.Step.Compile,
    name: []const u8,
    description: []const u8,
) *std.Build.Step {
    doctest.addIsolatedRunner(context.base.build, executable, context.base.cpp_flags);
    return doctest.addModule(context.base.build, context.doctest_step, executable, name, description);
}

fn base(
    context: *const Context,
    name: []const u8,
    source: []const u8,
) *std.Build.Step.Compile {
    const exe = context.base.build.addExecutable(.{
        .name = name,
        .root_module = context.base.build.createModule(.{
            .target = context.base.target,
            .optimize = context.base.optimize,
        }),
    });
    exe.root_module.addCSourceFile(.{ .file = context.base.build.path(source), .flags = context.base.cpp_flags });
    exe.root_module.linkSystemLibrary("c++", .{});
    exe.root_module.link_libc = true;
    exe.root_module.addIncludePath(context.base.build.path("include"));
    exe.root_module.addIncludePath(context.base.build.path("tests"));
    return exe;
}

fn addFullParserSources(context: *const Context, exe: *std.Build.Step.Compile, with_ast_compare: bool) void {
    compiler_core.addCompilerCoreLexer(context.base.build, exe, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(context.base.build, exe, context.base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(context.base.build, exe, context.base.c_flags, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(context.base.build, exe, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreUtils(context.base.build, exe, context.base.c_flags, context.base.cpp_flags, true, true, true);
    if (with_ast_compare) {
        exe.root_module.addCSourceFile(.{ .file = context.base.build.path("src/parser/ast_compare.cpp"), .flags = context.base.cpp_flags });
        exe.root_module.addCSourceFile(.{ .file = context.base.build.path("src/parser/ast_compare_interop.cpp"), .flags = context.base.cpp_flags });
    }
    exe.root_module.addCSourceFile(.{ .file = context.base.build.path("src/semantic/symbol_table.cpp"), .flags = context.base.cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = context.base.build.path("src/semantic/symbol_table_interop.cpp"), .flags = context.base.cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = context.base.build.path("src/semantic/scope.cpp"), .flags = context.base.cpp_flags });
    exe.root_module.addCSourceFile(.{ .file = context.base.build.path("src/semantic/scope_interop.cpp"), .flags = context.base.cpp_flags });
}

pub fn addSteps(context: *const Context) Result {
    const b = context.base.build;

    const token_stream = base(context, "test_token_stream", "tests/doctest/parser/test_token_stream.cpp");
    compiler_core.addCompilerCorePlatform(b, token_stream, context.base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, token_stream, context.base.c_flags, context.base.cpp_flags, false, false, false);
    compiler_core.addCompilerCoreLexer(b, token_stream, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, token_stream, context.base.cpp_flags, false, true, false, false, false);
    token_stream.root_module.addCSourceFile(.{ .file = b.path("src/parser/token_stream.cpp"), .flags = context.base.cpp_flags });
    token_stream.root_module.addCSourceFile(.{ .file = b.path("src/parser/token_stream_interop.cpp"), .flags = context.base.cpp_flags });
    for (compiler_core.getPlatformLibs(context.base.target.result)) |lib| token_stream.root_module.linkSystemLibrary(lib, .{});
    const token_stream_run = addTestModule(context, token_stream, "test_token_stream", "Run token stream tests");

    const memo_table = base(context, "test_memo_table", "tests/doctest/parser/test_memo_table.cpp");
    compiler_core.addCompilerCoreUtils(b, memo_table, context.base.c_flags, context.base.cpp_flags, false, false, false);
    compiler_core.addCompilerCoreLexer(b, memo_table, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, memo_table, context.base.cpp_flags, false, true, false, false, false);
    memo_table.root_module.addCSourceFiles(.{
        .files = &.{
            "src/parser/token_stream.cpp",
            "src/parser/token_stream_interop.cpp",
            "src/parser/memo_table.cpp",
            "src/parser/memo_table_interop.cpp",
        },
        .flags = context.base.cpp_flags,
    });
    const memo_table_run = addTestModule(context, memo_table, "test_memo_table", "Run memoization table tests");

    const parse_state = base(context, "test_parse_state", "tests/doctest/parser/test_parse_state.cpp");
    compiler_core.addCompilerCoreUtils(b, parse_state, context.base.c_flags, context.base.cpp_flags, false, false, false);
    compiler_core.addCompilerCoreLexer(b, parse_state, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, parse_state, context.base.cpp_flags, false, true, false, false, false);
    for ([_][]const u8{ "token_stream", "token_stream_interop", "memo_table", "memo_table_interop", "dfa_state", "parse_state", "parse_state_interop", "parse_state_handle" }) |source| {
        parse_state.root_module.addCSourceFile(.{ .file = b.path(b.fmt("src/parser/{s}.cpp", .{source})), .flags = context.base.cpp_flags });
    }
    const parse_state_run = addTestModule(context, parse_state, "test_parse_state", "Run parse state tests");

    const grammar = base(context, "test_grammar", "tests/doctest/parser/test_grammar.cpp");
    compiler_core.addCompilerCoreArenaOnly(b, grammar, context.base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, grammar, context.base.c_flags, context.base.cpp_flags);
    grammar.root_module.addCSourceFiles(.{
        .files = &.{
            "src/parser/grammar.cpp",
            "src/parser/grammar_interop.cpp",
        },
        .flags = context.base.cpp_flags,
    });
    const grammar_run = addTestModule(context, grammar, "test_grammar", "Run grammar API tests");

    const vj_grammar = base(context, "test_vj_grammar", "tests/doctest/parser/test_vj_grammar.cpp");
    addFullParserSources(context, vj_grammar, false);
    const vj_grammar_run = addTestModule(context, vj_grammar, "test_vj_grammar", "Run VJ language grammar tests");

    const llstar_parser = base(context, "test_llstar_parser", "tests/doctest/parser/test_llstar_parser.cpp");
    addFullParserSources(context, llstar_parser, true);
    const llstar_parser_run = addTestModule(context, llstar_parser, "test_llstar_parser", "Run LL(*) parser tests");

    const llstar_statistics = base(context, "test_llstar_statistics", "tests/doctest/parser/test_llstar_statistics.cpp");
    addFullParserSources(context, llstar_statistics, false);
    llstar_statistics.root_module.addCMacro("VJ_ENABLE_PARSER_STATS", "1");
    const llstar_statistics_run = addTestModule(context, llstar_statistics, "test_llstar_statistics", "Run LL(*) parser statistics tests");

    const dfa_prediction = base(context, "test_dfa_prediction", "tests/doctest/parser/test_dfa_prediction.cpp");
    addFullParserSources(context, dfa_prediction, false);
    dfa_prediction.root_module.addCMacro("VJ_ENABLE_PARSER_STATS", "1");
    _ = addTestModule(context, dfa_prediction, "test_dfa_prediction", "Run DFA prediction doctest cases");

    const multistatement = base(context, "test_llstar_multistatement", "tests/doctest/parser/test_llstar_multistatement.cpp");
    addFullParserSources(context, multistatement, false);
    _ = addTestModule(context, multistatement, "test_multistatement", "Debug LL(*) multi-statement parsing (Phase 6.2)");

    const control_flow = base(context, "test_llstar_control_flow", "tests/doctest/parser/test_llstar_control_flow.cpp");
    addFullParserSources(context, control_flow, false);
    _ = addTestModule(context, control_flow, "test_control_flow", "Debug LL(*) control flow parsing (Phase 6.2)");

    const minimal_parse = base(context, "test_minimal_parse", "tests/doctest/parser/test_minimal_parse.cpp");
    addFullParserSources(context, minimal_parse, false);
    minimal_parse.root_module.addIncludePath(b.path("include"));
    _ = addTestModule(context, minimal_parse, "test_minimal", "Run minimal LL(*) parser doctest cases");

    const debug_predict = base(context, "test_debug_predict", "tests/doctest/parser/test_debug_predict.cpp");
    addFullParserSources(context, debug_predict, false);
    _ = addTestModule(context, debug_predict, "test_debug", "Run alternative prediction doctest case");

    const choice = base(context, "test_choice_element", "tests/doctest/parser/test_choice_element.cpp");
    addFullParserSources(context, choice, false);
    _ = addTestModule(context, choice, "test_choice", "Run choice element doctest cases");

    const if_statement = base(context, "test_if_statement", "tests/doctest/parser/test_if_statement.cpp");
    addFullParserSources(context, if_statement, false);
    _ = addTestModule(context, if_statement, "test-doctest-if-statement", "Run if statement doctest case");

    const defer_statement = base(context, "test_defer_statement", "tests/doctest/parser/test_defer.cpp");
    addFullParserSources(context, defer_statement, false);
    _ = addTestModule(context, defer_statement, "test-doctest-defer", "Run defer statement doctest cases");

    const use_statements = base(context, "test_use_statements", "tests/doctest/parser/test_use_statements.cpp");
    addFullParserSources(context, use_statements, false);
    _ = addTestModule(context, use_statements, "test-doctest-use-statements", "Run module import declaration doctest cases");

    const lambda_advanced_contexts = base(context, "test_lambda_advanced_contexts", "tests/doctest/parser/lambda_advanced_contexts_test.cpp");
    addFullParserSources(context, lambda_advanced_contexts, false);
    const lambda_advanced_contexts_run = addTestModule(context, lambda_advanced_contexts, "test-doctest-lambda-advanced-contexts", "Run lambda advanced context doctest cases");
    b.step("test-lambda-advanced-contexts", "Run lambda advanced context doctest cases").dependOn(lambda_advanced_contexts_run);

    const module_coverage = base(context, "test_module_coverage", "tests/doctest/module/module_coverage_test.cpp");
    module_coverage.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    module_coverage.root_module.addIncludePath(b.path("src"));
    compiler_core.addCompilerCoreModule(b, module_coverage, context.base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, module_coverage, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, module_coverage, context.base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, module_coverage, context.base.c_flags, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, module_coverage, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, module_coverage, context.base.c_flags, context.base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, module_coverage, context.base.c_flags, context.base.cpp_flags, true, true, true);
    module_coverage.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = context.base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, module_coverage, context.base.target.result, context.base.cpp_flags, context.base.use_libsodium, .{});
    _ = addTestModule(context, module_coverage, "test-doctest-module-coverage", "Run module declaration and API doctest cases");

    const nested_modules = base(context, "test_nested_modules", "tests/doctest/module/nested_modules_test.cpp");
    nested_modules.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    nested_modules.root_module.addIncludePath(b.path("src"));
    compiler_core.addCompilerCoreModule(b, nested_modules, context.base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, nested_modules, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, nested_modules, context.base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, nested_modules, context.base.c_flags, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, nested_modules, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, nested_modules, context.base.c_flags, context.base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, nested_modules, context.base.c_flags, context.base.cpp_flags, true, true, true);
    nested_modules.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = context.base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, nested_modules, context.base.target.result, context.base.cpp_flags, context.base.use_libsodium, .{});
    _ = addTestModule(context, nested_modules, "test-doctest-nested-modules", "Run nested module doctest cases");

    const lexer_parser_batch = base(context, "test_w15_lexer_parser_batch", "tests/doctest/integration/test_w15_lexer_parser_batch.cpp");
    addFullParserSources(context, lexer_parser_batch, false);
    _ = addTestModule(context, lexer_parser_batch, "test-w15-lexer-parser-batch", "Run the VJ example lexer and parser batch test");

    const unregistered_parser_tests = .{
        "test_advanced_features",
        "test_advanced_operators",
        "test_ast_clone",
        "test_ast_compare",
        "test_ast_mutate",
        "test_ast_visitor",
        "test_ast_visualizer",
        "test_error_suggest",
        "test_exception_parsing",
        "test_export_parsing",
        "test_for_loop_enhancements",
        "test_for_loops",
        "test_func_type_syntax",
        "test_import",
        "test_interface_parsing",
        "test_interface_parsing_simple",
        "test_module_parsing",
        "test_minimal_bench",
        "test_type_alias_coverage",
        "test_operators",
        "test_parser",
        "test_scope_resolution",
        "test_string_interpolation",
        "test_try_catch",
        "test_visibility",
    };
    inline for (unregistered_parser_tests) |test_name| {
        const source = std.fmt.allocPrint(b.allocator, "tests/doctest/parser/{s}.cpp", .{test_name}) catch @panic("out of memory");
        const executable_name = std.fmt.allocPrint(b.allocator, "test_doctest_parser_{s}", .{test_name}) catch @panic("out of memory");
        const step_suffix = std.mem.replaceOwned(u8, b.allocator, test_name[5..], "_", "-") catch @panic("out of memory");
        const step_name = std.fmt.allocPrint(b.allocator, "test-doctest-parser-{s}", .{step_suffix}) catch @panic("out of memory");
        const description = std.fmt.allocPrint(b.allocator, "Run {s} parser doctest cases", .{test_name}) catch @panic("out of memory");
        const parser_test = base(context, executable_name, source);
        addFullParserSources(context, parser_test, true);
        if (std.mem.eql(u8, test_name, "test_advanced_features")) {
            for ([_][]const u8{
                "src/semantic/comptime_eval.cpp",
                "src/semantic/comptime_eval_interop.cpp",
                "src/semantic/macro_expand.cpp",
                "src/semantic/macro_expand_interop.cpp",
            }) |dependency| {
                parser_test.root_module.addCSourceFile(.{ .file = b.path(dependency), .flags = context.base.cpp_flags });
            }
        }
        if (std.mem.eql(u8, test_name, "test_ast_visualizer")) {
            parser_test.root_module.addCSourceFile(.{ .file = b.path("src/format/formatter.cpp"), .flags = context.base.cpp_flags });
        }
        const registered_step = addTestModule(context, parser_test, step_name, description);
        if (std.mem.eql(u8, test_name, "test_type_alias_coverage")) {
            b.step("test-type-alias-coverage", "Run type alias coverage doctest cases")
                .dependOn(registered_step);
        }
    }

    context.aggregate_test_step.dependOn(token_stream_run);
    context.aggregate_test_step.dependOn(memo_table_run);
    context.aggregate_test_step.dependOn(parse_state_run);
    context.aggregate_test_step.dependOn(grammar_run);
    context.aggregate_test_step.dependOn(vj_grammar_run);
    context.aggregate_test_step.dependOn(llstar_parser_run);
    context.aggregate_test_step.dependOn(llstar_statistics_run);

    return .{
        .vj_grammar_run = vj_grammar_run,
        .llstar_parser_run = llstar_parser_run,
    };
}
