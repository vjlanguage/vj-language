const std = @import("std");
const compiler_core = @import("../compiler_core.zig");
const build_context = @import("../context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
};

pub fn addSteps(context: *const Context) void {
    const b = context.base.build;
    const target = context.base.target;
    const optimize = context.base.optimize;
    const c_flags = context.base.c_flags;
    const cpp_flags = context.base.cpp_flags;

    const test_type_infer_exe = b.addExecutable(.{
        .name = "test_type_infer",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_type_infer_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/semantic/test_type_infer.cpp",
        },

        .flags = cpp_flags,
    });
    test_type_infer_exe.root_module.linkSystemLibrary("c++", .{});
    compiler_core.addCompilerCoreLexer(b, test_type_infer_exe, c_flags, cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, test_type_infer_exe, cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, test_type_infer_exe, c_flags, cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, test_type_infer_exe, cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, test_type_infer_exe, c_flags, cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, test_type_infer_exe, c_flags, cpp_flags, true, true, true);
    compiler_core.addCompilerCoreModule(b, test_type_infer_exe, cpp_flags);
    test_type_infer_exe.root_module.link_libc = true;
    test_type_infer_exe.root_module.addIncludePath(b.path("include"));
    test_type_infer_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_type_infer = b.addRunArtifact(test_type_infer_exe);

    const test_type_infer_step = b.step("test-type-infer", "Run type inference tests");
    test_type_infer_step.dependOn(&run_test_type_infer.step);


}
