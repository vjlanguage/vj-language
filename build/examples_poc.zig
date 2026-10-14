const std = @import("std");
const compiler_core = @import("compiler_core.zig");
const platform = @import("platform.zig");
const build_context = @import("context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    vj_executable: *std.Build.Step.Compile,
};

pub fn addSteps(context: *const Context) void {
    const b = context.base.build;
    const examples_step = b.step("examples", "Build and run VJ examples");
    const tutorial_examples = [_][]const u8{
        "tutorial/01HelloWorld.vj",  "tutorial/02Variables.vj", "tutorial/03Operators.vj",
        "tutorial/04ControlFlow.vj", "tutorial/05Functions.vj", "tutorial/06ArraysStrings.vj",
        "tutorial/07Structs.vj",
    };
    const demo_examples = [_][]const u8{
        "demos/00Simple.vj", "demos/hello.vj", "demos/deferDemo.vj", "demos/workingDemo.vj",
    };
    for (tutorial_examples ++ demo_examples) |example| {
        const run_example = b.addRunArtifact(context.vj_executable);
        run_example.addArg("run");
        run_example.addFileArg(b.path(b.fmt("examples/{s}", .{example})));
        run_example.setName(b.fmt("run-{s}", .{example}));
        examples_step.dependOn(&run_example.step);
    }

    const fuzz_parser_exe = b.addExecutable(.{
        .name = "fuzz_parser",
        .root_module = b.createModule(.{ .target = context.base.target, .optimize = context.base.optimize }),
    });
    fuzz_parser_exe.root_module.addCSourceFiles(.{ .files = &.{"tests/fuzz/fuzz_parser.cpp"}, .flags = context.base.cpp_flags });
    compiler_core.addCompilerCoreLexer(b, fuzz_parser_exe, &.{}, context.base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, fuzz_parser_exe, context.base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, fuzz_parser_exe, &.{}, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, fuzz_parser_exe, context.base.cpp_flags, true, true);
    compiler_core.addCompilerCoreUtils(b, fuzz_parser_exe, &.{}, context.base.cpp_flags, true, true, false);
    compiler_core.addCompilerCorePlatform(b, fuzz_parser_exe, context.base.cpp_flags);
    fuzz_parser_exe.root_module.linkSystemLibrary("c++", .{});
    fuzz_parser_exe.root_module.addIncludePath(b.path("include"));
    fuzz_parser_exe.root_module.addIncludePath(b.path("tests"));
    fuzz_parser_exe.root_module.link_libc = true;
    const fuzz_parser_run = b.addRunArtifact(fuzz_parser_exe);
    const fuzz_parser_step = b.step("test-fuzz-parser", "Run parser fuzz tests (Phase 4)");
    fuzz_parser_step.dependOn(&fuzz_parser_run.step);

    if (!context.base.use_third_party_all) return;
    const poc_step = b.step("poc-all", "Build all Phase-2 third-party PoC executables");
    const poc_cpp_flags = platform.getCppPlatformFlags(context.base.target.result);
    addPoc(context, poc_step, "poc-fmt", "poc_fmt", "third_party/poc/poc_fmt.cpp", &.{"third_party/vendor/fmt/include"});
    addPoc(context, poc_step, "poc-spdlog", "poc_spdlog", "third_party/poc/poc_spdlog.cpp", &.{ "third_party/vendor/spdlog/include", "third_party/vendor/fmt/include" });
    addPoc(context, poc_step, "poc-cli11", "poc_cli11", "third_party/poc/poc_cli11.cpp", &.{"third_party/vendor/CLI11/include"});
    _ = poc_cpp_flags;
}

fn addPoc(
    context: *const Context,
    aggregate: *std.Build.Step,
    step_name: []const u8,
    artifact_name: []const u8,
    source: []const u8,
    include_paths: []const []const u8,
) void {
    const b = context.base.build;
    const exe = b.addExecutable(.{ .name = artifact_name, .root_module = b.createModule(.{ .target = context.base.target, .optimize = context.base.optimize }) });
    exe.root_module.addCSourceFile(.{ .file = b.path(source), .flags = context.base.cpp_flags });
    for (include_paths) |include_path| exe.root_module.addIncludePath(b.path(include_path));
    exe.root_module.link_libcpp = true;
    const install = b.addInstallArtifact(exe, .{});
    const step = b.step(step_name, b.fmt("Build {s} PoC", .{artifact_name[4..]}));
    step.dependOn(&install.step);
    aggregate.dependOn(&install.step);
}
