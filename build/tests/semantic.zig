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
    const install_aux_tools = context.base.install_aux_tools;
    const package_manager_entrypoint = context.base.tool_entrypoints.package_manager;
    const standalone_compiler_entrypoint = context.base.tool_entrypoints.standalone_compiler;
    const project_builder_entrypoint = context.base.tool_entrypoints.project_builder;
    const formatter_entrypoint = context.base.tool_entrypoints.formatter;
    const tools_context = context.tools_context.*;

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

    // ========================================================================
    // Package Manager (vjpm)
    // ========================================================================

    const vjpm_exe = b.addExecutable(.{
        .name = "vjpm",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });

    vjpm_exe.root_module.addCSourceFiles(.{
        .files = &.{
            package_manager_entrypoint,
        },
        .flags = cpp_flags,
    });
    vjpm_exe.root_module.linkSystemLibrary("c++", .{});
    vjpm_exe.root_module.addCSourceFile(.{
        .file = b.path("src/package/package.cpp"),
        .flags = cpp_flags,
    });
    vjpm_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreUtils(b, vjpm_exe, c_flags, cpp_flags, false, false, false);
    compiler_core.addCompilerCorePlatform(b, vjpm_exe, cpp_flags);

    vjpm_exe.root_module.link_libc = true;
    vjpm_exe.root_module.addIncludePath(b.path("include"));

    const install_vjpm_artifact = b.addInstallArtifact(vjpm_exe, .{});
    if (install_aux_tools) b.getInstallStep().dependOn(&install_vjpm_artifact.step);

    const vjpm_run_step = b.step("vjpm", "Build VJ package manager");
    const vjpm_run_cmd = b.addRunArtifact(vjpm_exe);
    vjpm_run_cmd.step.dependOn(&install_vjpm_artifact.step);

    if (b.args) |args| {
        vjpm_run_step.dependOn(&vjpm_run_cmd.step);
        vjpm_run_cmd.addArgs(args);
    } else {
        vjpm_run_step.dependOn(&install_vjpm_artifact.step);
    }

    // ========================================================================
    // Standalone Compiler (vjc)
    // ========================================================================

    const vjc_tool = build_tools.addCoreTool(&tools_context, .{
        .name = "vjc",
        .source_path = standalone_compiler_entrypoint,
        .extra_sources = &.{
            "src/platform/platform.cpp",
            "src/platform/platform_interop.cpp",
            "src/runtime/runtime_layout.cpp",
            "src/runtime/metadata_registry.cpp",
            "src/runtime/metadata_registry_interop.cpp",
            "src/runtime/types.cpp",
            "src/runtime/types_interop.cpp",
        },
        .add_arena_sources = true,
        .add_bytecode_sources = true,
        .add_native_loader_source = true,
    });
    const vjc_exe = vjc_tool.executable;
    const install_vjc_artifact = vjc_tool.install;

    // Build/install vjc by default; only run it when explicit args are supplied.
    const vjc_run_step = b.step("vjc", "Build VJ standalone compiler");
    const vjc_run_cmd = b.addRunArtifact(vjc_exe);
    vjc_run_cmd.step.dependOn(&install_vjc_artifact.step);

    if (b.args) |args| {
        vjc_run_step.dependOn(&vjc_run_cmd.step);
        vjc_run_cmd.addArgs(args);
    } else {
        vjc_run_step.dependOn(&install_vjc_artifact.step);
    }

    // ========================================================================
    // vjbuild - Build Tool
    // ========================================================================

    const vjbuild_tool = build_tools.addCoreTool(&tools_context, .{
        .name = "vjbuild",
        .source_path = project_builder_entrypoint,
    });
    const vjbuild_exe = vjbuild_tool.executable;
    const install_vjbuild_artifact = vjbuild_tool.install;

    // Build/install vjbuild by default; only run it when explicit args are supplied.
    const vjbuild_run_step = b.step("vjbuild", "Build VJ project build tool");
    const vjbuild_run_cmd = b.addRunArtifact(vjbuild_exe);
    vjbuild_run_cmd.step.dependOn(&install_vjbuild_artifact.step);

    if (b.args) |args| {
        vjbuild_run_step.dependOn(&vjbuild_run_cmd.step);
        vjbuild_run_cmd.addArgs(args);
    } else {
        vjbuild_run_step.dependOn(&install_vjbuild_artifact.step);
    }

    // ========================================================================
    // vjfmt - Code Formatter
    // ========================================================================

    const vjfmt_tool = build_tools.addCoreTool(&tools_context, .{
        .name = "vjfmt",
        .source_path = formatter_entrypoint,
        .extra_sources = &.{"src/format/formatter.cpp"},
    });
    const vjfmt_exe = vjfmt_tool.executable;
    const install_vjfmt_artifact = vjfmt_tool.install;

    // Run step for vjfmt (only executes if args are provided)
    const vjfmt_run_step = b.step("vjfmt", "Run VJ code formatter");
    const vjfmt_run_cmd = b.addRunArtifact(vjfmt_exe);
    vjfmt_run_cmd.step.dependOn(&install_vjfmt_artifact.step);

    if (b.args) |args| {
        vjfmt_run_step.dependOn(&vjfmt_run_cmd.step);
        vjfmt_run_cmd.addArgs(args);
    } else {
        // No args provided - just install the binary without running
        vjfmt_run_step.dependOn(&install_vjfmt_artifact.step);
    }

    // ========================================================================

    context.aggregate_test_step.dependOn(&run_test_semantic_analyzer.step);
    context.aggregate_test_step.dependOn(&run_testLambda_semantic.step);
    context.aggregate_test_step.dependOn(&run_testLambda_type_system.step);
    context.aggregate_test_step.dependOn(&run_testLambda_advanced_contexts.step);
    context.aggregate_test_step.dependOn(&run_test_linter.step);
    return .{
        .install_vjpm_artifact = install_vjpm_artifact,
        .install_vjfmt_artifact = install_vjfmt_artifact,
        .semantic_analyzer_run = run_test_semantic_analyzer,
    };
}
