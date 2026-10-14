const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    aggregate_test_step: *std.Build.Step,
    language_contract_step: *std.Build.Step,
};

pub fn addSteps(context: *const Context) void {
    const b = context.base.build;
    const target = context.base.target;
    const optimize = context.base.optimize;
    const c_flags = context.base.c_flags;
    const cpp_flags = context.base.cpp_flags;

    // Semantic error tests
    const test_semantic_error_exe = b.addExecutable(.{
        .name = "test_semantic_error",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_semantic_error_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_semantic_error.cpp",
        },

        .flags = cpp_flags,
    });
    test_semantic_error_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic_error.cpp"), .flags = cpp_flags });
    test_semantic_error_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/semantic_error_interop.cpp"), .flags = cpp_flags });
    test_semantic_error_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type.cpp"), .flags = cpp_flags });
    test_semantic_error_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_impl_interop.cpp"), .flags = cpp_flags });
    test_semantic_error_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_interner.cpp"), .flags = cpp_flags });
    test_semantic_error_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_interop.cpp"), .flags = cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, test_semantic_error_exe, cpp_flags);
    test_semantic_error_exe.root_module.linkSystemLibrary("c++", .{});
    test_semantic_error_exe.root_module.link_libc = true;
    test_semantic_error_exe.root_module.addIncludePath(b.path("include"));
    test_semantic_error_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_semantic_error = b.addRunArtifact(test_semantic_error_exe);

    const test_semantic_error_step = b.step("test-semantic-error", "Run semantic error tests");
    test_semantic_error_step.dependOn(&run_test_semantic_error.step);

    // Type guard tests
    const test_type_guard_exe = b.addExecutable(.{
        .name = "test_type_guard",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_type_guard_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_type_guard.cpp",
        },

        .flags = cpp_flags,
    });
    test_type_guard_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_guard.cpp"), .flags = cpp_flags });
    test_type_guard_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_guard_interop.cpp"), .flags = cpp_flags });
    test_type_guard_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type.cpp"), .flags = cpp_flags });
    test_type_guard_exe.root_module.addCSourceFile(.{ .file = b.path("src/semantic/type_impl_interop.cpp"), .flags = cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, test_type_guard_exe, cpp_flags);
    test_type_guard_exe.root_module.linkSystemLibrary("c++", .{});
    test_type_guard_exe.root_module.link_libc = true;
    test_type_guard_exe.root_module.addIncludePath(b.path("include"));
    test_type_guard_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_type_guard = b.addRunArtifact(test_type_guard_exe);

    const test_type_guard_step = b.step("test-type-guard", "Run type guard tests");
    test_type_guard_step.dependOn(&run_test_type_guard.step);

    // Infinite loop detection test
    const test_infinite_loop_exe = b.addExecutable(.{
        .name = "test_infinite_loop",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_infinite_loop_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_infinite_loop.cpp",
        },

        .flags = cpp_flags,
    });

    test_infinite_loop_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, test_infinite_loop_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, test_infinite_loop_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, test_infinite_loop_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, test_infinite_loop_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, test_infinite_loop_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, test_infinite_loop_exe, c_flags, cpp_flags, true, true, true);
    test_infinite_loop_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = cpp_flags });
    test_infinite_loop_exe.root_module.link_libc = true;
    test_infinite_loop_exe.root_module.addIncludePath(b.path("include"));
    test_infinite_loop_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_infinite_loop = b.addRunArtifact(test_infinite_loop_exe);

    const test_infinite_loop_step = b.step("test-infinite-loop", "Run infinite loop detection tests");
    test_infinite_loop_step.dependOn(&run_test_infinite_loop.step);
}
