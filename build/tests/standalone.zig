const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");
const platform = @import("../platform.zig");
const doctest = @import("doctest.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    aggregate_test_step: *std.Build.Step,
    doctest_step: *std.Build.Step,
};

pub const Result = struct {
    parser_session_run: *std.Build.Step,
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

    doctest.addIsolatedRunner(b, test_parser_session_exe, cpp_flags);
    test_parser_session_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/doctest/parser/test_parser_session.cpp",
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

    const run_test_parser_session = doctest.addModule(b, context.doctest_step, test_parser_session_exe, "test_parser_session", "Run typed parser session tests");

    const testStress_exe = b.addExecutable(.{
        .name = "testStress",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    doctest.addIsolatedRunner(b, testStress_exe, cpp_flags);
    testStress_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/doctest/stress/test_stress.cpp",
        },

        .flags = cpp_flags,
    });

    testStress_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, testStress_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, testStress_exe, cpp_flags);
    testStress_exe.root_module.link_libc = true;
    testStress_exe.root_module.addIncludePath(b.path("include"));
    testStress_exe.root_module.addIncludePath(b.path("tests"));
    for (platform.getPlatformLibs(target.result)) |lib| {
        testStress_exe.root_module.linkSystemLibrary(lib, .{});
    }
    _ = doctest.addModule(b, context.doctest_step, testStress_exe, "test-stress", "Run stress tests");

    const test_security_exe = b.addExecutable(.{
        .name = "test_security",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    doctest.addIsolatedRunner(b, test_security_exe, cpp_flags);
    test_security_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/doctest/security/test_security.cpp",
        },

        .flags = cpp_flags,
    });

    test_security_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, test_security_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, test_security_exe, cpp_flags);
    test_security_exe.root_module.link_libc = true;
    test_security_exe.root_module.addIncludePath(b.path("include"));
    test_security_exe.root_module.addIncludePath(b.path("tests"));
    _ = doctest.addModule(b, context.doctest_step, test_security_exe, "test-security", "Run security tests");

    aggregate_test_step.dependOn(run_test_parser_session);
    return .{ .parser_session_run = run_test_parser_session };
}
