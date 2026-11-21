const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");
const build_tools = @import("../tools.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    tools_context: *const build_tools.Context,
    aggregate_test_step: *std.Build.Step,
};

pub const Result = struct {
    install_vjpm_artifact: *std.Build.Step.InstallArtifact,
    install_vjfmt_artifact: *std.Build.Step.InstallArtifact,
    semantic_analyzer_run: *std.Build.Step.Run,
};

pub fn addSteps(context: *const Context) Result {
    const b = context.base.build;
    const target = context.base.target;
    const optimize = context.base.optimize;
    const c_flags = context.base.c_flags;
    const cpp_flags = context.base.cpp_flags;

    // Semantic Analyzer integration tests
    const test_semantic_analyzer_exe = b.addExecutable(.{
        .name = "test_semantic_analyzer",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    // Exercise the same semantic owner as the canonical component product.
    test_semantic_analyzer_exe.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    test_semantic_analyzer_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_semantic_analyzer.cpp",
        },

        .flags = cpp_flags,
    });

    compiler_core.addCompilerCoreModule(b, test_semantic_analyzer_exe, cpp_flags);
    test_semantic_analyzer_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, test_semantic_analyzer_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, test_semantic_analyzer_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, test_semantic_analyzer_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, test_semantic_analyzer_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, test_semantic_analyzer_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, test_semantic_analyzer_exe, c_flags, cpp_flags, true, true, true);
    test_semantic_analyzer_exe.root_module.link_libc = true;
    test_semantic_analyzer_exe.root_module.addIncludePath(b.path("include"));
    test_semantic_analyzer_exe.root_module.addIncludePath(b.path("src"));
    test_semantic_analyzer_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_semantic_analyzer = b.addRunArtifact(test_semantic_analyzer_exe);

    // Lambda semantic tests
    const testLambda_semantic_exe = b.addExecutable(.{
        .name = "testLambda_semantic",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    testLambda_semantic_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_lambda_semantic.cpp",
        },

        .flags = cpp_flags,
    });

    compiler_core.addCompilerCoreModule(b, testLambda_semantic_exe, cpp_flags);
    testLambda_semantic_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, testLambda_semantic_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, testLambda_semantic_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, testLambda_semantic_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, testLambda_semantic_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, testLambda_semantic_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, testLambda_semantic_exe, c_flags, cpp_flags, true, true, true);
    testLambda_semantic_exe.root_module.link_libc = true;
    testLambda_semantic_exe.root_module.addIncludePath(b.path("include"));
    testLambda_semantic_exe.root_module.addIncludePath(b.path("tests"));
    const run_testLambda_semantic = b.addRunArtifact(testLambda_semantic_exe);

    // Lambda type system tests
    const testLambda_type_system_exe = b.addExecutable(.{
        .name = "testLambda_type_system",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    testLambda_type_system_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_lambda_type_system.cpp",
        },

        .flags = cpp_flags,
    });

    testLambda_type_system_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreSemantic(b, testLambda_type_system_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreLexer(b, testLambda_type_system_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, testLambda_type_system_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, testLambda_type_system_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, testLambda_type_system_exe, cpp_flags, true, true);
    testLambda_type_system_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = cpp_flags });
    testLambda_type_system_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_resolver.cpp"), .flags = cpp_flags });
    testLambda_type_system_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_manifest.cpp"), .flags = cpp_flags });
    compiler_core.addCompilerCoreUtils(b, testLambda_type_system_exe, c_flags, cpp_flags, true, true, true);
    testLambda_type_system_exe.root_module.link_libc = true;
    testLambda_type_system_exe.root_module.addIncludePath(b.path("include"));
    testLambda_type_system_exe.root_module.addIncludePath(b.path("tests"));
    const run_testLambda_type_system = b.addRunArtifact(testLambda_type_system_exe);

    // Lambda advanced contexts tests
    const testLambda_advanced_contexts_exe = b.addExecutable(.{
        .name = "testLambda_advanced_contexts",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    testLambda_advanced_contexts_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_lambda_advanced_contexts.cpp",
        },

        .flags = cpp_flags,
    });

    compiler_core.addCompilerCoreModule(b, testLambda_advanced_contexts_exe, cpp_flags);
    testLambda_advanced_contexts_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, testLambda_advanced_contexts_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, testLambda_advanced_contexts_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, testLambda_advanced_contexts_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, testLambda_advanced_contexts_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, testLambda_advanced_contexts_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, testLambda_advanced_contexts_exe, c_flags, cpp_flags, true, true, true);
    testLambda_advanced_contexts_exe.root_module.link_libc = true;
    testLambda_advanced_contexts_exe.root_module.addIncludePath(b.path("include"));
    testLambda_advanced_contexts_exe.root_module.addIncludePath(b.path("tests"));
    const run_testLambda_advanced_contexts = b.addRunArtifact(testLambda_advanced_contexts_exe);

    // Linter tests
    const test_linter_exe = b.addExecutable(.{
        .name = "test_linter",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_linter_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "src/vendor/yyjson/src/yyjson.c",
        },

        .flags = c_flags,
    });

    test_linter_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_linter.cpp",
        },

        .flags = cpp_flags,
    });

    test_linter_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, test_linter_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, test_linter_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, test_linter_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, test_linter_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, test_linter_exe, c_flags, cpp_flags, true);
    compiler_core.addCompilerCoreUtils(b, test_linter_exe, c_flags, cpp_flags, true, true, true);
    test_linter_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = cpp_flags });
    test_linter_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_resolver.cpp"), .flags = cpp_flags });
    test_linter_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/package_manifest.cpp"), .flags = cpp_flags });
    test_linter_exe.root_module.link_libc = true;
    test_linter_exe.root_module.addIncludePath(b.path("include"));
    test_linter_exe.root_module.addIncludePath(b.path("tests"));
    test_linter_exe.root_module.addIncludePath(b.path("src"));
    test_linter_exe.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    const run_test_linter = b.addRunArtifact(test_linter_exe);

    const testLambda_semantic_step = b.step("test-lambda-semantic", "Run lambda semantic analysis tests");
    testLambda_semantic_step.dependOn(&run_testLambda_semantic.step);
    const testLambda_type_system_step = b.step("test-lambda-type-system", "Run lambda type system tests");
    testLambda_type_system_step.dependOn(&run_testLambda_type_system.step);
    const testLambda_advanced_contexts_step = b.step("test-lambda-advanced-contexts", "Run lambda advanced contexts tests");
    testLambda_advanced_contexts_step.dependOn(&run_testLambda_advanced_contexts.step);
    const test_linter_step = b.step("test-linter", "Run linter tests");
    test_linter_step.dependOn(&run_test_linter.step);

    const auxiliary = build_tools.addAuxiliarySteps(context.tools_context);

    context.aggregate_test_step.dependOn(&run_test_semantic_analyzer.step);
    context.aggregate_test_step.dependOn(&run_testLambda_semantic.step);
    context.aggregate_test_step.dependOn(&run_testLambda_type_system.step);
    context.aggregate_test_step.dependOn(&run_testLambda_advanced_contexts.step);
    context.aggregate_test_step.dependOn(&run_test_linter.step);
    return .{
        .install_vjpm_artifact = auxiliary.vjpm,
        .install_vjfmt_artifact = auxiliary.vjfmt,
        .semantic_analyzer_run = run_test_semantic_analyzer,
    };
}
