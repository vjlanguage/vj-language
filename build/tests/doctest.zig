const std = @import("std");
const build_context = @import("../context.zig");
const compiler_core = @import("../compiler_core.zig");

pub fn addIsolatedRunner(b: *std.Build, exe: *std.Build.Step.Compile, cpp_flags: []const []const u8) void {
    exe.root_module.addSystemIncludePath(b.path("third_party/vendor/doctest"));
    exe.root_module.addIncludePath(b.path("engine/cpp/tests"));
    exe.root_module.addIncludePath(b.path("tests/doctest/engine"));
    const runner_flags = std.mem.concat(b.allocator, []const u8, &.{
        cpp_flags,
        &.{"-fexceptions"},
    }) catch @panic("out of memory");
    exe.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/isolated_main.cpp",
        "tests/doctest/engine/isolated_doctest.cpp",
    }, .flags = runner_flags });
}

/// Register a focused invocation and a separate unfiltered run for aggregates.
pub fn addModule(
    b: *std.Build,
    all: *std.Build.Step,
    exe: *std.Build.Step.Compile,
    name: []const u8,
    description: []const u8,
) *std.Build.Step {
    const focused_run = b.addRunArtifact(exe);
    if (b.args) |args| focused_run.addArgs(args);
    b.step(name, description).dependOn(&focused_run.step);

    const full_run = &b.addRunArtifact(exe).step;
    all.dependOn(full_run);
    return full_run;
}

pub fn addModuleWithEnvironment(
    b: *std.Build,
    all: *std.Build.Step,
    exe: *std.Build.Step.Compile,
    name: []const u8,
    description: []const u8,
    key: []const u8,
    value: []const u8,
    artifact_root: []const u8,
) *std.Build.Step {
    const focused_run = b.addRunArtifact(exe);
    focused_run.setEnvironmentVariable(key, value);
    focused_run.setEnvironmentVariable("VJ_ARTIFACT_ROOT", artifact_root);
    if (b.args) |args| focused_run.addArgs(args);
    b.step(name, description).dependOn(&focused_run.step);

    const full_run = b.addRunArtifact(exe);
    full_run.setEnvironmentVariable(key, value);
    full_run.setEnvironmentVariable("VJ_ARTIFACT_ROOT", artifact_root);
    all.dependOn(&full_run.step);
    return &full_run.step;
}

pub fn addSteps(base: *const build_context.BuildContext, all: *std.Build.Step) void {
    const b = base.build;
    const isolated_runner = b.addExecutable(.{
        .name = "test_doctest_isolated_runner",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, isolated_runner, base.cpp_flags);
    isolated_runner.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/isolated_module_runner_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        isolated_runner,
        "test-doctest-isolated-runner",
        "Run isolated doctest runner contract cases",
    );

    const strength_reduce = b.addExecutable(.{
        .name = "test_doctest_ir_strength_reduce",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, strength_reduce, base.cpp_flags);
    strength_reduce.root_module.addIncludePath(b.path("include"));
    strength_reduce.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/strength_reduce_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, strength_reduce, base.cpp_flags);
    strength_reduce.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/strength_reduce.cpp",
        "src/codegen/strength_reduce_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        strength_reduce,
        "test-doctest-ir-strength-reduce",
        "Run strength reduction doctest cases",
    );

    const ssa_edge_cases = b.addExecutable(.{
        .name = "test_doctest_ir_ssa_edge_cases",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ssa_edge_cases, base.cpp_flags);
    ssa_edge_cases.root_module.addIncludePath(b.path("include"));
    ssa_edge_cases.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/ssa_edge_cases_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, ssa_edge_cases, base.cpp_flags);
    ssa_edge_cases.root_module.addCSourceFiles(.{ .files = &.{
        "src/ir/cfg.cpp",
        "src/ir/cfg_interop.cpp",
        "src/ir/ssa.cpp",
        "src/ir/ssa_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        ssa_edge_cases,
        "test-doctest-ir-ssa-edge-cases",
        "Run SSA edge-case doctest cases",
    );

    const ssa = b.addExecutable(.{
        .name = "test_doctest_ir_ssa",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ssa, base.cpp_flags);
    ssa.root_module.addIncludePath(b.path("include"));
    ssa.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/ssa_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, ssa, base.cpp_flags);
    ssa.root_module.addCSourceFiles(.{ .files = &.{
        "src/ir/cfg.cpp",
        "src/ir/cfg_interop.cpp",
        "src/ir/ssa.cpp",
        "src/ir/ssa_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, ssa, "test-doctest-ir-ssa", "Run SSA doctest cases");

    const ssa_opt = b.addExecutable(.{
        .name = "test_doctest_ir_ssa_opt",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ssa_opt, base.cpp_flags);
    ssa_opt.root_module.addIncludePath(b.path("include"));
    ssa_opt.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/ssa_opt_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, ssa_opt, base.cpp_flags);
    ssa_opt.root_module.addCSourceFiles(.{ .files = &.{
        "src/ir/ssa_opt.cpp",
        "src/ir/ssa_opt_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, ssa_opt, "test-doctest-ir-ssa-opt", "Run SSA optimization doctest cases");

    const const_prop = b.addExecutable(.{
        .name = "test_doctest_ir_const_prop",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, const_prop, base.cpp_flags);
    const_prop.root_module.addIncludePath(b.path("include"));
    const_prop.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/const_prop_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, const_prop, base.cpp_flags);
    const_prop.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/const_prop.cpp",
        "src/codegen/const_prop_interop.cpp",
        "src/codegen/constant_fold.cpp",
        "src/codegen/constant_fold_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        const_prop,
        "test-doctest-ir-const-prop",
        "Run constant propagation doctest cases",
    );

    const constant_fold = b.addExecutable(.{
        .name = "test_doctest_ir_constant_fold",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, constant_fold, base.cpp_flags);
    constant_fold.root_module.addIncludePath(b.path("include"));
    constant_fold.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/constant_fold_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, constant_fold, base.cpp_flags);
    constant_fold.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/constant_fold.cpp",
        "src/codegen/constant_fold_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        constant_fold,
        "test-doctest-ir-constant-fold",
        "Run constant folding doctest cases",
    );

    const opt_pass = b.addExecutable(.{
        .name = "test_doctest_ir_opt_pass",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, opt_pass, base.cpp_flags);
    opt_pass.root_module.addIncludePath(b.path("include"));
    opt_pass.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/opt_pass_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, opt_pass, base.cpp_flags);
    opt_pass.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/opt_pass.cpp",
        "src/codegen/opt_pass_interop.cpp",
        "src/codegen/codegen_passes.cpp",
        "src/codegen/dce.cpp",
        "src/codegen/dce_interop.cpp",
        "src/codegen/cse.cpp",
        "src/codegen/cse_interop.cpp",
        "src/codegen/copy_prop.cpp",
        "src/codegen/copy_prop_interop.cpp",
        "src/codegen/constant_fold.cpp",
        "src/codegen/constant_fold_interop.cpp",
        "src/codegen/const_prop.cpp",
        "src/codegen/const_prop_interop.cpp",
        "src/codegen/algebraic.cpp",
        "src/codegen/algebraic_interop.cpp",
        "src/codegen/strength_reduce.cpp",
        "src/codegen/strength_reduce_interop.cpp",
        "src/codegen/loop_opt.cpp",
        "src/codegen/loop_opt_interop.cpp",
        "src/codegen/pgo.cpp",
        "src/codegen/pgo_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        opt_pass,
        "test-doctest-ir-opt-pass",
        "Run optimization pass manager doctest cases",
    );

    const dce = b.addExecutable(.{
        .name = "test_doctest_ir_dce",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, dce, base.cpp_flags);
    dce.root_module.addIncludePath(b.path("include"));
    dce.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/dce_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, dce, base.cpp_flags);
    dce.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/dce.cpp",
        "src/codegen/dce_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, dce, "test-doctest-ir-dce", "Run dead code elimination doctest cases");

    const cse = b.addExecutable(.{
        .name = "test_doctest_ir_cse",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, cse, base.cpp_flags);
    cse.root_module.addIncludePath(b.path("include"));
    cse.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/cse_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, cse, base.cpp_flags);
    cse.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/cse.cpp",
        "src/codegen/cse_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, cse, "test-doctest-ir-cse", "Run common subexpression elimination doctest cases");

    const copy_prop = b.addExecutable(.{
        .name = "test_doctest_ir_copy_prop",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, copy_prop, base.cpp_flags);
    copy_prop.root_module.addIncludePath(b.path("include"));
    copy_prop.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/copy_prop_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, copy_prop, base.cpp_flags);
    copy_prop.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/copy_prop.cpp",
        "src/codegen/copy_prop_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        copy_prop,
        "test-doctest-ir-copy-prop",
        "Run copy propagation doctest cases",
    );

    const algebraic = b.addExecutable(.{
        .name = "test_doctest_ir_algebraic",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, algebraic, base.cpp_flags);
    algebraic.root_module.addIncludePath(b.path("include"));
    algebraic.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/algebraic_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, algebraic, base.cpp_flags);
    algebraic.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/algebraic.cpp",
        "src/codegen/algebraic_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        algebraic,
        "test-doctest-ir-algebraic",
        "Run algebraic simplification doctest cases",
    );

    const ir_cfg = b.addExecutable(.{
        .name = "test_doctest_ir_cfg",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ir_cfg, base.cpp_flags);
    ir_cfg.root_module.addIncludePath(b.path("include"));
    ir_cfg.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/cfg_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, ir_cfg, base.cpp_flags);
    ir_cfg.root_module.addCSourceFiles(.{ .files = &.{
        "src/ir/cfg.cpp",
        "src/ir/cfg_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        ir_cfg,
        "test-doctest-ir-cfg",
        "Run IR CFG doctest cases",
    );

    const ir_instructions = b.addExecutable(.{
        .name = "test_doctest_ir_instructions",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ir_instructions, base.cpp_flags);
    ir_instructions.root_module.addIncludePath(b.path("include"));
    ir_instructions.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/instructions_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, ir_instructions, base.cpp_flags);
    ir_instructions.root_module.addCSourceFiles(.{ .files = &.{
        "src/ir/cfg.cpp",
        "src/ir/cfg_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        ir_instructions,
        "test-doctest-ir-instructions",
        "Run IR instruction doctest cases",
    );

    const compiler_worker = b.addExecutable(.{
        .name = "test_doctest_compiler_worker",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, compiler_worker, base.cpp_flags);
    compiler_worker.root_module.addIncludePath(b.path("include"));
    compiler_worker.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/compiler/compiler_worker_test.cpp",
        "src/compiler/compiler_worker.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        compiler_worker,
        "test-doctest-compiler-worker",
        "Run compiler worker doctest cases",
    );

    const exception_in_handlers = b.addExecutable(.{
        .name = "test_doctest_exception_in_handlers",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, exception_in_handlers, base.cpp_flags);
    exception_in_handlers.root_module.addIncludePath(b.path("include"));
    exception_in_handlers.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/exception_in_handlers_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, exception_in_handlers, base.cpp_flags, "exceptions");
    _ = addModule(
        b,
        all,
        exception_in_handlers,
        "test-doctest-exception-in-handlers",
        "Run exception handler doctest cases",
    );

    const finally_execution = b.addExecutable(.{
        .name = "test_doctest_finally_execution",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, finally_execution, base.cpp_flags);
    finally_execution.root_module.addIncludePath(b.path("include"));
    finally_execution.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/finally_execution_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, finally_execution, base.cpp_flags, "exceptions");
    _ = addModule(
        b,
        all,
        finally_execution,
        "test-doctest-finally-execution",
        "Run finally execution doctest cases",
    );

    const exception_propagation = b.addExecutable(.{
        .name = "test_doctest_exception_propagation",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, exception_propagation, base.cpp_flags);
    exception_propagation.root_module.addIncludePath(b.path("include"));
    exception_propagation.root_module.addIncludePath(b.path("src/utils"));
    exception_propagation.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/exception_propagation_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(
        b,
        exception_propagation,
        base.cpp_flags,
        "exceptions",
    );
    _ = addModule(
        b,
        all,
        exception_propagation,
        "test-doctest-exception-propagation",
        "Run exception propagation doctest cases",
    );

    const dirty_scheduler = b.addExecutable(.{
        .name = "test_doctest_dirty_scheduler",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, dirty_scheduler, base.cpp_flags);
    dirty_scheduler.root_module.addIncludePath(b.path("include"));
    dirty_scheduler.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/compiler/dirty_scheduler_test.cpp"),
        .flags = base.cpp_flags,
    });
    dirty_scheduler.root_module.addCSourceFile(.{
        .file = b.path("src/compiler/dirty_scheduler.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        dirty_scheduler,
        "test-doctest-dirty-scheduler",
        "Run dirty dependency scheduler doctest cases",
    );

    const devirt = b.addExecutable(.{
        .name = "test_doctest_devirt",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, devirt, base.cpp_flags);
    devirt.root_module.addIncludePath(b.path("include"));
    devirt.root_module.addIncludePath(b.path("src"));
    devirt.root_module.addIncludePath(b.path("src/utils"));
    devirt.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/test_devirt.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, devirt, base.cpp_flags);
    devirt.root_module.addCSourceFile(.{ .file = b.path("src/codegen/devirt.cpp"), .flags = base.cpp_flags });
    devirt.root_module.addCSourceFile(.{ .file = b.path("src/codegen/devirt_interop.cpp"), .flags = base.cpp_flags });
    _ = addModule(b, all, devirt, "test-doctest-devirt", "Run devirtualization doctest cases");

    const exe = b.addExecutable(.{
        .name = "test_doctest_xxhash",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    const flags = std.mem.concat(b.allocator, []const u8, &.{
        base.cpp_flags,
        &.{ "-fno-exceptions", "-DDOCTEST_CONFIG_NO_EXCEPTIONS" },
    }) catch @panic("out of memory");
    addIsolatedRunner(b, exe, flags);
    exe.root_module.addCSourceFile(.{ .file = b.path("tests/doctest/utils/test_doctest_xxhash.cpp"), .flags = flags });
    exe.root_module.addIncludePath(b.path("include"));
    exe.root_module.addIncludePath(b.path("third_party/vendor/xxhash"));
    compiler_core.addCompilerCoreXxhashImpl(b, exe, base.cpp_flags);
    _ = addModule(b, all, exe, "test-doctest-xxhash", "Run the xxHash doctest module");

    const cpp_options = b.addExecutable(.{
        .name = "test_doctest_cpp_product_options",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, cpp_options, base.cpp_flags);
    cpp_options.root_module.addIncludePath(b.path("engine/cpp/include"));
    cpp_options.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/cpp_product_options_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, cpp_options, "test-doctest-cpp-product-options", "Run C++ product option doctest cases");

    const clock_host = b.addExecutable(.{
        .name = "test_doctest_clock_host",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, clock_host, base.cpp_flags);
    clock_host.root_module.addIncludePath(b.path("include"));
    clock_host.root_module.addIncludePath(b.path("engine/cpp/include"));
    clock_host.root_module.addIncludePath(b.path("engine/include"));
    clock_host.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/clock_host_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, clock_host, "test-doctest-clock-host", "Run clock host doctest cases");

    const crypto_primitives = b.addExecutable(.{
        .name = "test_doctest_crypto_primitives",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, crypto_primitives, base.cpp_flags);
    crypto_primitives.root_module.addIncludePath(b.path("include"));
    crypto_primitives.root_module.addIncludePath(b.path("engine/cpp/include"));
    crypto_primitives.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/crypto_primitives_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, crypto_primitives, base.target.result, base.cpp_flags, base.use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    _ = addModule(b, all, crypto_primitives, "test-doctest-crypto-primitives", "Run C++ crypto primitive doctest cases");

    const crypto_hmac = b.addExecutable(.{
        .name = "test_doctest_crypto_hmac",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, crypto_hmac, base.cpp_flags);
    crypto_hmac.root_module.addIncludePath(b.path("include"));
    crypto_hmac.root_module.addIncludePath(b.path("engine/cpp/include"));
    crypto_hmac.root_module.addIncludePath(b.path("engine/include"));
    crypto_hmac.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/crypto_hmac_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, crypto_hmac, base.target.result, base.cpp_flags, base.use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    _ = addModule(b, all, crypto_hmac, "test-doctest-crypto-hmac", "Run isolated C++ HMAC host tests");

    const declaration_catalogue = b.addExecutable(.{
        .name = "test_doctest_declaration_catalogue",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, declaration_catalogue, base.cpp_flags);
    declaration_catalogue.root_module.addIncludePath(b.path("include"));
    declaration_catalogue.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/declaration_catalogue_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, declaration_catalogue, "test-doctest-declaration-catalogue", "Run declaration catalogue doctest cases");

    const declared_function_record = b.addExecutable(.{
        .name = "test_doctest_declared_function_record",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, declared_function_record, base.cpp_flags);
    declared_function_record.root_module.addIncludePath(b.path("include"));
    declared_function_record.root_module.addIncludePath(b.path("engine/cpp/include"));
    declared_function_record.root_module.addIncludePath(b.path("engine/include"));
    declared_function_record.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/declared_function_record_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        declared_function_record,
        "test-doctest-declared-function-record",
        "Run declared function record doctest cases",
    );

    const http_text_decoding = b.addExecutable(.{
        .name = "test_doctest_http_text_decoding",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_text_decoding, base.cpp_flags);
    http_text_decoding.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_text_decoding.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    http_text_decoding.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = base.cpp_flags,
    });
    http_text_decoding.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_text_decoding_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        http_text_decoding,
        "test-doctest-http-text-decoding",
        "Run exhaustive HTTP text decoding doctest cases",
    );

    const cancellation_domains = b.addExecutable(.{
        .name = "test_doctest_cancellation_domains",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, cancellation_domains, base.cpp_flags);
    cancellation_domains.root_module.addIncludePath(b.path("engine/cpp/include"));
    cancellation_domains.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/cancellation_domains_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        cancellation_domains,
        "test-doctest-cancellation-domains",
        "Run cancellation domain doctest cases",
    );

    const component_cleanup_stack = b.addExecutable(.{
        .name = "test_doctest_component_cleanup_stack",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, component_cleanup_stack, base.cpp_flags);
    component_cleanup_stack.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_cleanup_stack.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/component_cleanup_stack_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        component_cleanup_stack,
        "test-doctest-component-cleanup-stack",
        "Run component cleanup stack doctest cases",
    );

    const sqlite_cleanup_queue = b.addExecutable(.{
        .name = "test_doctest_sqlite_cleanup_queue",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, sqlite_cleanup_queue, base.cpp_flags);
    sqlite_cleanup_queue.root_module.addIncludePath(b.path("engine/cpp/include"));
    sqlite_cleanup_queue.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/sqlite_cleanup_queue_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        sqlite_cleanup_queue,
        "test-doctest-sqlite-cleanup-queue",
        "Run SQLite cleanup queue doctest cases",
    );

    const database_statement_registry = b.addExecutable(.{
        .name = "test_doctest_database_statement_registry",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, database_statement_registry, base.cpp_flags);
    database_statement_registry.root_module.addIncludePath(b.path("engine/cpp/include"));
    database_statement_registry.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/database_statement_registry_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        database_statement_registry,
        "test-doctest-database-statement-registry",
        "Run database statement registry doctest cases",
    );

    const http_rate_limit = b.addExecutable(.{
        .name = "test_doctest_http_rate_limit",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_rate_limit, base.cpp_flags);
    http_rate_limit.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_rate_limit.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_rate_limit_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        http_rate_limit,
        "test-doctest-http-rate-limit",
        "Run HTTP rate limit doctest cases",
    );

    const task_ready_queue = b.addExecutable(.{
        .name = "test_doctest_task_ready_queue",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, task_ready_queue, base.cpp_flags);
    task_ready_queue.root_module.addIncludePath(b.path("engine/cpp/include"));
    task_ready_queue.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/task_ready_queue_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        task_ready_queue,
        "test-doctest-task-ready-queue",
        "Run task ready queue doctest cases",
    );

    const http_route_index = b.addExecutable(.{
        .name = "test_doctest_http_route_index",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_route_index, base.cpp_flags);
    http_route_index.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_route_index.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_route_index_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        http_route_index,
        "test-doctest-http-route-index",
        "Run HTTP route index doctest cases",
    );

    const url_path_segment_decode = b.addExecutable(.{
        .name = "test_doctest_url_path_segment_decode",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, url_path_segment_decode, base.cpp_flags);
    url_path_segment_decode.root_module.addIncludePath(b.path("engine/cpp/include"));
    url_path_segment_decode.root_module.addIncludePath(b.path("engine/include"));
    url_path_segment_decode.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    url_path_segment_decode.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = base.cpp_flags,
    });
    url_path_segment_decode.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/url_path_segment_decode_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        url_path_segment_decode,
        "test-doctest-url-path-segment-decode",
        "Run URL path segment decode doctest cases",
    );

    const url_query_pairs = b.addExecutable(.{
        .name = "test_doctest_url_query_pairs",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, url_query_pairs, base.cpp_flags);
    url_query_pairs.root_module.addIncludePath(b.path("engine/cpp/include"));
    url_query_pairs.root_module.addIncludePath(b.path("engine/include"));
    url_query_pairs.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    url_query_pairs.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = base.cpp_flags,
    });
    url_query_pairs.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/url_query_pairs_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        url_query_pairs,
        "test-doctest-url-query-pairs",
        "Run URL query pair decoding doctest cases",
    );

    const aggregate_admission = b.addExecutable(.{
        .name = "test_doctest_aggregate_admission_boundary",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, aggregate_admission, base.cpp_flags);
    const aggregate_admission_flags = std.mem.concat(b.allocator, []const u8, &.{
        base.cpp_flags,
        &.{"-Wno-missing-field-initializers"},
    }) catch @panic("out of memory");
    aggregate_admission.root_module.addIncludePath(b.path("engine/cpp/include"));
    aggregate_admission.root_module.addIncludePath(b.path("engine/include"));
    aggregate_admission.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/aggregate_admission_boundary_test.cpp"),
        .flags = aggregate_admission_flags,
    });
    _ = addModule(
        b,
        all,
        aggregate_admission,
        "test-doctest-aggregate-admission-boundary",
        "Run aggregate admission boundary doctest cases",
    );

    const database_task_window_collector = b.addExecutable(.{
        .name = "test_doctest_database_task_window_collector",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, database_task_window_collector, base.cpp_flags);
    database_task_window_collector.root_module.addIncludePath(b.path("engine/cpp/include"));
    database_task_window_collector.root_module.addIncludePath(b.path("engine/include"));
    database_task_window_collector.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/database_task_window_collector_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        database_task_window_collector,
        "test-doctest-database-task-window-collector",
        "Run database task window collector doctest cases",
    );

    if (base.target.result.os.tag == .macos or base.target.result.os.tag == .linux) {
        const aot_preparation_profile = b.addExecutable(.{
            .name = "test_doctest_aot_preparation_profile",
            .root_module = b.createModule(.{
                .target = base.target,
                .optimize = base.optimize,
                .link_libc = true,
                .link_libcpp = true,
            }),
        });
        addIsolatedRunner(b, aot_preparation_profile, base.cpp_flags);
        aot_preparation_profile.root_module.addIncludePath(b.path("engine/cpp/src"));
        aot_preparation_profile.root_module.addIncludePath(b.path("engine/cpp/include"));
        aot_preparation_profile.root_module.addIncludePath(b.path("engine/include"));
        aot_preparation_profile.root_module.addCSourceFile(.{
            .file = b.path("tests/doctest/engine/aot_preparation_profile_test.cpp"),
            .flags = base.cpp_flags,
        });
        _ = addModule(
            b,
            all,
            aot_preparation_profile,
            "test-doctest-aot-preparation-profile",
            "Run AOT preparation profile doctest cases",
        );
    }

    const native_value_identity = b.addExecutable(.{
        .name = "test_doctest_native_value_identity",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, native_value_identity, base.cpp_flags);
    native_value_identity.root_module.addIncludePath(b.path("include"));
    native_value_identity.root_module.addIncludePath(b.path("engine/include"));
    native_value_identity.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/native_value_identity_test.cpp",
        "engine/cpp/tests/legacy_value_identity_fixture.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, native_value_identity, "test-doctest-native-value-identity", "Run native value identity doctest cases");

    const compiled_borrow_budget = b.addExecutable(.{
        .name = "test_doctest_compiled_borrow_budget",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, compiled_borrow_budget, base.cpp_flags);
    compiled_borrow_budget.root_module.addIncludePath(b.path("engine/cpp/include"));
    compiled_borrow_budget.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/compiled_borrow_budget_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, compiled_borrow_budget, "test-doctest-compiled-borrow-budget", "Run compiled borrow budget doctest cases");

    const native_host_wake = b.addExecutable(.{
        .name = "test_doctest_native_host_wake",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, native_host_wake, base.cpp_flags);
    native_host_wake.root_module.addIncludePath(b.path("engine/cpp/include"));
    native_host_wake.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/native_host_wake_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, native_host_wake, "test-doctest-native-host-wake", "Run native host wake doctest cases");

    const native_resource = b.addExecutable(.{
        .name = "test_doctest_native_resource",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, native_resource, base.cpp_flags);
    native_resource.root_module.addIncludePath(b.path("include"));
    native_resource.root_module.addIncludePath(b.path("engine/cpp/include"));
    native_resource.root_module.addIncludePath(b.path("engine/include"));
    native_resource.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    native_resource.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/native_resource_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/scope.cpp",
        "src/semantic/scope_interop.cpp",
        "src/semantic/symbol_table.cpp",
        "src/semantic/symbol_table_interop.cpp",
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    native_resource.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, native_resource, "test-doctest-native-resource", "Run native resource doctest cases");

    const canonical_value_flow = b.addExecutable(.{
        .name = "test_doctest_canonical_value_flow",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, canonical_value_flow, base.cpp_flags);
    canonical_value_flow.root_module.addIncludePath(b.path("include"));
    canonical_value_flow.root_module.addIncludePath(b.path("engine/cpp/include"));
    canonical_value_flow.root_module.addIncludePath(b.path("engine/include"));
    canonical_value_flow.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    canonical_value_flow.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/canonical_value_flow_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    canonical_value_flow.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, canonical_value_flow, "test-doctest-canonical-value-flow", "Run canonical value flow doctest case");

    const checked_component_program = b.addExecutable(.{
        .name = "test_doctest_checked_component_program",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, checked_component_program, base.cpp_flags);
    checked_component_program.root_module.addIncludePath(b.path("include"));
    checked_component_program.root_module.addIncludePath(b.path("engine/cpp/include"));
    checked_component_program.root_module.addIncludePath(b.path("engine/include"));
    checked_component_program.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    checked_component_program.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/checked_component_program_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    checked_component_program.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, checked_component_program, "test-doctest-checked-component-program", "Run checked component program doctest case");

    const checked_function_tables_allocation = b.addExecutable(.{
        .name = "test_doctest_checked_function_tables_allocation",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, checked_function_tables_allocation, base.cpp_flags);
    checked_function_tables_allocation.root_module.addIncludePath(b.path("include"));
    checked_function_tables_allocation.root_module.addIncludePath(b.path("engine/cpp/include"));
    checked_function_tables_allocation.root_module.addIncludePath(b.path("engine/include"));
    checked_function_tables_allocation.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/checked_function_tables_allocation_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, checked_function_tables_allocation, "test-doctest-checked-function-tables-allocation", "Run checked function tables allocation doctest case");

    const checked_program_literals = b.addExecutable(.{
        .name = "test_doctest_checked_program_literals",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, checked_program_literals, base.cpp_flags);
    checked_program_literals.root_module.addIncludePath(b.path("include"));
    checked_program_literals.root_module.addIncludePath(b.path("engine/cpp/include"));
    checked_program_literals.root_module.addIncludePath(b.path("engine/include"));
    checked_program_literals.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    checked_program_literals.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/checked_program_literals_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    checked_program_literals.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, checked_program_literals, "test-doctest-checked-program-literals", "Run checked program literals doctest case");

    const immutable_aggregate = b.addExecutable(.{
        .name = "test_doctest_immutable_aggregate",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, immutable_aggregate, base.cpp_flags);
    immutable_aggregate.root_module.addIncludePath(b.path("include"));
    immutable_aggregate.root_module.addIncludePath(b.path("engine/cpp/include"));
    immutable_aggregate.root_module.addIncludePath(b.path("engine/include"));
    immutable_aggregate.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    immutable_aggregate.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/immutable_aggregate_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    immutable_aggregate.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, immutable_aggregate, "test-doctest-immutable-aggregate", "Run immutable aggregate doctest case");

    const variant_values = b.addExecutable(.{
        .name = "test_doctest_variant_values",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, variant_values, base.cpp_flags);
    variant_values.root_module.addIncludePath(b.path("include"));
    variant_values.root_module.addIncludePath(b.path("engine/cpp/include"));
    variant_values.root_module.addIncludePath(b.path("engine/include"));
    variant_values.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    variant_values.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/variant_values_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    variant_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, variant_values, "test-doctest-variant-values", "Run variant values doctest case");

    const json_value_host = b.addExecutable(.{
        .name = "test_doctest_json_value_host",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, json_value_host, base.cpp_flags);
    json_value_host.root_module.addIncludePath(b.path("include"));
    json_value_host.root_module.addIncludePath(b.path("engine/cpp/include"));
    json_value_host.root_module.addIncludePath(b.path("engine/include"));
    json_value_host.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    json_value_host.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    json_value_host.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/json_value_host_test.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    json_value_host.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    json_value_host.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, json_value_host, "test-doctest-json-value-host", "Run JSON value host doctest case");

    const json_duplicate_keys = b.addExecutable(.{
        .name = "test_doctest_json_duplicate_keys",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, json_duplicate_keys, base.cpp_flags);
    json_duplicate_keys.root_module.addIncludePath(b.path("include"));
    json_duplicate_keys.root_module.addIncludePath(b.path("engine/cpp/include"));
    json_duplicate_keys.root_module.addIncludePath(b.path("engine/include"));
    json_duplicate_keys.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    json_duplicate_keys.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    json_duplicate_keys.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/json_duplicate_keys_test.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    json_duplicate_keys.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    json_duplicate_keys.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        json_duplicate_keys,
        "test-doctest-json-duplicate-keys",
        "Run JSON duplicate object key doctest case",
    );

    const json_integer_range = b.addExecutable(.{
        .name = "test_doctest_json_integer_range",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, json_integer_range, base.cpp_flags);
    json_integer_range.root_module.addIncludePath(b.path("include"));
    json_integer_range.root_module.addIncludePath(b.path("engine/cpp/include"));
    json_integer_range.root_module.addIncludePath(b.path("engine/include"));
    json_integer_range.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    json_integer_range.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    json_integer_range.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/json_integer_range_test.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    json_integer_range.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    json_integer_range.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        json_integer_range,
        "test-doctest-json-integer-range",
        "Run JSON integer range doctest case",
    );

    const component_json_numeric = b.addExecutable(.{
        .name = "test_doctest_component_json_numeric",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, component_json_numeric, base.cpp_flags);
    component_json_numeric.root_module.addIncludePath(b.path("include"));
    component_json_numeric.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_json_numeric.root_module.addIncludePath(b.path("engine/include"));
    component_json_numeric.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    component_json_numeric.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_json_numeric.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_json_number_format_test.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    component_json_numeric.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    component_json_numeric.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        component_json_numeric,
        "test-doctest-component-json-numeric",
        "Run ComponentJson numeric contract doctest case",
    );

    const json_string_encoding = b.addExecutable(.{
        .name = "test_doctest_json_string_encoding",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, json_string_encoding, base.cpp_flags);
    json_string_encoding.root_module.addIncludePath(b.path("include"));
    json_string_encoding.root_module.addIncludePath(b.path("engine/cpp/include"));
    json_string_encoding.root_module.addIncludePath(b.path("engine/include"));
    json_string_encoding.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    json_string_encoding.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    json_string_encoding.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/json_string_encoding_test.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    json_string_encoding.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    json_string_encoding.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        json_string_encoding,
        "test-doctest-json-string-encoding",
        "Run JsonValueHost string escaping doctest case",
    );

    const component_json_string_encoding = b.addExecutable(.{
        .name = "test_doctest_component_json_string_encoding",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, component_json_string_encoding, base.cpp_flags);
    component_json_string_encoding.root_module.addIncludePath(b.path("include"));
    component_json_string_encoding.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_json_string_encoding.root_module.addIncludePath(b.path("engine/include"));
    component_json_string_encoding.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    component_json_string_encoding.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_json_string_encoding.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_json_string_encoding_test.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    component_json_string_encoding.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    component_json_string_encoding.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        component_json_string_encoding,
        "test-doctest-component-json-string-encoding",
        "Run ComponentJson string escaping doctest case",
    );

    const json_parse_errors = b.addExecutable(.{
        .name = "test_doctest_json_parse_errors",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, json_parse_errors, base.cpp_flags);
    json_parse_errors.root_module.addIncludePath(b.path("include"));
    json_parse_errors.root_module.addIncludePath(b.path("engine/cpp/include"));
    json_parse_errors.root_module.addIncludePath(b.path("engine/include"));
    json_parse_errors.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    json_parse_errors.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    json_parse_errors.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/json_parse_error_test.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    json_parse_errors.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    json_parse_errors.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        json_parse_errors,
        "test-doctest-json-parse-errors",
        "Run JsonValueHost parse error doctest case",
    );

    const component_json_parse_errors = b.addExecutable(.{
        .name = "test_doctest_component_json_parse_errors",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, component_json_parse_errors, base.cpp_flags);
    component_json_parse_errors.root_module.addIncludePath(b.path("include"));
    component_json_parse_errors.root_module.addIncludePath(b.path("engine/cpp/include"));
    component_json_parse_errors.root_module.addIncludePath(b.path("engine/include"));
    component_json_parse_errors.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    component_json_parse_errors.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    component_json_parse_errors.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/component_json_parse_error_test.cpp",
        "engine/cpp/src/component_json.cpp",
        "engine/cpp/src/json_value_host.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    component_json_parse_errors.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    component_json_parse_errors.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(
        b,
        all,
        component_json_parse_errors,
        "test-doctest-component-json-parse-errors",
        "Run ComponentJson parse error doctest case",
    );

    const execution_frame_stack = b.addExecutable(.{
        .name = "test_doctest_execution_frame_stack",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, execution_frame_stack, base.cpp_flags);
    execution_frame_stack.root_module.addIncludePath(b.path("include"));
    execution_frame_stack.root_module.addIncludePath(b.path("engine/cpp/include"));
    execution_frame_stack.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/execution_frame_stack_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, execution_frame_stack, "test-doctest-execution-frame-stack", "Run execution frame stack doctest cases");

    const multipart_framing = b.addExecutable(.{
        .name = "test_doctest_http_multipart_framing",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, multipart_framing, base.cpp_flags);
    multipart_framing.root_module.addIncludePath(b.path("engine/cpp/include"));
    multipart_framing.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_multipart_framing_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, multipart_framing, "test-doctest-http-multipart-framing", "Run HTTP multipart framing doctest cases");

    const multipart_decoding = b.addExecutable(.{
        .name = "test_doctest_http_multipart_decoding",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, multipart_decoding, base.cpp_flags);
    multipart_decoding.root_module.addIncludePath(b.path("engine/cpp/include"));
    multipart_decoding.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    multipart_decoding.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = base.cpp_flags,
    });
    multipart_decoding.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_multipart_decoding_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, multipart_decoding, "test-doctest-http-multipart-decoding", "Run HTTP multipart decoding doctest cases");

    const decoded_request = b.addExecutable(.{
        .name = "test_doctest_http_decoded_request",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, decoded_request, base.cpp_flags);
    decoded_request.root_module.addIncludePath(b.path("engine/cpp/include"));
    decoded_request.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    decoded_request.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = base.cpp_flags,
    });
    decoded_request.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_decoded_request_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        decoded_request,
        "test-doctest-http-decoded-request",
        "Run HTTP decoded request doctest cases",
    );

    const multipart_limits = b.addExecutable(.{
        .name = "test_doctest_http_multipart_limits",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, multipart_limits, base.cpp_flags);
    multipart_limits.root_module.addIncludePath(b.path("engine/cpp/include"));
    multipart_limits.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    multipart_limits.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/simdutf/simdutf.cpp"),
        .flags = base.cpp_flags,
    });
    multipart_limits.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_multipart_limits_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        multipart_limits,
        "test-doctest-http-multipart-limits",
        "Run HTTP multipart limits doctest cases",
    );

    const request_body_limit = b.addExecutable(.{
        .name = "test_doctest_http_request_body_limit",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, request_body_limit, base.cpp_flags);
    request_body_limit.root_module.addIncludePath(b.path("engine/cpp/include"));
    request_body_limit.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_request_body_limit_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        request_body_limit,
        "test-doctest-http-request-body-limit",
        "Run HTTP request body limit doctest cases",
    );

    const request_framing = b.addExecutable(.{
        .name = "test_doctest_http_request_framing",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, request_framing, base.cpp_flags);
    request_framing.root_module.addIncludePath(b.path("engine/cpp/include"));
    request_framing.root_module.addIncludePath(b.path("third_party/vendor/libuv/include"));
    request_framing.root_module.addIncludePath(b.path("third_party/vendor/libuv/src"));
    request_framing.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_request_framing_test.cpp"),
        .flags = base.cpp_flags,
    });
    request_framing.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/libuv/src/inet.c"),
        .flags = &.{ "-std=c11", "-D_GNU_SOURCE", "-D_FILE_OFFSET_BITS=64", "-D_LARGEFILE_SOURCE", "-fno-strict-aliasing" },
    });
    request_framing.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/libuv/src/strscpy.c"),
        .flags = &.{ "-std=c11", "-D_GNU_SOURCE", "-D_FILE_OFFSET_BITS=64", "-D_LARGEFILE_SOURCE", "-fno-strict-aliasing" },
    });
    _ = addModule(
        b,
        all,
        request_framing,
        "test-doctest-http-request-framing",
        "Run HTTP request framing doctest cases",
    );

    const host_authority = b.addExecutable(.{
        .name = "test_doctest_http_host_authority",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, host_authority, base.cpp_flags);
    host_authority.root_module.addIncludePath(b.path("engine/cpp/include"));
    host_authority.root_module.addIncludePath(b.path("third_party/vendor/libuv/include"));
    host_authority.root_module.addIncludePath(b.path("third_party/vendor/libuv/src"));
    host_authority.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_host_authority_test.cpp"),
        .flags = base.cpp_flags,
    });
    host_authority.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/libuv/src/inet.c"),
        .flags = &.{ "-std=c11", "-D_GNU_SOURCE", "-D_FILE_OFFSET_BITS=64", "-D_LARGEFILE_SOURCE", "-fno-strict-aliasing" },
    });
    host_authority.root_module.addCSourceFile(.{
        .file = b.path("third_party/vendor/libuv/src/strscpy.c"),
        .flags = &.{ "-std=c11", "-D_GNU_SOURCE", "-D_FILE_OFFSET_BITS=64", "-D_LARGEFILE_SOURCE", "-fno-strict-aliasing" },
    });
    _ = addModule(
        b,
        all,
        host_authority,
        "test-doctest-http-host-authority",
        "Run HTTP Host authority doctest cases",
    );

    const response_headers = b.addExecutable(.{
        .name = "test_doctest_http_response_headers",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, response_headers, base.cpp_flags);
    response_headers.root_module.addIncludePath(b.path("engine/cpp/include"));
    response_headers.root_module.addIncludePath(b.path("third_party/vendor/libuv/include"));
    response_headers.root_module.addIncludePath(b.path("third_party/vendor/libuv/src"));
    response_headers.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    response_headers.root_module.addCMacro("UTF8PROC_STATIC", "1");
    response_headers.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    response_headers.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_response_headers_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        response_headers,
        "test-doctest-http-response-headers",
        "Run HTTP response header validation doctest cases",
    );

    const response_body = b.addExecutable(.{
        .name = "test_doctest_http_response_body",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, response_body, base.cpp_flags);
    response_body.root_module.addIncludePath(b.path("engine/cpp/include"));
    response_body.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/http_response_body_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(
        b,
        all,
        response_body,
        "test-doctest-http-response-body",
        "Run HTTP response body semantics doctest cases",
    );

    const native_filesystem = b.addExecutable(.{
        .name = "test_doctest_native_filesystem",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, native_filesystem, base.cpp_flags);
    native_filesystem.root_module.addIncludePath(b.path("engine/cpp/include"));
    native_filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/native_filesystem_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, native_filesystem, "test-doctest-native-filesystem", "Run native filesystem doctest cases");

    if (base.target.result.os.tag == .macos or base.target.result.os.tag == .linux) {
        const native_timer_retirement = b.addExecutable(.{
            .name = "test_doctest_native_timer_retirement",
            .root_module = b.createModule(.{
                .target = base.target,
                .optimize = base.optimize,
                .link_libc = true,
                .link_libcpp = true,
            }),
        });
        addIsolatedRunner(b, native_timer_retirement, base.cpp_flags);
        native_timer_retirement.root_module.addIncludePath(b.path("src/vendor/uSockets/src"));
        native_timer_retirement.root_module.addCMacro("LIBUS_NO_SSL", "1");
        const usockets_c_flags: []const []const u8 = if (base.target.result.os.tag == .macos)
            &.{ "-std=c11", "-Wall", "-Wno-unused-parameter", "-Wno-sign-compare", "-DLIBUS_USE_KQUEUE", "-DLIBUS_NO_SSL", "-D_DARWIN_C_SOURCE", "-fno-sanitize=all" }
        else
            &.{ "-std=c11", "-Wall", "-Wno-unused-parameter", "-Wno-sign-compare", "-DLIBUS_USE_EPOLL", "-DLIBUS_NO_SSL", "-fno-sanitize=all" };
        if (base.target.result.os.tag == .macos) {
            native_timer_retirement.root_module.addCMacro("LIBUS_USE_KQUEUE", "1");
        } else {
            native_timer_retirement.root_module.addCMacro("LIBUS_USE_EPOLL", "1");
        }
        native_timer_retirement.root_module.addCSourceFile(.{
            .file = b.path("tests/doctest/engine/native_timer_retirement_test.cpp"),
            .flags = base.cpp_flags,
        });
        native_timer_retirement.root_module.addCSourceFiles(.{ .files = &.{
            "src/vendor/uSockets/src/bsd.c",
            "src/vendor/uSockets/src/context.c",
            "src/vendor/uSockets/src/loop.c",
            "src/vendor/uSockets/src/socket.c",
            "src/vendor/uSockets/src/udp.c",
            "src/vendor/uSockets/src/eventing/epoll_kqueue.c",
        }, .flags = usockets_c_flags });
        _ = addModule(b, all, native_timer_retirement, "test-doctest-native-timer-retirement", "Run native timer retirement doctest cases");
    }

    const lexer = b.addExecutable(.{
        .name = "test_doctest_lexer",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, lexer, base.cpp_flags);
    lexer.root_module.addIncludePath(b.path("include"));
    lexer.root_module.addIncludePath(b.path("src"));
    lexer.root_module.addIncludePath(b.path("tests"));
    lexer.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/lexer/test_lexer.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreLexer(b, lexer, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCorePlatform(b, lexer, base.cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, lexer, base.cpp_flags);
    for (compiler_core.getPlatformLibs(base.target.result)) |lib| lexer.root_module.linkSystemLibrary(lib, .{});
    _ = addModule(b, all, lexer, "test-doctest-lexer", "Run lexer doctest cases");

    const gc = b.addExecutable(.{
        .name = "test_doctest_gc",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, gc, base.cpp_flags);
    gc.root_module.addIncludePath(b.path("include"));
    gc.root_module.addIncludePath(b.path("src"));
    gc.root_module.addIncludePath(b.path("third_party/vendor/xxhash"));
    gc.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_gc.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreArenaOnly(b, gc, base.cpp_flags);
    compiler_core.addCompilerCoreXxhashImpl(b, gc, base.cpp_flags);
    gc.root_module.addCSourceFile(.{ .file = b.path("src/runtime/gc.cpp"), .flags = base.cpp_flags });
    gc.root_module.addCSourceFile(.{ .file = b.path("src/runtime/gc_interop.cpp"), .flags = base.cpp_flags });
    _ = addModule(b, all, gc, "test-doctest-gc", "Run garbage collector doctest cases");

    const filesystem = b.addExecutable(.{
        .name = "test_doctest_filesystem",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, filesystem, base.cpp_flags);
    filesystem.root_module.addIncludePath(b.path("engine/cpp/include"));
    filesystem.root_module.addIncludePath(b.path("src"));
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_fs_create_directory.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_fs_remove_entry.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_fs_exists_entry.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_fs_write_entry.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_fs_absolute_path.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_fs_write_bytes_new_failure.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_native_filesystem_create_directory.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_native_filesystem_remove_file.cpp"),
        .flags = base.cpp_flags,
    });
    filesystem.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_native_filesystem_read_text_utf8.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, filesystem, "test-doctest-filesystem", "Run filesystem doctest cases");

    const debug = b.addExecutable(.{
        .name = "test_doctest_debug",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, debug, base.cpp_flags);
    debug.root_module.addIncludePath(b.path("include"));
    debug.root_module.addIncludePath(b.path("src"));
    debug.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_debug.cpp"),
        .flags = base.cpp_flags,
    });
    debug.root_module.addCSourceFile(.{
        .file = b.path("src/utils/debug.cpp"),
        .flags = base.cpp_flags,
    });
    debug.root_module.addCSourceFile(.{
        .file = b.path("src/utils/debug_interop.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCorePlatform(b, debug, base.cpp_flags);
    _ = addModule(b, all, debug, "test-doctest-debug", "Run debug utility doctest cases");

    const platform = b.addExecutable(.{
        .name = "test_doctest_platform",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, platform, base.cpp_flags);
    platform.root_module.addIncludePath(b.path("include"));
    platform.root_module.addIncludePath(b.path("src"));
    platform.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_platform.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCorePlatform(b, platform, base.cpp_flags);
    for (compiler_core.getPlatformLibs(base.target.result)) |lib| {
        platform.root_module.linkSystemLibrary(lib, .{});
    }
    _ = addModule(b, all, platform, "test-doctest-platform", "Run platform utility doctest cases");

    const atomics = b.addExecutable(.{
        .name = "test_doctest_atomics",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, atomics, base.cpp_flags);
    atomics.root_module.addIncludePath(b.path("include"));
    atomics.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_atomics.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeAtomics(b, atomics, base.cpp_flags);
    _ = addModule(b, all, atomics, "test-doctest-atomics", "Run atomic utility doctest cases");

    const str_compress = b.addExecutable(.{
        .name = "test_doctest_str_compress",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, str_compress, base.cpp_flags);
    str_compress.root_module.addIncludePath(b.path("include"));
    str_compress.root_module.addIncludePath(b.path("src"));
    str_compress.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_str_compress.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, str_compress, base.cpp_flags, "str_compress");
    _ = addModule(b, all, str_compress, "test-doctest-str-compress", "Run string compression doctest cases");

    const lockfree = b.addExecutable(.{
        .name = "test_doctest_lockfree",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, lockfree, base.cpp_flags);
    lockfree.root_module.addIncludePath(b.path("include"));
    lockfree.root_module.addIncludePath(b.path("src"));
    lockfree.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_lockfree.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeLockfree(b, lockfree, base.cpp_flags);
    _ = addModule(b, all, lockfree, "test-doctest-lockfree", "Run lock-free runtime doctest cases");

    const parallel = b.addExecutable(.{
        .name = "test_doctest_parallel",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, parallel, base.cpp_flags);
    parallel.root_module.addIncludePath(b.path("include"));
    parallel.root_module.addIncludePath(b.path("src"));
    parallel.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_parallel.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeParallel(b, parallel, base.cpp_flags);
    for (compiler_core.getPlatformLibs(base.target.result)) |lib| {
        parallel.root_module.linkSystemLibrary(lib, .{});
    }
    _ = addModule(b, all, parallel, "test-doctest-parallel", "Run parallel runtime doctest cases");

    const async = b.addExecutable(.{
        .name = "test_doctest_async",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, async, base.cpp_flags);
    async.root_module.addIncludePath(b.path("include"));
    async.root_module.addIncludePath(b.path("src"));
    async.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_async.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeLockfree(b, async, base.cpp_flags);
    async.root_module.addCSourceFile(.{ .file = b.path("src/runtime/async.cpp"), .flags = base.cpp_flags });
    async.root_module.addCSourceFile(.{ .file = b.path("src/runtime/async_interop.cpp"), .flags = base.cpp_flags });
    for (compiler_core.getPlatformLibs(base.target.result)) |lib| {
        async.root_module.linkSystemLibrary(lib, .{});
    }
    _ = addModule(b, all, async, "test-doctest-async", "Run async runtime doctest cases");

    const http_stack_leak = b.addExecutable(.{
        .name = "test_doctest_http_stack_leak",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_stack_leak, base.cpp_flags);
    http_stack_leak.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_http_stack_leak.cpp"),
        .flags = base.cpp_flags,
    });
    const http_stack_leak_run = b.addRunArtifact(http_stack_leak);
    http_stack_leak_run.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    http_stack_leak_run.step.dependOn(b.getInstallStep());
    const http_stack_leak_focused = b.step(
        "test-doctest-http-stack-leak",
        "Run the isolated HTTP stack leak doctest",
    );
    http_stack_leak_focused.dependOn(&http_stack_leak_run.step);
    all.dependOn(&http_stack_leak_run.step);

    const concurrency = b.addExecutable(.{
        .name = "test_doctest_concurrency",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, concurrency, base.cpp_flags);
    concurrency.root_module.addIncludePath(b.path("include"));
    concurrency.root_module.addIncludePath(b.path("src"));
    concurrency.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_concurrency.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, concurrency, base.cpp_flags, "concurrency");
    _ = addModule(b, all, concurrency, "test-doctest-concurrency", "Run concurrency runtime doctest cases");

    const arena = b.addExecutable(.{
        .name = "test_doctest_arena",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    if (base.use_tsan) {
        arena.root_module.sanitize_thread = true;
    } else if (base.use_ubsan) {
        arena.root_module.sanitize_c = .full;
    }
    addIsolatedRunner(b, arena, base.cpp_flags);
    arena.root_module.addIncludePath(b.path("include"));
    compiler_core.addCompilerCoreArenaOnly(b, arena, base.cpp_flags);
    arena.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_arena.cpp"),
        .flags = base.cpp_flags,
    });
    arena.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_asan_arena.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, arena, "test-doctest-arena", "Run arena utility doctest cases");

    const buffer = b.addExecutable(.{
        .name = "test_doctest_buffer",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, buffer, base.cpp_flags);
    buffer.root_module.addIncludePath(b.path("include"));
    buffer.root_module.addCSourceFile(.{ .file = b.path("src/utils/buffer.cpp"), .flags = base.cpp_flags });
    buffer.root_module.addCSourceFile(.{ .file = b.path("src/utils/buffer_interop.cpp"), .flags = base.cpp_flags });
    buffer.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_buffer.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, buffer, "test-doctest-buffer", "Run buffer utility doctest cases");

    const hashtable = b.addExecutable(.{
        .name = "test_doctest_hashtable",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, hashtable, base.cpp_flags);
    hashtable.root_module.addIncludePath(b.path("include"));
    hashtable.root_module.addCSourceFile(.{ .file = b.path("src/utils/hashtable.cpp"), .flags = base.cpp_flags });
    hashtable.root_module.addCSourceFile(.{ .file = b.path("src/utils/hashtable_interop.cpp"), .flags = base.cpp_flags });
    hashtable.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_hashtable.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, hashtable, "test-doctest-hashtable", "Run hash table utility doctest cases");

    const vector = b.addExecutable(.{
        .name = "test_doctest_vector",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, vector, base.cpp_flags);
    vector.root_module.addIncludePath(b.path("include"));
    vector.root_module.addCSourceFile(.{ .file = b.path("src/utils/vector.cpp"), .flags = base.cpp_flags });
    vector.root_module.addCSourceFile(.{ .file = b.path("src/utils/vector_interop.cpp"), .flags = base.cpp_flags });
    vector.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/utils/test_vector.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, vector, "test-doctest-vector", "Run vector utility doctest cases");

    const path = b.addExecutable(.{
        .name = "test_doctest_path",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, path, base.cpp_flags);
    path.root_module.addIncludePath(b.path("include"));
    path.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/path.cpp"), .flags = base.cpp_flags });
    path.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/path_legacy_interop.cpp"), .flags = base.cpp_flags });
    path.root_module.addCSourceFile(.{ .file = b.path("src/runtime/dir.cpp"), .flags = base.cpp_flags });
    path.root_module.addCSourceFile(.{ .file = b.path("src/runtime/dir_interop.cpp"), .flags = base.cpp_flags });
    compiler_core.addCompilerCorePlatformWithoutFilesystem(b, path, base.cpp_flags);
    path.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/stdlib/test_path.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, path, "test-doctest-path", "Run path and filesystem doctest cases");

    const logging = b.addExecutable(.{
        .name = "test_doctest_logging",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, logging, base.cpp_flags);
    logging.root_module.addIncludePath(b.path("include"));
    logging.root_module.addIncludePath(b.path("third_party/vendor/fmt/include"));
    logging.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/logging.cpp"), .flags = base.cpp_flags });
    logging.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/logging_interop.cpp"), .flags = base.cpp_flags });
    logging.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/stdlib/test_logging.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, logging, "test-doctest-logging", "Run logging library doctest cases");

    const testing = b.addExecutable(.{
        .name = "test_doctest_testing",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, testing, base.cpp_flags);
    testing.root_module.addIncludePath(b.path("include"));
    testing.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/testing.cpp"), .flags = base.cpp_flags });
    testing.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/testing_interop.cpp"), .flags = base.cpp_flags });
    testing.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/stdlib/test_testing.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, testing, "test-doctest-testing", "Run testing framework doctest cases");

    const obj_size = b.addExecutable(.{
        .name = "test_doctest_obj_size",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, obj_size, base.cpp_flags);
    obj_size.root_module.addIncludePath(b.path("include"));
    obj_size.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_obj_size.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, obj_size, base.cpp_flags, "obj_size");
    _ = addModule(b, all, obj_size, "test-doctest-obj-size", "Run object size doctest cases");

    const cache_opt = b.addExecutable(.{
        .name = "test_doctest_cache_opt",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, cache_opt, base.cpp_flags);
    cache_opt.root_module.addIncludePath(b.path("include"));
    cache_opt.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_cache_opt.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, cache_opt, base.cpp_flags, "cache_opt");
    _ = addModule(b, all, cache_opt, "test-doctest-cache-opt", "Run cache optimization doctest cases");

    const lazy_init = b.addExecutable(.{
        .name = "test_doctest_lazy_init",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, lazy_init, base.cpp_flags);
    lazy_init.root_module.addIncludePath(b.path("include"));
    lazy_init.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_lazy_init.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, lazy_init, base.cpp_flags, "lazy_init");
    _ = addModule(b, all, lazy_init, "test-doctest-lazy-init", "Run lazy initialization doctest cases");

    const mem_compact = b.addExecutable(.{
        .name = "test_doctest_mem_compact",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, mem_compact, base.cpp_flags);
    mem_compact.root_module.addIncludePath(b.path("include"));
    mem_compact.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_mem_compact.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, mem_compact, base.cpp_flags, "mem_compact");
    _ = addModule(b, all, mem_compact, "test-doctest-mem-compact", "Run memory compaction doctest cases");

    const leak_detect = b.addExecutable(.{
        .name = "test_doctest_leak_detect",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, leak_detect, base.cpp_flags);
    leak_detect.root_module.addIncludePath(b.path("include"));
    leak_detect.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_leak_detect.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, leak_detect, base.cpp_flags, "leak_detect");
    _ = addModule(b, all, leak_detect, "test-doctest-leak-detect", "Run leak detection doctest cases");

    const mem_profile = b.addExecutable(.{
        .name = "test_doctest_mem_profile",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, mem_profile, base.cpp_flags);
    mem_profile.root_module.addIncludePath(b.path("include"));
    mem_profile.root_module.addIncludePath(b.path("src"));
    mem_profile.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_mem_profile.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, mem_profile, base.cpp_flags, "mem_profile");
    _ = addModule(b, all, mem_profile, "test-doctest-mem-profile", "Run memory profile doctest cases");

    const memory = b.addExecutable(.{
        .name = "test_doctest_memory",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, memory, base.cpp_flags);
    memory.root_module.addIncludePath(b.path("include"));
    memory.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_memory.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, memory, base.cpp_flags, "memory");
    _ = addModule(b, all, memory, "test-doctest-memory", "Run memory management doctest cases");

    const legacy_type_ids = b.addExecutable(.{
        .name = "test_doctest_legacy_type_ids",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, legacy_type_ids, base.cpp_flags);
    legacy_type_ids.root_module.addIncludePath(b.path("include"));
    legacy_type_ids.root_module.addIncludePath(b.path("src"));
    legacy_type_ids.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_legacy_type_ids.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, legacy_type_ids, base.cpp_flags, "types");
    compiler_core.addCompilerCoreRuntimeModule(b, legacy_type_ids, base.cpp_flags, "metadata_registry");
    _ = addModule(b, all, legacy_type_ids, "test-doctest-legacy-type-ids", "Run legacy type ID doctest cases");

    const legacy_type_id_scaling = b.addExecutable(.{
        .name = "test_doctest_legacy_type_id_scaling",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, legacy_type_id_scaling, base.cpp_flags);
    legacy_type_id_scaling.root_module.addIncludePath(b.path("include"));
    legacy_type_id_scaling.root_module.addIncludePath(b.path("src"));
    legacy_type_id_scaling.root_module.addCMacro("VJ_DOCTEST_LEGACY_LOOKUP_SCALING", "1");
    legacy_type_id_scaling.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_legacy_type_ids.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, legacy_type_id_scaling, base.cpp_flags, "types");
    compiler_core.addCompilerCoreRuntimeModule(b, legacy_type_id_scaling, base.cpp_flags, "metadata_registry");
    const scaling_run = b.addRunArtifact(legacy_type_id_scaling);
    scaling_run.addArg("--test-case=legacy_lookup_name_length_scaling");
    b.step("test-doctest-legacy-type-id-scaling", "Run opt-in legacy type ID scaling case").dependOn(&scaling_run.step);

    const type_registry_growth = b.addExecutable(.{
        .name = "test_doctest_type_registry_growth",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_registry_growth, base.cpp_flags);
    type_registry_growth.root_module.addIncludePath(b.path("include"));
    type_registry_growth.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_type_registry_growth.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, type_registry_growth, base.cpp_flags, "types");
    compiler_core.addCompilerCoreRuntimeModule(b, type_registry_growth, base.cpp_flags, "metadata_registry");
    _ = addModule(b, all, type_registry_growth, "test-doctest-type-registry-growth", "Run type registry growth doctest cases");

    const secure_random = b.addExecutable(.{
        .name = "test_doctest_secure_random",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, secure_random, base.cpp_flags);
    secure_random.root_module.addIncludePath(b.path("include"));
    secure_random.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/security/test_secure_random.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, secure_random, base.cpp_flags, "secure_random");
    if (base.target.result.os.tag == .macos) {
        compiler_core.addMacOSFrameworkSearchPath(b, secure_random.root_module, base.target.result);
        secure_random.root_module.linkFramework("Security", .{});
    }
    _ = addModule(b, all, secure_random, "test-doctest-secure-random", "Run secure random doctest cases");

    const sandbox = b.addExecutable(.{
        .name = "test_doctest_sandbox",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, sandbox, base.cpp_flags);
    sandbox.root_module.addIncludePath(b.path("include"));
    sandbox.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/security/test_sandbox.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRuntimeModule(b, sandbox, base.cpp_flags, "sandbox");
    const infinite_loop = b.addExecutable(.{
        .name = "test_doctest_infinite_loop",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, infinite_loop, base.cpp_flags);
    infinite_loop.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    infinite_loop.root_module.addIncludePath(b.path("include"));
    infinite_loop.root_module.addIncludePath(b.path("src"));
    infinite_loop.root_module.addIncludePath(b.path("tests"));
    infinite_loop.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_infinite_loop.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreLexer(b, infinite_loop, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, infinite_loop, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, infinite_loop, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, infinite_loop, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, infinite_loop, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, infinite_loop, base.c_flags, base.cpp_flags, true, true, true);
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/module/module.cpp"), .flags = base.cpp_flags });
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/module/package_compilation.cpp"), .flags = base.cpp_flags });
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/module/module_semantic_pack.cpp"), .flags = base.cpp_flags });
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/module/package_resolver.cpp"), .flags = base.cpp_flags });
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/module/package_manifest.cpp"), .flags = base.cpp_flags });
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/runtime/startup_trace.cpp"), .flags = base.cpp_flags });
    infinite_loop.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, infinite_loop, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, infinite_loop, "test-doctest-semantic-infinite-loop", "Run infinite loop semantic doctest cases");

    const type_guard = b.addExecutable(.{
        .name = "test_doctest_type_guard",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_guard, base.cpp_flags);
    type_guard.root_module.addIncludePath(b.path("include"));
    type_guard.root_module.addCSourceFile(.{ .file = b.path("tests/doctest/semantic/test_type_guard.cpp"), .flags = base.cpp_flags });
    type_guard.root_module.addCSourceFiles(.{ .files = &.{
        "src/semantic/type_guard.cpp",
        "src/semantic/type_guard_interop.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/type_interner.cpp",
        "src/semantic/type_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, type_guard, "test-doctest-type-guard", "Run type guard doctest cases");

    const type_infer = b.addExecutable(.{
        .name = "test_doctest_type_infer",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_infer, base.cpp_flags);
    type_infer.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    type_infer.root_module.addIncludePath(b.path("include"));
    type_infer.root_module.addIncludePath(b.path("src"));
    type_infer.root_module.addIncludePath(b.path("tests"));
    type_infer.root_module.addCSourceFile(.{ .file = b.path("tests/doctest/semantic/test_type_infer.cpp"), .flags = base.cpp_flags });
    compiler_core.addCompilerCoreModule(b, type_infer, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, type_infer, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, type_infer, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, type_infer, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, type_infer, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, type_infer, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, type_infer, base.c_flags, base.cpp_flags, true, true, true);
    type_infer.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, type_infer, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, type_infer, "test-doctest-type-infer", "Run type inference doctest cases");

    const ffi_suite = b.addExecutable(.{
        .name = "test_doctest_ffi",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ffi_suite, base.cpp_flags);
    ffi_suite.root_module.addIncludePath(b.path("include"));
    ffi_suite.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/runtime/test_ffi.cpp"),
        .flags = base.cpp_flags,
    });
    ffi_suite.root_module.addCSourceFiles(.{ .files = &.{
        "src/runtime/ffi.cpp",
        "src/runtime/ffi_interop.cpp",
    }, .flags = base.cpp_flags });
    const run_ffi = addModule(b, all, ffi_suite, "test-doctest-ffi", "Run FFI doctest cases");
    b.step("test-doctest-runtime-ffi", "Run runtime FFI doctest cases").dependOn(run_ffi);

    const json_api = b.addExecutable(.{
        .name = "test_doctest_json_api",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, json_api, base.cpp_flags);
    json_api.root_module.addIncludePath(b.path("include"));
    json_api.root_module.addIncludePath(b.path("src"));
    json_api.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/stdlib/test_json.cpp"),
        .flags = base.cpp_flags,
    });
    json_api.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/json.cpp"), .flags = base.cpp_flags });
    json_api.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/json_stdlib_interop.cpp"), .flags = base.cpp_flags });
    json_api.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    _ = addModule(b, all, json_api, "test-doctest-json", "Run JSON API doctest cases");

    const semantic_error_suite = b.addExecutable(.{
        .name = "test_doctest_semantic_error",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, semantic_error_suite, base.cpp_flags);
    semantic_error_suite.root_module.addIncludePath(b.path("include"));
    semantic_error_suite.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_semantic_error.cpp"),
        .flags = base.cpp_flags,
    });
    semantic_error_suite.root_module.addCSourceFiles(.{ .files = &.{
        "src/semantic/semantic_error.cpp",
        "src/semantic/semantic_error_interop.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/type_interner.cpp",
        "src/semantic/type_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, semantic_error_suite, "test-doctest-semantic-error", "Run semantic error doctest cases");

    const module_visibility = b.addExecutable(.{
        .name = "test_doctest_module_visibility",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, module_visibility, base.cpp_flags);
    module_visibility.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    module_visibility.root_module.addIncludePath(b.path("include"));
    module_visibility.root_module.addIncludePath(b.path("src"));
    module_visibility.root_module.addIncludePath(b.path("tests"));
    module_visibility.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/module/test_visibility.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreModule(b, module_visibility, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, module_visibility, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, module_visibility, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, module_visibility, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, module_visibility, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, module_visibility, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, module_visibility, base.c_flags, base.cpp_flags, true, true, true);
    module_visibility.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, module_visibility, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, module_visibility, "test-doctest-module-visibility", "Run module visibility doctest cases");

    _ = addModule(b, all, sandbox, "test-doctest-sandbox", "Run sandbox doctest cases");

    const crypto = b.addExecutable(.{
        .name = "test_doctest_crypto",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, crypto, base.cpp_flags);
    crypto.root_module.addIncludePath(b.path("include"));
    crypto.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/security/test_crypto.cpp"),
        .flags = base.cpp_flags,
    });
    crypto.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/security/crypto_vectors_test.cpp"),
        .flags = base.cpp_flags,
    });
    crypto.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/security/crypto_sodium_init_test.cpp"),
        .flags = base.cpp_flags,
    });
    crypto.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/security/crypto_sodium_init_probe.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, crypto, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, crypto, "test-doctest-crypto", "Run cryptographic doctest cases");

    const xml = b.addExecutable(.{
        .name = "test_doctest_xml",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, xml, base.cpp_flags);
    xml.root_module.addIncludePath(b.path("include"));
    xml.root_module.addIncludePath(b.path("src"));
    xml.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/stdlib/test_xml.cpp"),
        .flags = base.cpp_flags,
    });
    xml.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/xml.cpp"), .flags = base.cpp_flags });
    xml.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/xml_interop.cpp"), .flags = base.cpp_flags });
    _ = addModule(b, all, xml, "test-doctest-xml", "Run XML library doctest cases");

    const logger_fallback = b.addExecutable(.{
        .name = "test_doctest_vj_logger_fallback",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, logger_fallback, base.cpp_flags);
    logger_fallback.root_module.addIncludePath(b.path("include"));
    logger_fallback.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/stdlib/test_vj_logger_fallback.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreVjLogger(b, logger_fallback, base.cpp_flags);
    compiler_core.addCompilerCorePlatform(b, logger_fallback, base.cpp_flags);
    _ = addModule(b, all, logger_fallback, "test-doctest-vj-logger-fallback", "Run logger fallback doctest cases");

    const visibility = b.addExecutable(.{
        .name = "test_doctest_visibility",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, visibility, base.cpp_flags);
    visibility.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    visibility.root_module.addIncludePath(b.path("include"));
    visibility.root_module.addIncludePath(b.path("src"));
    visibility.root_module.addIncludePath(b.path("tests"));
    visibility.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_visibility.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreModule(b, visibility, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, visibility, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, visibility, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, visibility, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, visibility, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, visibility, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, visibility, base.c_flags, base.cpp_flags, true, true, true);
    visibility.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, visibility, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, visibility, "test-doctest-visibility", "Run semantic visibility doctest cases");

    const type_alias = b.addExecutable(.{
        .name = "test_doctest_type_alias_semantic",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_alias, base.cpp_flags);
    type_alias.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    type_alias.root_module.addIncludePath(b.path("include"));
    type_alias.root_module.addIncludePath(b.path("src"));
    type_alias.root_module.addIncludePath(b.path("tests"));
    type_alias.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_type_alias_semantic.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreModule(b, type_alias, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, type_alias, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, type_alias, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, type_alias, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, type_alias, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, type_alias, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, type_alias, base.c_flags, base.cpp_flags, true, true, true);
    type_alias.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, type_alias, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, type_alias, "test-doctest-type-alias-semantic", "Run type alias semantic doctest cases");

    const type_alias_parser = b.addExecutable(.{
        .name = "test_doctest_type_alias_parser",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_alias_parser, base.cpp_flags);
    type_alias_parser.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    type_alias_parser.root_module.addIncludePath(b.path("include"));
    type_alias_parser.root_module.addIncludePath(b.path("src"));
    type_alias_parser.root_module.addIncludePath(b.path("tests"));
    type_alias_parser.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/type_alias_parsing_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreModule(b, type_alias_parser, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, type_alias_parser, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, type_alias_parser, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, type_alias_parser, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, type_alias_parser, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, type_alias_parser, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, type_alias_parser, base.c_flags, base.cpp_flags, true, true, true);
    type_alias_parser.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, type_alias_parser, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    const type_alias_parser_run = addModule(b, all, type_alias_parser, "test-doctest-type-alias", "Run type alias parsing doctest cases");
    b.step("test-type-alias", "Run type alias doctest cases").dependOn(type_alias_parser_run);

    const lambda_type_system = b.addExecutable(.{
        .name = "test_doctest_lambda_type_system",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, lambda_type_system, base.cpp_flags);
    lambda_type_system.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    lambda_type_system.root_module.addIncludePath(b.path("include"));
    lambda_type_system.root_module.addIncludePath(b.path("src"));
    lambda_type_system.root_module.addIncludePath(b.path("tests"));
    lambda_type_system.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/lambda_type_system_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreSemantic(b, lambda_type_system, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreLexer(b, lambda_type_system, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, lambda_type_system, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, lambda_type_system, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, lambda_type_system, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreModule(b, lambda_type_system, base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, lambda_type_system, base.c_flags, base.cpp_flags, true, true, true);
    lambda_type_system.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, lambda_type_system, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    const lambda_type_system_run = addModule(b, all, lambda_type_system, "test-doctest-lambda-type-system", "Run lambda type system doctest cases");
    b.step("test-lambda-type-system", "Run lambda type system doctest cases")
        .dependOn(lambda_type_system_run);

    const lambda_semantic = b.addExecutable(.{
        .name = "test_doctest_lambda_semantic",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, lambda_semantic, base.cpp_flags);
    lambda_semantic.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    lambda_semantic.root_module.addIncludePath(b.path("include"));
    lambda_semantic.root_module.addIncludePath(b.path("src"));
    lambda_semantic.root_module.addIncludePath(b.path("tests"));
    lambda_semantic.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/lambda_semantic_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreSemantic(b, lambda_semantic, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreLexer(b, lambda_semantic, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, lambda_semantic, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, lambda_semantic, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, lambda_semantic, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreModule(b, lambda_semantic, base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, lambda_semantic, base.c_flags, base.cpp_flags, true, true, true);
    lambda_semantic.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, lambda_semantic, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    const lambda_semantic_run = addModule(b, all, lambda_semantic, "test-doctest-lambda-semantic", "Run lambda semantic doctest cases");
    b.step("test-lambda-semantic", "Run lambda semantic doctest cases")
        .dependOn(lambda_semantic_run);

    const package_api = b.addExecutable(.{
        .name = "test_doctest_package_api",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, package_api, base.cpp_flags);
    package_api.root_module.addIncludePath(b.path("include"));
    package_api.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/doctest/package/package_api_test.cpp",
            "src/package/package.cpp",
        },
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreUtils(b, package_api, base.c_flags, base.cpp_flags, false, false, false);
    compiler_core.addCompilerCorePlatform(b, package_api, base.cpp_flags);
    const package_api_run = addModule(b, all, package_api, "test-doctest-package-api", "Run package API doctest cases");
    b.step("test-package", "Run package API doctest cases").dependOn(package_api_run);

    const type_system = b.addExecutable(.{
        .name = "test_doctest_type_system",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_system, base.cpp_flags);
    type_system.root_module.addIncludePath(b.path("include"));
    type_system.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/doctest/semantic/type_test.cpp",
            "src/semantic/type.cpp",
            "src/semantic/type_impl_interop.cpp",
        },
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreArenaOnly(b, type_system, base.cpp_flags);
    const type_system_run = addModule(b, all, type_system, "test-doctest-type-system", "Run type system doctest cases");
    b.step("test-type", "Run type system doctest cases").dependOn(type_system_run);

    const type_compat = b.addExecutable(.{
        .name = "test_doctest_type_compat",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_compat, base.cpp_flags);
    type_compat.root_module.addIncludePath(b.path("include"));
    type_compat.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/doctest/semantic/type_compat_test.cpp",
            "src/semantic/type_compat.cpp",
            "src/semantic/type_compat_interop.cpp",
            "src/semantic/type.cpp",
            "src/semantic/type_impl_interop.cpp",
        },
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreArenaOnly(b, type_compat, base.cpp_flags);
    const type_compat_run = addModule(b, all, type_compat, "test-doctest-type-compat", "Run type compatibility doctest cases");
    b.step("test-type-compat", "Run type compatibility doctest cases").dependOn(type_compat_run);

    const type_checker = b.addExecutable(.{
        .name = "test_doctest_type_checker",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, type_checker, base.cpp_flags);
    type_checker.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    type_checker.root_module.addIncludePath(b.path("include"));
    type_checker.root_module.addIncludePath(b.path("src"));
    type_checker.root_module.addIncludePath(b.path("tests"));
    type_checker.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/type_checker_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreSemantic(b, type_checker, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreLexer(b, type_checker, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, type_checker, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, type_checker, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, type_checker, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreModule(b, type_checker, base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, type_checker, base.c_flags, base.cpp_flags, true, true, true);
    type_checker.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, type_checker, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    const type_checker_run = addModule(b, all, type_checker, "test-doctest-type-checker", "Run type checker doctest cases");
    b.step("test-type-checker", "Run type checker doctest cases").dependOn(type_checker_run);
    const call_fact_recheck = b.addRunArtifact(type_checker);
    call_fact_recheck.addArg("--test-case=type_checker_function_recheck_removes_only_owned_call_fact");
    b.step("test-checked-call-fact-recheck", "Verify isolated checked call fact removal on function recheck")
        .dependOn(&call_fact_recheck.step);

    const docgen = b.addExecutable(.{
        .name = "test_doctest_docgen",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, docgen, base.cpp_flags);
    docgen.root_module.addIncludePath(b.path("include"));
    docgen.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/docgen/docgen_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreArenaOnly(b, docgen, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, docgen, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, docgen, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, docgen, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, docgen, base.cpp_flags, true, true);
    compiler_core.addCompilerCorePlatform(b, docgen, base.cpp_flags);
    compiler_core.addCompilerCoreDocgen(b, docgen, base.cpp_flags, false);
    const docgen_run = addModule(b, all, docgen, "test-doctest-docgen", "Run docgen doctest cases");
    b.step("test-docgen", "Run documentation generator doctest cases").dependOn(docgen_run);

    const generic_constraints = b.addExecutable(.{
        .name = "test_doctest_generic_constraints",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, generic_constraints, base.cpp_flags);
    generic_constraints.root_module.addIncludePath(b.path("include"));
    generic_constraints.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/generics/type_constraints_test.cpp"),
        .flags = base.cpp_flags,
    });
    generic_constraints.root_module.addCSourceFiles(.{ .files = &.{
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, generic_constraints, base.cpp_flags);
    const generic_constraints_run = addModule(
        b,
        all,
        generic_constraints,
        "test-doctest-generic-constraints",
        "Run generic constraint doctest cases",
    );
    b.step("test-generics-constraints", "Run generic constraint doctest cases")
        .dependOn(generic_constraints_run);

    const impl_interface = b.addExecutable(.{
        .name = "test_doctest_impl_interface",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, impl_interface, base.cpp_flags);
    impl_interface.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    impl_interface.root_module.addIncludePath(b.path("include"));
    impl_interface.root_module.addIncludePath(b.path("src"));
    impl_interface.root_module.addIncludePath(b.path("tests"));
    impl_interface.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/impl_interface_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreSemantic(b, impl_interface, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreLexer(b, impl_interface, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, impl_interface, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, impl_interface, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, impl_interface, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreModule(b, impl_interface, base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, impl_interface, base.c_flags, base.cpp_flags, true, true, true);
    impl_interface.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, impl_interface, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    const impl_interface_run = addModule(b, all, impl_interface, "test-doctest-impl-interface", "Run interface implementation doctest cases");
    b.step("test-impl-interface", "Run interface implementation doctest cases").dependOn(impl_interface_run);

    const symbol_table = b.addExecutable(.{
        .name = "test_doctest_symbol_table",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, symbol_table, base.cpp_flags);
    symbol_table.root_module.addIncludePath(b.path("include"));
    symbol_table.root_module.addIncludePath(b.path("src"));
    symbol_table.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_symbol_table.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreSymbolSupport(b, symbol_table, base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, symbol_table, base.c_flags, base.cpp_flags, false, false, false);
    _ = addModule(b, all, symbol_table, "test-doctest-symbol-table", "Run symbol table doctest cases");

    const interface_types = b.addExecutable(.{
        .name = "test_doctest_interface_types",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, interface_types, base.cpp_flags);
    interface_types.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    interface_types.root_module.addIncludePath(b.path("include"));
    interface_types.root_module.addIncludePath(b.path("src"));
    interface_types.root_module.addIncludePath(b.path("tests"));
    interface_types.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_interface_types.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreModule(b, interface_types, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, interface_types, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, interface_types, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, interface_types, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, interface_types, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, interface_types, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, interface_types, base.c_flags, base.cpp_flags, true, true, true);
    interface_types.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, interface_types, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, interface_types, "test-doctest-interface-types", "Run interface type doctest cases");

    const interface_semantic = b.addExecutable(.{
        .name = "test_doctest_interface_semantic",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, interface_semantic, base.cpp_flags);
    interface_semantic.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    interface_semantic.root_module.addIncludePath(b.path("include"));
    interface_semantic.root_module.addIncludePath(b.path("src"));
    interface_semantic.root_module.addIncludePath(b.path("tests"));
    interface_semantic.root_module.addCSourceFile(.{ .file = b.path("tests/doctest/semantic/test_interface_semantic.cpp"), .flags = base.cpp_flags });
    compiler_core.addCompilerCoreModule(b, interface_semantic, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, interface_semantic, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, interface_semantic, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, interface_semantic, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, interface_semantic, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, interface_semantic, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, interface_semantic, base.c_flags, base.cpp_flags, true, true, true);
    interface_semantic.root_module.addCSourceFile(.{ .file = b.path("src/vendor/yyjson/src/yyjson.c"), .flags = base.c_flags });
    compiler_core.linkThirdPartyCrypto(b, interface_semantic, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, interface_semantic, "test-doctest-interface-semantic", "Run semantic interface doctest cases");

    const linter = b.addExecutable(.{
        .name = "test_doctest_linter",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    linter.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    addIsolatedRunner(b, linter, base.cpp_flags);
    linter.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/semantic/test_linter.cpp"),
        .flags = base.cpp_flags,
    });
    linter.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    compiler_core.addCompilerCoreLexer(b, linter, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, linter, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, linter, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, linter, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, linter, base.c_flags, base.cpp_flags, true);
    compiler_core.addCompilerCoreUtils(b, linter, base.c_flags, base.cpp_flags, true, true, true);
    compiler_core.addCompilerCoreModule(b, linter, base.cpp_flags);
    compiler_core.linkThirdPartyCrypto(b, linter, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    linter.root_module.addIncludePath(b.path("include"));
    linter.root_module.addIncludePath(b.path("src"));
    linter.root_module.addIncludePath(b.path("tests"));
    linter.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    _ = addModule(b, all, linter, "test-doctest-linter", "Run linter doctest cases");

    const workflow_reduce = b.addExecutable(.{
        .name = "test_doctest_workflow_reduce_type_contract",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    const workflow_flags = base.cpp_flags;
    addIsolatedRunner(b, workflow_reduce, workflow_flags);
    workflow_reduce.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    workflow_reduce.root_module.addIncludePath(b.path("include"));
    workflow_reduce.root_module.addIncludePath(b.path("src"));
    workflow_reduce.root_module.addIncludePath(b.path("tests"));
    workflow_reduce.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    workflow_reduce.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/workflow/reduce_type_contract_test.cpp"),
        .flags = workflow_flags,
    });
    workflow_reduce.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    compiler_core.addCompilerCoreLexer(b, workflow_reduce, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, workflow_reduce, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, workflow_reduce, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, workflow_reduce, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, workflow_reduce, base.c_flags, base.cpp_flags, true);
    compiler_core.addCompilerCoreUtils(b, workflow_reduce, base.c_flags, base.cpp_flags, true, true, true);
    compiler_core.addCompilerCoreModule(b, workflow_reduce, base.cpp_flags);
    compiler_core.linkThirdPartyCrypto(
        b,
        workflow_reduce,
        base.target.result,
        base.cpp_flags,
        base.use_libsodium,
        .{},
    );
    _ = addModule(
        b,
        all,
        workflow_reduce,
        "test-doctest-workflow-reduce-type-contract",
        "Run Workflow reduce type contract doctest cases",
    );

    if (base.target.result.os.tag == .macos or base.target.result.os.tag == .linux) {
        const compilation_timeline = b.addExecutable(.{
            .name = "test_doctest_compilation_timeline",
            .root_module = b.createModule(.{
                .target = base.target,
                .optimize = base.optimize,
                .link_libc = true,
                .link_libcpp = true,
            }),
        });
        addIsolatedRunner(b, compilation_timeline, base.cpp_flags);
        compilation_timeline.root_module.addIncludePath(b.path("engine/cpp/include"));
        compilation_timeline.root_module.addCSourceFile(.{
            .file = b.path("tests/doctest/engine/compilation_timeline_test.cpp"),
            .flags = base.cpp_flags,
        });
        _ = addModule(
            b,
            all,
            compilation_timeline,
            "test-doctest-compilation-timeline",
            "Run compilation timeline doctest cases",
        );
    }

    const sqlite_identity = b.addExecutable(.{
        .name = "test_doctest_sqlite_dependency_identity",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, sqlite_identity, base.cpp_flags);
    sqlite_identity.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    sqlite_identity.root_module.addIncludePath(b.path("engine/cpp/include"));
    sqlite_identity.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/sqlite_dependency_identity_test.cpp"),
        .flags = base.cpp_flags,
    });
    const sqlite_flags = std.mem.concat(b.allocator, []const u8, &.{
        base.c_flags,
        &.{ "-include", b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h") },
    }) catch @panic("out of memory");
    sqlite_identity.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"),
        .flags = sqlite_flags,
    });
    _ = addModule(
        b,
        all,
        sqlite_identity,
        "test-doctest-sqlite-dependency-identity",
        "Run vendored SQLite identity doctest case",
    );

    const datetime_host = b.addExecutable(.{
        .name = "test_doctest_datetime_host",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, datetime_host, base.cpp_flags);
    datetime_host.root_module.addIncludePath(b.path("include"));
    datetime_host.root_module.addIncludePath(b.path("engine/cpp/include"));
    datetime_host.root_module.addIncludePath(b.path("engine/include"));
    datetime_host.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    datetime_host.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/datetime_host_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    datetime_host.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, datetime_host, "test-doctest-datetime-host", "Run UTC date-time host doctest cases");

    const markdown_host = b.addExecutable(.{
        .name = "test_doctest_markdown_host",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, markdown_host, base.cpp_flags);
    markdown_host.root_module.addIncludePath(b.path("include"));
    markdown_host.root_module.addIncludePath(b.path("engine/cpp/include"));
    markdown_host.root_module.addIncludePath(b.path("engine/include"));
    markdown_host.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    markdown_host.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/markdown_host_test.cpp",
        "engine/cpp/src/markdown_host.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    markdown_host.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    compiler_core.addCmarkGfm(b, markdown_host);
    _ = addModule(b, all, markdown_host, "test-doctest-markdown-host", "Run Markdown host doctest cases");

    const crypto_host = b.addExecutable(.{
        .name = "test_doctest_crypto_host",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, crypto_host, base.cpp_flags);
    crypto_host.root_module.addIncludePath(b.path("include"));
    crypto_host.root_module.addIncludePath(b.path("engine/cpp/include"));
    crypto_host.root_module.addIncludePath(b.path("engine/include"));
    crypto_host.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    crypto_host.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/crypto_host_test.cpp",
        "engine/cpp/src/value_store.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    crypto_host.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, crypto_host, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, crypto_host, "test-doctest-crypto-host", "Run Ed25519 crypto host doctest cases");

    const database_resource = b.addExecutable(.{
        .name = "test_doctest_database_resource",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, database_resource, base.cpp_flags);
    database_resource.root_module.addIncludePath(b.path("include"));
    database_resource.root_module.addIncludePath(b.path("engine/cpp/include"));
    database_resource.root_module.addIncludePath(b.path("engine/include"));
    database_resource.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    database_resource.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    database_resource.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    database_resource.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/database_resource_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    database_resource.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    database_resource.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    const database_sqlite_flags = std.mem.concat(b.allocator, []const u8, &.{
        base.c_flags,
        &.{ "-include", b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h") },
    }) catch @panic("out of memory");
    database_resource.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"),
        .flags = database_sqlite_flags,
    });
    _ = addModule(b, all, database_resource, "test-doctest-database-resource", "Run database resource lifecycle doctest case");

    const http_route_index_values = b.addExecutable(.{
        .name = "test_doctest_http_route_index_values",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_route_index_values, base.cpp_flags);
    http_route_index_values.root_module.addIncludePath(b.path("include"));
    http_route_index_values.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_route_index_values.root_module.addIncludePath(b.path("engine/include"));
    http_route_index_values.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    http_route_index_values.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    http_route_index_values.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/http_route_index_values_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    http_route_index_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    http_route_index_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, http_route_index_values, "test-doctest-http-route-index-values", "Run HTTP route index values doctest case");

    const source_representation = b.addExecutable(.{
        .name = "test_doctest_source_representation",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, source_representation, base.cpp_flags);
    source_representation.root_module.addIncludePath(b.path("include"));
    source_representation.root_module.addIncludePath(b.path("engine/cpp/include"));
    source_representation.root_module.addIncludePath(b.path("engine/include"));
    source_representation.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    source_representation.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    source_representation.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/source_representation_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/scope.cpp",
        "src/semantic/scope_interop.cpp",
        "src/semantic/symbol_table.cpp",
        "src/semantic/symbol_table_interop.cpp",
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    source_representation.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    source_representation.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, source_representation, "test-doctest-source-representation", "Run source representation doctest case");

    const aggregate_layout_publication = b.addExecutable(.{
        .name = "test_doctest_aggregate_layout_publication",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, aggregate_layout_publication, base.cpp_flags);
    aggregate_layout_publication.root_module.addIncludePath(b.path("include"));
    aggregate_layout_publication.root_module.addIncludePath(b.path("engine/cpp/include"));
    aggregate_layout_publication.root_module.addIncludePath(b.path("engine/include"));
    aggregate_layout_publication.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    aggregate_layout_publication.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    aggregate_layout_publication.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/aggregate_layout_publication_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    aggregate_layout_publication.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    aggregate_layout_publication.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, aggregate_layout_publication, "test-doctest-aggregate-layout-publication", "Run aggregate layout publication doctest case");

    const sql_value_codec = b.addExecutable(.{
        .name = "test_doctest_sql_value_codec",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, sql_value_codec, base.cpp_flags);
    sql_value_codec.root_module.addIncludePath(b.path("include"));
    sql_value_codec.root_module.addIncludePath(b.path("engine/cpp/include"));
    sql_value_codec.root_module.addIncludePath(b.path("engine/include"));
    sql_value_codec.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    sql_value_codec.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    sql_value_codec.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/sql_value_codec_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    sql_value_codec.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    sql_value_codec.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, sql_value_codec, "test-doctest-sql-value-codec", "Run SQL value codec doctest case");

    const value_flow_profile = b.addExecutable(.{
        .name = "test_doctest_value_flow_profile",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, value_flow_profile, base.cpp_flags);
    value_flow_profile.root_module.addIncludePath(b.path("include"));
    value_flow_profile.root_module.addIncludePath(b.path("engine/cpp/include"));
    value_flow_profile.root_module.addIncludePath(b.path("engine/include"));
    value_flow_profile.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    value_flow_profile.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    value_flow_profile.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/value_flow_profile_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    value_flow_profile.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    value_flow_profile.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, value_flow_profile, "test-doctest-value-flow-profile", "Run value flow profile doctest case");

    const checked_value_layout = b.addExecutable(.{
        .name = "test_doctest_checked_value_layout",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, checked_value_layout, base.cpp_flags);
    checked_value_layout.root_module.addIncludePath(b.path("include"));
    checked_value_layout.root_module.addIncludePath(b.path("engine/cpp/include"));
    checked_value_layout.root_module.addIncludePath(b.path("engine/include"));
    checked_value_layout.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/checked_value_layout_test.cpp"),
        .flags = base.cpp_flags,
    });
    _ = addModule(b, all, checked_value_layout, "test-doctest-checked-value-layout", "Run checked value layout doctest case");

    const checked_type_graph = b.addExecutable(.{
        .name = "test_doctest_checked_type_graph",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, checked_type_graph, base.cpp_flags);
    checked_type_graph.root_module.addIncludePath(b.path("include"));
    checked_type_graph.root_module.addIncludePath(b.path("engine/cpp/include"));
    checked_type_graph.root_module.addIncludePath(b.path("engine/include"));
    checked_type_graph.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/checked_type_graph_test.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/scope.cpp",
        "src/semantic/scope_interop.cpp",
        "src/semantic/symbol_table.cpp",
        "src/semantic/symbol_table_interop.cpp",
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, checked_type_graph, "test-doctest-checked-type-graph", "Run checked type graph doctest case");

    const source_nominal_ownership = b.addExecutable(.{
        .name = "test_doctest_source_nominal_ownership",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, source_nominal_ownership, base.cpp_flags);
    source_nominal_ownership.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    source_nominal_ownership.root_module.addIncludePath(b.path("include"));
    source_nominal_ownership.root_module.addIncludePath(b.path("src"));
    source_nominal_ownership.root_module.addIncludePath(b.path("engine/cpp/include"));
    source_nominal_ownership.root_module.addIncludePath(b.path("engine/include"));
    source_nominal_ownership.root_module.addIncludePath(b.path("tests"));
    source_nominal_ownership.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/engine/source_nominal_ownership_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreModule(b, source_nominal_ownership, base.cpp_flags);
    compiler_core.addCompilerCoreLexer(b, source_nominal_ownership, base.c_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParseSupport(b, source_nominal_ownership, base.cpp_flags, true, true, true, true, true);
    compiler_core.addCompilerCoreParser(b, source_nominal_ownership, base.c_flags, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreLlstarGrammar(b, source_nominal_ownership, base.cpp_flags, true, true);
    compiler_core.addCompilerCoreSemantic(b, source_nominal_ownership, base.c_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreUtils(b, source_nominal_ownership, base.c_flags, base.cpp_flags, true, true, true);
    source_nominal_ownership.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, source_nominal_ownership, base.target.result, base.cpp_flags, base.use_libsodium, .{});
    _ = addModule(b, all, source_nominal_ownership, "test-doctest-source-nominal-ownership", "Run source nominal ownership doctest case");

    const session_type_catalogue_allocation_failure = b.addExecutable(.{
        .name = "test_doctest_session_type_catalogue_allocation_failure",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, session_type_catalogue_allocation_failure, base.cpp_flags);
    session_type_catalogue_allocation_failure.root_module.addIncludePath(b.path("include"));
    session_type_catalogue_allocation_failure.root_module.addIncludePath(b.path("engine/cpp/include"));
    session_type_catalogue_allocation_failure.root_module.addIncludePath(b.path("engine/include"));
    session_type_catalogue_allocation_failure.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/session_type_catalogue_allocation_failure_test.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/scope.cpp",
        "src/semantic/scope_interop.cpp",
        "src/semantic/symbol_table.cpp",
        "src/semantic/symbol_table_interop.cpp",
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, session_type_catalogue_allocation_failure, "test-doctest-session-type-catalogue-allocation-failure", "Run session type catalogue allocation failure doctest case");

    const session_type_catalogue = b.addExecutable(.{
        .name = "test_doctest_session_type_catalogue",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, session_type_catalogue, base.cpp_flags);
    session_type_catalogue.root_module.addIncludePath(b.path("include"));
    session_type_catalogue.root_module.addIncludePath(b.path("engine/cpp/include"));
    session_type_catalogue.root_module.addIncludePath(b.path("engine/include"));
    session_type_catalogue.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/session_type_catalogue_test.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/semantic/scope.cpp",
        "src/semantic/scope_interop.cpp",
        "src/semantic/symbol_table.cpp",
        "src/semantic/symbol_table_interop.cpp",
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(b, all, session_type_catalogue, "test-doctest-session-type-catalogue", "Run session type catalogue doctest case");

    const http_prepared_values = b.addExecutable(.{
        .name = "test_doctest_http_prepared_values",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_prepared_values, base.cpp_flags);
    http_prepared_values.root_module.addIncludePath(b.path("include"));
    http_prepared_values.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_prepared_values.root_module.addIncludePath(b.path("engine/include"));
    http_prepared_values.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    http_prepared_values.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    http_prepared_values.root_module.addIncludePath(b.path("third_party/vendor/simdutf"));
    http_prepared_values.root_module.addIncludePath(b.path("third_party/vendor/libuv/include"));
    http_prepared_values.root_module.addIncludePath(b.path("third_party/vendor/libuv/src"));
    http_prepared_values.root_module.addCSourceFiles(.{ .files = &.{
        "third_party/vendor/libuv/src/inet.c",
        "third_party/vendor/libuv/src/strscpy.c",
    }, .flags = base.c_flags });
    http_prepared_values.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/http_prepared_values_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    http_prepared_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    http_prepared_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, http_prepared_values, "test-doctest-http-prepared-values", "Run HTTP prepared values doctest case");

    const http_rate_limit_values = b.addExecutable(.{
        .name = "test_doctest_http_rate_limit_values",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_rate_limit_values, base.cpp_flags);
    http_rate_limit_values.root_module.addIncludePath(b.path("include"));
    http_rate_limit_values.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_rate_limit_values.root_module.addIncludePath(b.path("engine/include"));
    http_rate_limit_values.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    http_rate_limit_values.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    http_rate_limit_values.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/http_rate_limit_values_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    http_rate_limit_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    http_rate_limit_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, http_rate_limit_values, "test-doctest-http-rate-limit-values", "Run HTTP rate limit value doctest case");

    const http_response_values = b.addExecutable(.{
        .name = "test_doctest_http_response_values",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, http_response_values, base.cpp_flags);
    http_response_values.root_module.addIncludePath(b.path("include"));
    http_response_values.root_module.addIncludePath(b.path("engine/cpp/include"));
    http_response_values.root_module.addIncludePath(b.path("engine/include"));
    http_response_values.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    http_response_values.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    http_response_values.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/http_response_values_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    http_response_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    http_response_values.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    _ = addModule(b, all, http_response_values, "test-doctest-http-response-values", "Run HTTP response value doctest case");

    if (base.target.result.os.tag == .macos or base.target.result.os.tag == .linux) {
        const sqlite_persist_recovery = b.addExecutable(.{
            .name = "test_doctest_sqlite_persist_recovery",
            .root_module = b.createModule(.{
                .target = base.target,
                .optimize = base.optimize,
                .link_libc = true,
                .link_libcpp = true,
            }),
        });
        addIsolatedRunner(b, sqlite_persist_recovery, base.cpp_flags);
        sqlite_persist_recovery.root_module.addIncludePath(b.path("include"));
        sqlite_persist_recovery.root_module.addIncludePath(b.path("engine/cpp/include"));
        sqlite_persist_recovery.root_module.addIncludePath(b.path("engine/include"));
        sqlite_persist_recovery.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
        sqlite_persist_recovery.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
        sqlite_persist_recovery.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
        sqlite_persist_recovery.root_module.addCSourceFiles(.{ .files = &.{
            "tests/doctest/engine/sqlite_persist_recovery_test.cpp",
            "engine/cpp/src/string_unicode.cpp",
            "engine/cpp/src/sqlite_connection.cpp",
            "engine/cpp/src/value_store.cpp",
            "src/semantic/type.cpp",
            "src/semantic/type_impl_interop.cpp",
            "src/utils/arena.cpp",
            "src/utils/arena_interop.cpp",
            "src/runtime/startup_trace.cpp",
        }, .flags = base.cpp_flags });
        sqlite_persist_recovery.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/utf8proc/utf8proc.c"),
            .flags = base.c_flags,
        });
        sqlite_persist_recovery.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/yyjson/src/yyjson.c"),
            .flags = base.c_flags,
        });
        const persist_sqlite_flags = std.mem.concat(b.allocator, []const u8, &.{
            base.c_flags,
            &.{ "-include", b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h") },
        }) catch @panic("out of memory");
        sqlite_persist_recovery.root_module.addCSourceFile(.{
            .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"),
            .flags = persist_sqlite_flags,
        });
        _ = addModule(
            b,
            all,
            sqlite_persist_recovery,
            "test-doctest-sqlite-persist-recovery",
            "Run SQLite persistent crash recovery doctest case",
        );
    }

    const sqlite_statement_owner = b.addExecutable(.{
        .name = "test_doctest_sqlite_statement_owner",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, sqlite_statement_owner, base.cpp_flags);
    sqlite_statement_owner.root_module.addIncludePath(b.path("include"));
    sqlite_statement_owner.root_module.addIncludePath(b.path("engine/cpp/include"));
    sqlite_statement_owner.root_module.addIncludePath(b.path("engine/include"));
    sqlite_statement_owner.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    sqlite_statement_owner.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    sqlite_statement_owner.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    sqlite_statement_owner.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/sqlite_statement_owner_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    sqlite_statement_owner.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    sqlite_statement_owner.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    const statement_sqlite_flags = std.mem.concat(b.allocator, []const u8, &.{
        base.c_flags,
        &.{ "-include", b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h") },
    }) catch @panic("out of memory");
    sqlite_statement_owner.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"),
        .flags = statement_sqlite_flags,
    });
    _ = addModule(
        b,
        all,
        sqlite_statement_owner,
        "test-doctest-sqlite-statement-owner",
        "Run SQLite statement ownership doctest cases",
    );

    const sqlite_worker_queue = b.addExecutable(.{
        .name = "test_doctest_sqlite_worker_queue",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, sqlite_worker_queue, base.cpp_flags);
    sqlite_worker_queue.root_module.addIncludePath(b.path("include"));
    sqlite_worker_queue.root_module.addIncludePath(b.path("engine/cpp/include"));
    sqlite_worker_queue.root_module.addIncludePath(b.path("engine/include"));
    sqlite_worker_queue.root_module.addIncludePath(b.path("src/vendor/utf8proc"));
    sqlite_worker_queue.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    sqlite_worker_queue.root_module.addIncludePath(b.path("src/vendor/sqlite/amalgamation"));
    sqlite_worker_queue.root_module.addCSourceFiles(.{ .files = &.{
        "tests/doctest/engine/sqlite_worker_queue_test.cpp",
        "engine/cpp/src/string_unicode.cpp",
        "engine/cpp/src/sqlite_connection.cpp",
        "engine/cpp/src/value_store.cpp",
        "src/semantic/type.cpp",
        "src/semantic/type_impl_interop.cpp",
        "src/utils/arena.cpp",
        "src/utils/arena_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    sqlite_worker_queue.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/utf8proc/utf8proc.c"),
        .flags = base.c_flags,
    });
    sqlite_worker_queue.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    const worker_sqlite_flags = std.mem.concat(b.allocator, []const u8, &.{
        base.c_flags,
        &.{ "-include", b.pathFromRoot("engine/cpp/include/vj/sqlite_build_policy.h") },
    }) catch @panic("out of memory");
    sqlite_worker_queue.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/sqlite/amalgamation/sqlite3.c"),
        .flags = worker_sqlite_flags,
    });
    _ = addModule(
        b,
        all,
        sqlite_worker_queue,
        "test-doctest-sqlite-worker-queue",
        "Run SQLite worker queue doctest case",
    );

    const ir_utils = b.addExecutable(.{
        .name = "test_doctest_ir_utils",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ir_utils, base.cpp_flags);
    ir_utils.root_module.addIncludePath(b.path("include"));
    ir_utils.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/ir_utils_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, ir_utils, base.cpp_flags);
    ir_utils.root_module.addCSourceFiles(.{ .files = &.{
        "src/ir/ir_utils.cpp",
        "src/ir/ir_utils_interop.cpp",
        "src/ir/ir_utils_interp.cpp",
        "src/ir/ir_utils_interp_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        ir_utils,
        "test-doctest-ir-utils",
        "Run IR utilities doctest cases",
    );

    const opt_integration = b.addExecutable(.{
        .name = "test_doctest_ir_opt_integration",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, opt_integration, base.cpp_flags);
    opt_integration.root_module.addIncludePath(b.path("include"));
    opt_integration.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/opt_integration_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, opt_integration, base.cpp_flags);
    opt_integration.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/opt_pass.cpp",
        "src/codegen/opt_pass_interop.cpp",
        "src/codegen/codegen_passes.cpp",
        "src/codegen/dce.cpp",
        "src/codegen/dce_interop.cpp",
        "src/codegen/cse.cpp",
        "src/codegen/cse_interop.cpp",
        "src/codegen/copy_prop.cpp",
        "src/codegen/copy_prop_interop.cpp",
        "src/codegen/constant_fold.cpp",
        "src/codegen/constant_fold_interop.cpp",
        "src/codegen/const_prop.cpp",
        "src/codegen/const_prop_interop.cpp",
        "src/codegen/algebraic.cpp",
        "src/codegen/algebraic_interop.cpp",
        "src/codegen/strength_reduce.cpp",
        "src/codegen/strength_reduce_interop.cpp",
        "src/codegen/loop_opt.cpp",
        "src/codegen/loop_opt_interop.cpp",
        "src/codegen/pgo.cpp",
        "src/codegen/pgo_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        opt_integration,
        "test-doctest-ir-opt-integration",
        "Run optimization integration doctest cases",
    );

    const ir_builder = b.addExecutable(.{
        .name = "test_doctest_ir_builder",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, ir_builder, base.cpp_flags);
    ir_builder.root_module.addIncludePath(b.path("include"));
    ir_builder.root_module.addIncludePath(b.path("src"));
    ir_builder.root_module.addCMacro("VJ_CPP_PRODUCT_EXECUTION", "1");
    ir_builder.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/ir/ir_builder_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreLexer(b, ir_builder, base.cpp_flags, base.cpp_flags);
    compiler_core.addCompilerCoreParser(b, ir_builder, base.cpp_flags, base.cpp_flags, true, false);
    compiler_core.addCompilerCoreParseSupport(b, ir_builder, base.cpp_flags, false, true, false, true, false);
    compiler_core.addCompilerCoreLlstarGrammar(b, ir_builder, base.cpp_flags, true, false);
    compiler_core.addCompilerCoreSemantic(b, ir_builder, base.cpp_flags, base.cpp_flags, false);
    compiler_core.addCompilerCoreModule(b, ir_builder, base.cpp_flags);
    compiler_core.addCompilerCoreIrMain(b, ir_builder, base.cpp_flags, base.cpp_flags);
    compiler_core.addCompilerCoreUtils(b, ir_builder, base.cpp_flags, base.cpp_flags, false, false, false);
    compiler_core.addCompilerCorePlatform(b, ir_builder, base.cpp_flags);
    ir_builder.root_module.addIncludePath(b.path("src/vendor/yyjson/src"));
    ir_builder.root_module.addCSourceFile(.{
        .file = b.path("src/vendor/yyjson/src/yyjson.c"),
        .flags = base.c_flags,
    });
    ir_builder.root_module.addCSourceFile(.{
        .file = b.path("src/workflow/ir/workflow_ir.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.linkThirdPartyCrypto(b, ir_builder, base.target.result, base.cpp_flags, base.use_libsodium, .{
        .skip_crypto_c = true,
        .skip_project_crypto_cpp = true,
        .skip_modern_uuid = true,
        .skip_mbedtls = true,
    });
    _ = addModule(
        b,
        all,
        ir_builder,
        "test-doctest-ir-builder",
        "Run IR builder doctest cases",
    );

    const optimizer = b.addExecutable(.{
        .name = "test_doctest_codegen_optimizer",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, optimizer, base.cpp_flags);
    optimizer.root_module.addIncludePath(b.path("include"));
    optimizer.root_module.addIncludePath(b.path("src/utils"));
    optimizer.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/optimizer_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, optimizer, base.cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, optimizer, base.cpp_flags);
    compiler_core.addCompilerCoreCodegen(
        b,
        optimizer,
        base.cpp_flags,
        base.cpp_flags,
        true,
        true,
        true,
        true,
        true,
        false,
    );
    compiler_core.addCompilerCoreCodegenSupport(
        b,
        optimizer,
        base.cpp_flags,
        true,
        false,
        false,
        false,
        false,
        false,
        false,
    );
    optimizer.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/bytecode_ir_retention.cpp",
        "src/codegen/bytecode_serial.cpp",
        "src/codegen/bytecode_serial_interop.cpp",
        "src/runtime/startup_trace.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreRuntimeModule(b, optimizer, base.cpp_flags, "types");
    compiler_core.addCompilerCoreRuntimeModule(b, optimizer, base.cpp_flags, "metadata_registry");
    _ = addModule(
        b,
        all,
        optimizer,
        "test-doctest-codegen-optimizer",
        "Run unified optimizer doctest cases",
    );

    const bytecode = b.addExecutable(.{
        .name = "test_doctest_codegen_bytecode",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, bytecode, base.cpp_flags);
    bytecode.root_module.addIncludePath(b.path("include"));
    bytecode.root_module.addIncludePath(b.path("src"));
    bytecode.root_module.addIncludePath(b.path("src/utils"));
    bytecode.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/bytecode_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreIrBase(b, bytecode, base.cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, bytecode, base.cpp_flags);
    compiler_core.addCompilerCoreCodegen(
        b,
        bytecode,
        base.cpp_flags,
        base.cpp_flags,
        false,
        false,
        false,
        false,
        true,
        false,
    );
    compiler_core.addCompilerCoreCodegenSupport(
        b,
        bytecode,
        base.cpp_flags,
        false,
        false,
        false,
        true,
        false,
        false,
        false,
    );
    bytecode.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/bytecode_ir_retention.cpp",
        "src/codegen/bytecode_serial.cpp",
        "src/codegen/bytecode_serial_interop.cpp",
        "src/runtime/startup_trace.cpp",
        "src/codegen/linker.cpp",
        "src/codegen/linker_interop.cpp",
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreRuntimeModule(b, bytecode, base.cpp_flags, "types");
    compiler_core.addCompilerCoreRuntimeModule(b, bytecode, base.cpp_flags, "metadata_registry");
    _ = addModule(
        b,
        all,
        bytecode,
        "test-doctest-codegen-bytecode",
        "Run bytecode module doctest cases",
    );

    const native_codegen = b.addExecutable(.{
        .name = "test_doctest_codegen_native",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, native_codegen, base.cpp_flags);
    native_codegen.root_module.addIncludePath(b.path("include"));
    native_codegen.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/native_test.cpp"),
        .flags = base.cpp_flags,
    });
    native_codegen.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/native.cpp",
        "src/codegen/native_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, native_codegen, base.cpp_flags);
    compiler_core.addCompilerCoreRuntimeModule(b, native_codegen, base.cpp_flags, "types");
    compiler_core.addCompilerCoreRuntimeModule(b, native_codegen, base.cpp_flags, "metadata_registry");
    _ = addModule(
        b,
        all,
        native_codegen,
        "test-doctest-codegen-native",
        "Run native code generation doctest cases",
    );

    if (base.llvm_available) {
        const native_pipeline = b.addExecutable(.{
            .name = "test_doctest_codegen_native_pipeline",
            .root_module = b.createModule(.{
                .target = base.target,
                .optimize = base.optimize,
                .link_libc = true,
                .link_libcpp = true,
            }),
        });
        addIsolatedRunner(b, native_pipeline, base.cpp_flags);
        native_pipeline.root_module.addIncludePath(b.path("include"));
        native_pipeline.root_module.addCSourceFile(.{
            .file = b.path("tests/doctest/codegen/native_pipeline_test.cpp"),
            .flags = base.cpp_flags,
        });
        compiler_core.addCompilerCoreArenaOnly(b, native_pipeline, base.cpp_flags);
        compiler_core.addCompilerCoreIrBase(b, native_pipeline, base.cpp_flags);
        native_pipeline.root_module.addCSourceFiles(.{ .files = &.{
            "src/codegen/llvm_backend.cpp",
            "src/codegen/llvm_backend_interop.cpp",
            "src/codegen/native_jit.cpp",
            "src/codegen/bytecode.cpp",
            "src/codegen/bytecode_interop.cpp",
            "src/codegen/bytecode_ir_retention.cpp",
            "src/codegen/bytecode_emitter.cpp",
            "src/codegen/bytecode_emitter_interop.cpp",
            "src/codegen/lambda_opt.cpp",
            "src/codegen/lambda_opt_interop.cpp",
            "src/codegen/inline.cpp",
            "src/codegen/inline_interop.cpp",
            "src/codegen/bytecode_serial.cpp",
            "src/codegen/bytecode_serial_interop.cpp",
            "src/ir/cfg.cpp",
            "src/ir/cfg_interop.cpp",
            "src/platform/platform.cpp",
            "src/platform/platform_interop.cpp",
            "src/runtime/startup_trace.cpp",
        }, .flags = base.cpp_flags });
        compiler_core.addCompilerCoreRuntimeModule(b, native_pipeline, base.cpp_flags, "types");
        compiler_core.addCompilerCoreRuntimeModule(b, native_pipeline, base.cpp_flags, "metadata_registry");
        _ = addModuleWithEnvironment(
            b,
            all,
            native_pipeline,
            "test-doctest-codegen-native-pipeline",
            "Run native pipeline doctest cases",
            "VJ_VJ_BINARY",
            b.fmt("{s}/bin/vj", .{b.install_prefix}),
            b.install_prefix,
        );
        native_pipeline.root_module.addSystemIncludePath(.{ .cwd_relative = base.llvm_include_dir });
        const llvm_library_path = b.fmt("{s}/lib{s}.{s}", .{
            base.llvm_lib_dir,
            base.llvm_lib_name,
            if (base.target.result.os.tag == .macos) "dylib" else if (base.target.result.os.tag == .windows) "lib" else "so",
        });
        native_pipeline.root_module.addObjectFile(.{ .cwd_relative = llvm_library_path });
        native_pipeline.root_module.addCMacro("VJ_HAS_LLVM", "1");
    }

    const linker_diagnostics = b.addExecutable(.{
        .name = "test_doctest_codegen_linker_diagnostics",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, linker_diagnostics, base.cpp_flags);
    linker_diagnostics.root_module.addIncludePath(b.path("include"));
    linker_diagnostics.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/linker_diagnostics_test.cpp"),
        .flags = base.cpp_flags,
    });
    linker_diagnostics.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/linker_diagnostics.cpp",
        "src/codegen/linker_diagnostics_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        linker_diagnostics,
        "test-doctest-codegen-linker-diagnostics",
        "Run linker diagnostics doctest cases",
    );

    const linker_error_handling = b.addExecutable(.{
        .name = "test_doctest_codegen_linker_error_handling",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, linker_error_handling, base.cpp_flags);
    linker_error_handling.root_module.addIncludePath(b.path("include"));
    linker_error_handling.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/linker_error_handling_test.cpp"),
        .flags = base.cpp_flags,
    });
    linker_error_handling.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/native_linker.cpp",
        "src/codegen/native_linker_interop.cpp",
        "src/codegen/native_linker_lld.cpp",
        "src/codegen/native_linker_lld_interop.cpp",
        "src/codegen/linker_diagnostics.cpp",
        "src/codegen/linker_diagnostics_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, linker_error_handling, base.cpp_flags);
    linker_error_handling.root_module.addCSourceFiles(.{ .files = &.{
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCorePlatform(b, linker_error_handling, base.cpp_flags);
    for (compiler_core.getPlatformLibs(base.target.result)) |lib| {
        linker_error_handling.root_module.linkSystemLibrary(lib, .{});
    }
    _ = addModule(
        b,
        all,
        linker_error_handling,
        "test-doctest-codegen-linker-error-handling",
        "Run native linker error handling doctest cases",
    );

    const native_linker_integration = b.addExecutable(.{
        .name = "test_doctest_codegen_native_linker_integration",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, native_linker_integration, base.cpp_flags);
    native_linker_integration.root_module.addIncludePath(b.path("include"));
    native_linker_integration.root_module.addIncludePath(b.path("src"));
    native_linker_integration.root_module.addIncludePath(b.path("tests"));
    native_linker_integration.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/native_linker_integration_test.cpp"),
        .flags = base.cpp_flags,
    });
    native_linker_integration.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/native_linker.cpp",
        "src/codegen/native_linker_interop.cpp",
        "src/codegen/native_linker_lld.cpp",
        "src/codegen/native_linker_lld_interop.cpp",
        "src/codegen/linker_diagnostics.cpp",
        "src/codegen/linker_diagnostics_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, native_linker_integration, base.cpp_flags);
    native_linker_integration.root_module.addCSourceFiles(.{ .files = &.{
        "src/utils/hashtable.cpp",
        "src/utils/hashtable_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCorePlatform(b, native_linker_integration, base.cpp_flags);
    for (compiler_core.getPlatformLibs(base.target.result)) |lib| {
        native_linker_integration.root_module.linkSystemLibrary(lib, .{});
    }
    _ = addModule(
        b,
        all,
        native_linker_integration,
        "test-doctest-codegen-native-linker-integration",
        "Run native linker integration doctest cases",
    );

    const regalloc = b.addExecutable(.{
        .name = "test_doctest_codegen_regalloc",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, regalloc, base.cpp_flags);
    regalloc.root_module.addIncludePath(b.path("include"));
    regalloc.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/regalloc_test.cpp"),
        .flags = base.cpp_flags,
    });
    compiler_core.addCompilerCoreRegallocOnly(b, regalloc, base.cpp_flags);
    _ = addModule(
        b,
        all,
        regalloc,
        "test-doctest-codegen-regalloc",
        "Run register allocation doctest cases",
    );

    const wasm = b.addExecutable(.{
        .name = "test_doctest_codegen_wasm",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, wasm, base.cpp_flags);
    wasm.root_module.addIncludePath(b.path("include"));
    wasm.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/wasm_test.cpp"),
        .flags = base.cpp_flags,
    });
    wasm.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/wasm.cpp",
        "src/codegen/wasm_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreIrBase(b, wasm, base.cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, wasm, base.cpp_flags);
    _ = addModule(
        b,
        all,
        wasm,
        "test-doctest-codegen-wasm",
        "Run WebAssembly backend doctest cases",
    );

    const object_file = b.addExecutable(.{
        .name = "test_doctest_codegen_object_file",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, object_file, base.cpp_flags);
    object_file.root_module.addIncludePath(b.path("include"));
    object_file.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/object_file_test.cpp"),
        .flags = base.cpp_flags,
    });
    object_file.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/object_file.cpp",
        "src/codegen/object_file_interop.cpp",
        "src/codegen/object_file_elf.cpp",
        "src/codegen/object_file_elf_interop.cpp",
        "src/codegen/object_file_macho.cpp",
        "src/codegen/object_file_macho_interop.cpp",
        "src/codegen/object_file_coff.cpp",
        "src/codegen/object_file_coff_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, object_file, base.cpp_flags);
    _ = addModule(
        b,
        all,
        object_file,
        "test-doctest-codegen-object-file",
        "Run object file doctest cases",
    );

    const backend = b.addExecutable(.{
        .name = "test_doctest_codegen_backend",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, backend, base.cpp_flags);
    backend.root_module.addIncludePath(b.path("include"));
    backend.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/backend_test.cpp"),
        .flags = base.cpp_flags,
    });
    backend.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/backend.cpp",
        "src/codegen/backend_interop.cpp",
        "src/codegen/backend_targets.cpp",
        "src/codegen/backend_targets_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreIrBase(b, backend, base.cpp_flags);
    compiler_core.addCompilerCoreArenaOnly(b, backend, base.cpp_flags);
    compiler_core.addCompilerCoreRegallocOnly(b, backend, base.cpp_flags);
    _ = addModule(
        b,
        all,
        backend,
        "test-doctest-codegen-backend",
        "Run code generation backend doctest cases",
    );

    const object_file_integration = b.addExecutable(.{
        .name = "test_doctest_codegen_object_file_integration",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, object_file_integration, base.cpp_flags);
    object_file_integration.root_module.addIncludePath(b.path("include"));
    object_file_integration.root_module.addIncludePath(b.path("tests"));
    object_file_integration.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/object_file_integration_test.cpp"),
        .flags = base.cpp_flags,
    });
    object_file_integration.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/object_file.cpp",
        "src/codegen/object_file_interop.cpp",
        "src/codegen/object_file_elf.cpp",
        "src/codegen/object_file_elf_interop.cpp",
        "src/codegen/object_file_macho.cpp",
        "src/codegen/object_file_macho_interop.cpp",
        "src/codegen/object_file_coff.cpp",
        "src/codegen/object_file_coff_interop.cpp",
    }, .flags = base.cpp_flags });
    compiler_core.addCompilerCoreArenaOnly(b, object_file_integration, base.cpp_flags);
    _ = addModule(
        b,
        all,
        object_file_integration,
        "test-doctest-codegen-object-file-integration",
        "Run object file integration doctest case",
    );

    const bc_peephole = b.addExecutable(.{
        .name = "test_doctest_codegen_bc_peephole",
        .root_module = b.createModule(.{
            .target = base.target,
            .optimize = base.optimize,
            .link_libc = true,
            .link_libcpp = true,
        }),
    });
    addIsolatedRunner(b, bc_peephole, base.cpp_flags);
    bc_peephole.root_module.addIncludePath(b.path("include"));
    bc_peephole.root_module.addCSourceFile(.{
        .file = b.path("tests/doctest/codegen/bc_peephole_test.cpp"),
        .flags = base.cpp_flags,
    });
    bc_peephole.root_module.addCSourceFiles(.{ .files = &.{
        "src/codegen/bc_peephole.cpp",
        "src/codegen/bc_peephole_interop.cpp",
    }, .flags = base.cpp_flags });
    _ = addModule(
        b,
        all,
        bc_peephole,
        "test-doctest-codegen-bc-peephole",
        "Run bytecode peephole doctest cases",
    );
}
