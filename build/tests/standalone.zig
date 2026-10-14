const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");
const platform = @import("../platform.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    aggregate_test_step: *std.Build.Step,
};

pub const Result = struct {
    parser_session_run: *std.Build.Step.Run,
};

/// Owns standalone tests that need their own source graph rather than one of
/// the shared frontend/runtime registrars. It also registers their public
/// steps and attaches the parser bridge to the main test aggregate.
pub fn addSteps(context: *const Context) Result {
    const b = context.base.build;
    const target = context.base.target;
    const optimize = context.base.optimize;
    const c_flags = context.base.c_flags;
    const cpp_flags = context.base.cpp_flags;
    const aggregate_test_step = context.aggregate_test_step;

    const test_parser_session_exe = b.addExecutable(.{
        .name = "test_parser_session",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });

    test_parser_session_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/parser/test_parser_session.cpp",
        },

        .flags = cpp_flags,
    });
    test_parser_session_exe.root_module.linkSystemLibrary("c++", .{});

    test_parser_session_exe.root_module.addIncludePath(b.path("include"));
    test_parser_session_exe.root_module.addIncludePath(b.path("tests"));
    compiler_core.addCompilerCoreLexer(b, test_parser_session_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, test_parser_session_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, test_parser_session_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, test_parser_session_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreUtils(b, test_parser_session_exe, c_flags, cpp_flags, true, true, true);
    compiler_core.addCompilerCoreSymbolSupport(b, test_parser_session_exe, cpp_flags);
    test_parser_session_exe.root_module.link_libc = true;

    const test_parser_session_step = b.step("test_parser_session", "Run typed parser session tests");
    const run_test_parser_session = b.addRunArtifact(test_parser_session_exe);
    test_parser_session_step.dependOn(&run_test_parser_session.step);

    const testStress_exe = b.addExecutable(.{
        .name = "testStress",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    testStress_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/stress/test_stress.cpp",
        },

        .flags = cpp_flags,
    });

    testStress_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, testStress_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, testStress_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, testStress_exe, c_flags, cpp_flags, true, false);
    compiler_core.addCompilerCoreLlstarGrammar(b, testStress_exe, cpp_flags, true, false);
    compiler_core.addCompilerCoreUtils(b, testStress_exe, c_flags, cpp_flags, true, true, true);
    testStress_exe.root_module.link_libc = true;
    testStress_exe.root_module.addIncludePath(b.path("include"));
    testStress_exe.root_module.addIncludePath(b.path("tests"));
    for (platform.getPlatformLibs(target.result)) |lib| {
        testStress_exe.root_module.linkSystemLibrary(lib, .{});
    }
    const run_testStress = b.addRunArtifact(testStress_exe);
    const testStress_step = b.step("test-stress", "Run stress tests");
    testStress_step.dependOn(&run_testStress.step);

    const test_security_exe = b.addExecutable(.{
        .name = "test_security",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_security_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/security/test_security.cpp",
        },

        .flags = cpp_flags,
    });

    test_security_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, test_security_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, test_security_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, test_security_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, test_security_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, test_security_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, test_security_exe, c_flags, cpp_flags, true, true, true);
    test_security_exe.root_module.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = cpp_flags });
    test_security_exe.root_module.link_libc = true;
    test_security_exe.root_module.addIncludePath(b.path("include"));
    test_security_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_security = b.addRunArtifact(test_security_exe);
    const test_security_step = b.step("test-security", "Run security tests");
    test_security_step.dependOn(&run_test_security.step);

    aggregate_test_step.dependOn(&run_test_parser_session.step);
    return .{ .parser_session_run = run_test_parser_session };
}
