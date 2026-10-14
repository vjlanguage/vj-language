const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    aggregate_test_step: *std.Build.Step,
};

pub const Result = struct {
    vj_grammar_run: *std.Build.Step.Run,
    llstar_parser_run: *std.Build.Step.Run,
};

fn finish(
    context: *const Context,
    name: []const u8,
    description: []const u8,
    executable: *std.Build.Step.Compile,
) *std.Build.Step.Run {
    const run = context.base.build.addRunArtifact(executable);
    const step = context.base.build.step(name, description);
    step.dependOn(&run.step);
    return run;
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

    const token_stream = base(context, "test_token_stream", "tests/parser/test_token_stream.cpp");
    compiler_core.addCompilerCorePlatform(b, token_stream, context.base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, token_stream, context.base.c_flags, context.base.cpp_flags, false, false, false);
    compiler_core.addCompilerCoreLexer(b, token_stream, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, token_stream, context.base.cpp_flags, false, true, false, false, false);
    token_stream.root_module.addCSourceFile(.{ .file = b.path("src/parser/token_stream.cpp"), .flags = context.base.cpp_flags });
    token_stream.root_module.addCSourceFile(.{ .file = b.path("src/parser/token_stream_interop.cpp"), .flags = context.base.cpp_flags });
    for (compiler_core.getPlatformLibs(context.base.target.result)) |lib| token_stream.root_module.linkSystemLibrary(lib, .{});
    const token_stream_run = finish(context, "test_token_stream", "Run token stream tests", token_stream);

    const memo_table = base(context, "test_memo_table", "tests/parser/test_memo_table.cpp");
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
    const memo_table_run = finish(context, "test_memo_table", "Run memoization table tests", memo_table);

    const parse_state = base(context, "test_parse_state", "tests/parser/test_parse_state.cpp");
    compiler_core.addCompilerCoreUtils(b, parse_state, context.base.c_flags, context.base.cpp_flags, false, false, false);
    compiler_core.addCompilerCoreLexer(b, parse_state, context.base.c_flags, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, parse_state, context.base.cpp_flags, false, true, false, false, false);
    for ([_][]const u8{ "token_stream", "token_stream_interop", "memo_table", "memo_table_interop", "dfa_state", "parse_state", "parse_state_interop", "parse_state_handle" }) |source| {
        parse_state.root_module.addCSourceFile(.{ .file = b.path(b.fmt("src/parser/{s}.cpp", .{source})), .flags = context.base.cpp_flags });
    }
    const parse_state_run = finish(context, "test_parse_state", "Run parse state tests", parse_state);

    const grammar = base(context, "test_grammar", "tests/parser/test_grammar.cpp");
    compiler_core.addCompilerCoreArenaOnly(b, grammar, context.base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, grammar, context.base.c_flags, context.base.cpp_flags);
    grammar.root_module.addCSourceFiles(.{
        .files = &.{
            "src/parser/grammar.cpp",
            "src/parser/grammar_interop.cpp",
        },
        .flags = context.base.cpp_flags,
    });
    const grammar_run = finish(context, "test_grammar", "Run grammar API tests", grammar);

    const vj_grammar = base(context, "test_vj_grammar", "tests/parser/test_vj_grammar.cpp");
    addFullParserSources(context, vj_grammar, false);
    const vj_grammar_run = finish(context, "test_vj_grammar", "Run VJ language grammar tests", vj_grammar);

    const llstar_parser = base(context, "test_llstar_parser", "tests/parser/test_llstar_parser.cpp");
    addFullParserSources(context, llstar_parser, true);
    const llstar_parser_run = finish(context, "test_llstar_parser", "Run LL(*) parser tests", llstar_parser);

    const llstar_statistics = base(context, "test_llstar_statistics", "tests/parser/test_llstar_statistics.cpp");
    addFullParserSources(context, llstar_statistics, false);
    llstar_statistics.root_module.addCMacro("VJ_ENABLE_PARSER_STATS", "1");
    const llstar_statistics_run = finish(context, "test_llstar_statistics", "Run LL(*) parser statistics tests", llstar_statistics);

    const multistatement = base(context, "test_llstar_multistatement", "tests/parser/test_llstar_multistatement.cpp");
    addFullParserSources(context, multistatement, false);
    const multistatement_run = finish(context, "test_multistatement", "Debug LL(*) multi-statement parsing (Phase 6.2)", multistatement);

    const control_flow = base(context, "test_llstar_control_flow", "tests/parser/test_llstar_control_flow.cpp");
    addFullParserSources(context, control_flow, false);
    const control_flow_run = finish(context, "test_control_flow", "Debug LL(*) control flow parsing (Phase 6.2)", control_flow);

    const minimal_parse = base(context, "test_minimal_parse", "tests/parser/test_minimal_parse.cpp");
    addFullParserSources(context, minimal_parse, false);
    minimal_parse.root_module.addIncludePath(b.path("include"));
    const minimal_parse_run = finish(context, "test_minimal", "Run minimal LL(*) parser debug test (Phase 6.2)", minimal_parse);

    const debug_predict = base(context, "test_debug_predict", "tests/parser/test_debug_predict.cpp");
    addFullParserSources(context, debug_predict, false);
    const debug_predict_run = finish(context, "test_debug", "Run debug alternative prediction test", debug_predict);

    const choice = base(context, "test_choice_element", "tests/parser/test_choice_element.cpp");
    addFullParserSources(context, choice, false);
    const choice_run = finish(context, "test_choice", "Run choice element test", choice);

    context.aggregate_test_step.dependOn(&token_stream_run.step);
    context.aggregate_test_step.dependOn(&memo_table_run.step);
    context.aggregate_test_step.dependOn(&parse_state_run.step);
    context.aggregate_test_step.dependOn(&grammar_run.step);
    context.aggregate_test_step.dependOn(&vj_grammar_run.step);
    context.aggregate_test_step.dependOn(&llstar_parser_run.step);
    context.aggregate_test_step.dependOn(&llstar_statistics_run.step);

    _ = multistatement_run;
    _ = control_flow_run;
    _ = minimal_parse_run;
    _ = debug_predict_run;
    _ = choice_run;

    return .{
        .vj_grammar_run = vj_grammar_run,
        .llstar_parser_run = llstar_parser_run,
    };
}
