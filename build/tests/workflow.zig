const std = @import("std");
const build_context = @import("../context.zig");

/// Shared inputs needed to register source-backed Workflow test targets.
///
/// The caller owns the shared libraries. This Module only creates the test
/// executable, run artifact, and named step for one Workflow test case.
pub const Context = struct {
    base: *const build_context.BuildContext,
    application_runtime: *std.Build.Step.Compile,
    workflow_library: *std.Build.Step.Compile,
    core_library: *std.Build.Step.Compile,
};

pub const Options = struct {
    include_tests: bool = false,
    include_src: bool = false,
    flags: ?[]const []const u8 = null,
};

pub fn addSourceBackedTest(
    context: *const Context,
    comptime artifact_name: []const u8,
    source_path: []const u8,
    step_name: []const u8,
    description: []const u8,
    options: Options,
) void {
    const b = context.base.build;
    const executable = b.addExecutable(.{
        .name = artifact_name,
        .root_module = b.createModule(.{
            .target = context.base.target,
            .optimize = context.base.optimize,
        }),
    });
    executable.root_module.addCSourceFile(.{
        .file = b.path(source_path),
        .flags = options.flags orelse context.base.cpp_flags,
    });
    executable.root_module.addIncludePath(b.path("include"));
    if (options.include_tests) executable.root_module.addIncludePath(b.path("tests"));
    if (options.include_src) executable.root_module.addIncludePath(b.path("src"));
    executable.root_module.linkLibrary(context.application_runtime);
    executable.root_module.linkLibrary(context.workflow_library);
    executable.root_module.linkLibrary(context.core_library);
    executable.root_module.link_libc = true;
    executable.root_module.linkSystemLibrary("c++", .{});

    const run = b.addRunArtifact(executable);
    const step = b.step(step_name, description);
    step.dependOn(&run.step);
}

/// Register the complete source-backed Workflow test domain.
///
/// Keeping the case catalogue beside the registrar makes the root build file
/// an orchestration boundary. The catalogue remains explicit so every public
/// step name and source-backed test is visible in one domain-owned file.
pub fn addSteps(context: *const Context) void {
    const b = context.base.build;
    const generated_contextual_native = b.addSystemCommand(&.{
        "bash", "scripts/workflow/native/test_contextual_controls.sh",
    });
    generated_contextual_native.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    generated_contextual_native.step.dependOn(b.getInstallStep());
    const generated_contextual_native_step = b.step(
        "test-workflow-native-contextual-controls",
        "Run generated VJ source contextual-controls native gate",
    );
    generated_contextual_native_step.dependOn(&generated_contextual_native.step);

    addSourceBackedTest(
        context,
        "test_workflow_reduce_type_contract",
        "tests/workflow/test_workflow_reduce_type_contract.cpp",
        "test-workflow-reduce-type-contract",
        "Run Workflow MAP/reduce element type contract tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_lowering",
        "tests/workflow/test_workflow_source_lowering.cpp",
        "test-workflow-source-lowering",
        "Run Workflow source-to-IR lowering tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_contextual_lowering",
        "tests/workflow/test_workflow_contextual_lowering.cpp",
        "test-workflow-contextual-lowering",
        "Run native contextual control source-to-IR lowering tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_structured_runtime",
        "tests/workflow/test_structured_runtime.cpp",
        "test-workflow-structured-runtime",
        "Run structured Workflow runtime and suspension tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_contextual_durable",
        "tests/workflow/test_workflow_contextual_durable.cpp",
        "test-workflow-contextual-durable",
        "Run durable delay/timer suspension and replay tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_contextual_event_durable",
        "tests/workflow/test_workflow_contextual_event_durable.cpp",
        "test-workflow-contextual-event-durable",
        "Run durable awaitEvent subscription and replay tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_host",
        "tests/workflow/test_workflow_source_vm_host.cpp",
        "test-workflow-source-vm-host",
        "Run source-backed VM Workflow host execution tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_object_member_compound",
        "tests/workflow/test_workflow_source_vm_mutable_object_member_compound.cpp",
        "test-workflow-source-vm-mutable-object-member-compound",
        "Run mutable object member compound assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_choose_mutable_object_member",
        "tests/workflow/test_workflow_source_vm_choose_mutable_object_member.cpp",
        "test-workflow-source-vm-choose-mutable-object-member",
        "Run choose-arm mutable object member source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_nested_object_member",
        "tests/workflow/test_workflow_source_vm_mutable_nested_object_member.cpp",
        "test-workflow-source-vm-mutable-nested-object-member",
        "Run mutable nested object member assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_nested_aggregate_path",
        "tests/workflow/test_workflow_source_vm_mutable_nested_aggregate_path.cpp",
        "test-workflow-source-vm-mutable-nested-aggregate-path",
        "Run mutable nested member/index path assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_nested_scalar_path",
        "tests/workflow/test_workflow_source_vm_mutable_nested_scalar_path.cpp",
        "test-workflow-source-vm-mutable-nested-scalar-path",
        "Run nested scalar path assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_nested_scalar_path_compound",
        "tests/workflow/test_workflow_source_vm_mutable_nested_scalar_path_compound.cpp",
        "test-workflow-source-vm-mutable-nested-scalar-path-compound",
        "Run nested scalar path compound assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_array_index_compound",
        "tests/workflow/test_workflow_source_vm_mutable_array_index_compound.cpp",
        "test-workflow-source-vm-mutable-array-index-compound",
        "Run mutable array index compound assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_dynamic_array_index",
        "tests/workflow/test_workflow_source_vm_mutable_dynamic_array_index.cpp",
        "test-workflow-source-vm-mutable-dynamic-array-index",
        "Run mutable dynamic array index assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_dynamic_object_key",
        "tests/workflow/test_workflow_source_vm_mutable_dynamic_object_key.cpp",
        "test-workflow-source-vm-mutable-dynamic-object-key",
        "Run mutable dynamic object key assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_nested_dynamic_object_key",
        "tests/workflow/test_workflow_source_vm_mutable_nested_dynamic_object_key.cpp",
        "test-workflow-source-vm-mutable-nested-dynamic-object-key",
        "Run mutable nested dynamic object key assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_nested_dynamic_array_index",
        "tests/workflow/test_workflow_source_vm_mutable_nested_dynamic_array_index.cpp",
        "test-workflow-source-vm-mutable-nested-dynamic-array-index",
        "Run mutable nested dynamic array index assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_double_dynamic_object_key",
        "tests/workflow/test_workflow_source_vm_mutable_double_dynamic_object_key.cpp",
        "test-workflow-source-vm-mutable-double-dynamic-object-key",
        "Run mutable double dynamic object key assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_triple_dynamic_object_key",
        "tests/workflow/test_workflow_source_vm_mutable_triple_dynamic_object_key.cpp",
        "test-workflow-source-vm-mutable-triple-dynamic-object-key",
        "Run mutable triple dynamic object key assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_mutable_quadruple_dynamic_object_key",
        "tests/workflow/test_workflow_source_vm_mutable_quadruple_dynamic_object_key.cpp",
        "test-workflow-source-vm-mutable-quadruple-dynamic-object-key",
        "Run mutable quadruple dynamic object key assignment source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_shallow_object_destructuring",
        "tests/workflow/test_workflow_source_vm_shallow_object_destructuring.cpp",
        "test-workflow-source-vm-shallow-object-destructuring",
        "Run shallow object destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_shallow_array_destructuring",
        "tests/workflow/test_workflow_source_vm_shallow_array_destructuring.cpp",
        "test-workflow-source-vm-shallow-array-destructuring",
        "Run shallow array destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_array_destructuring",
        "tests/workflow/test_workflow_source_vm_nested_array_destructuring.cpp",
        "test-workflow-source-vm-nested-array-destructuring",
        "Run nested array destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_tuple_destructuring",
        "tests/workflow/test_workflow_source_vm_nested_tuple_destructuring.cpp",
        "test-workflow-source-vm-nested-tuple-destructuring",
        "Run nested tuple destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_struct_destructuring",
        "tests/workflow/test_workflow_source_vm_nested_struct_destructuring.cpp",
        "test-workflow-source-vm-nested-struct-destructuring",
        "Run nested struct destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_array_rest_destructuring",
        "tests/workflow/test_workflow_source_vm_array_rest_destructuring.cpp",
        "test-workflow-source-vm-array-rest-destructuring",
        "Run array rest destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_array_prefix_rest_destructuring",
        "tests/workflow/test_workflow_source_vm_array_prefix_rest_destructuring.cpp",
        "test-workflow-source-vm-array-prefix-rest-destructuring",
        "Run array prefix rest destructuring source VM evidence",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_applied_schema_result_member",
        "tests/workflow/test_workflow_source_vm_nested_applied_schema_result_member.cpp",
        "test-workflow-source-vm-nested-applied-schema-result-member",
        "Run the nested applied schema result member source-backed VM gate",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_schema_result_sink_probe",
        "tests/workflow/test_workflow_source_vm_schema_result_sink_probe.cpp",
        "test-workflow-source-vm-schema-result-sink-probe",
        "Run the explicit schema result sink probe source-backed VM gate",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_runtime_aggregate_sink",
        "tests/workflow/test_workflow_source_vm_imported_generic_runtime_aggregate_sink.cpp",
        "test-workflow-source-vm-imported-generic-runtime-aggregate-sink",
        "Run imported generic aggregate Workflow sink VM parity test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_runtime_expression_sinks",
        "tests/workflow/test_workflow_source_vm_imported_generic_runtime_expression_sinks.cpp",
        "test-workflow-source-vm-imported-generic-runtime-expression-sinks",
        "Run imported generic runtime expression sink VM parity test",
        .{},
    );

    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_subtraction_output",
        "tests/workflow/test_workflow_source_vm_float_subtraction_output.cpp",
        "test-workflow-source-vm-float-subtraction-output",
        "Run the source-backed VM float subtraction output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_multiplication_output",
        "tests/workflow/test_workflow_source_vm_float_multiplication_output.cpp",
        "test-workflow-source-vm-float-multiplication-output",
        "Run the source-backed VM float multiplication output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_division_output",
        "tests/workflow/test_workflow_source_vm_float_division_output.cpp",
        "test-workflow-source-vm-float-division-output",
        "Run the source-backed VM float division output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_modulo_output",
        "tests/workflow/test_workflow_source_vm_float_modulo_output.cpp",
        "test-workflow-source-vm-float-modulo-output",
        "Run the source-backed VM float modulo output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_schema_result_mixed_addition_output",
        "tests/workflow/test_workflow_source_vm_schema_result_with_mixed_addition_output.cpp",
        "test-workflow-source-vm-schema-result-mixed-addition-output",
        "Run the source-backed VM mixed schema-result addition output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_schema_result_mixed_subtraction_output",
        "tests/workflow/test_workflow_source_vm_schema_result_with_mixed_subtraction_output.cpp",
        "test-workflow-source-vm-schema-result-mixed-subtraction-output",
        "Run the source-backed VM mixed schema-result subtraction output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_schema_result_mixed_multiplication_output",
        "tests/workflow/test_workflow_source_vm_schema_result_with_mixed_multiplication_output.cpp",
        "test-workflow-source-vm-schema-result-mixed-multiplication-output",
        "Run the source-backed VM mixed schema-result multiplication output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_schema_result_mixed_division_output",
        "tests/workflow/test_workflow_source_vm_schema_result_with_mixed_division_output.cpp",
        "test-workflow-source-vm-schema-result-mixed-division-output",
        "Run the source-backed VM mixed schema-result division output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_schema_result_mixed_modulo_output",
        "tests/workflow/test_workflow_source_vm_schema_result_with_mixed_modulo_output.cpp",
        "test-workflow-source-vm-schema-result-mixed-modulo-output",
        "Run the source-backed VM mixed schema-result modulo output gate",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_timeout",
        "tests/workflow/test_workflow_source_vm_timeout.cpp",
        "test-workflow-source-vm-timeout",
        "Run source-backed VM timeout host tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_retry",
        "tests/workflow/test_workflow_source_vm_retry.cpp",
        "test-workflow-source-vm-retry",
        "Run source-backed VM retry host tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_once",
        "tests/workflow/test_workflow_source_vm_once.cpp",
        "test-workflow-source-vm-once",
        "Run source-backed VM once/idempotency host tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_retry_once",
        "tests/workflow/test_workflow_source_vm_retry_once.cpp",
        "test-workflow-source-vm-retry-once",
        "Run source-backed VM retry/once interaction tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_compensation",
        "tests/workflow/test_workflow_source_vm_compensation.cpp",
        "test-workflow-source-vm-compensation",
        "Run source-backed VM compensation host tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_compensation_snapshot",
        "tests/workflow/test_workflow_source_vm_compensation_snapshot.cpp",
        "test-workflow-source-vm-compensation-snapshot",
        "Run source-backed VM durable compensation snapshot tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_parallel_compensation",
        "tests/workflow/test_workflow_source_vm_parallel_compensation.cpp",
        "test-workflow-source-vm-parallel-compensation",
        "Run source-backed VM parallel compensation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_retry_compensation",
        "tests/workflow/test_workflow_source_vm_retry_compensation.cpp",
        "test-workflow-source-vm-retry-compensation",
        "Run source-backed VM retry compensation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_try",
        "tests/workflow/test_workflow_source_vm_try.cpp",
        "test-workflow-source-vm-try",
        "Run source-backed VM try/catch/finally tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_cancel",
        "tests/workflow/test_workflow_source_vm_cancel.cpp",
        "test-workflow-source-vm-cancel",
        "Run source-backed VM cancellation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_cancel_parent",
        "tests/workflow/test_workflow_source_vm_cancel_parent.cpp",
        "test-workflow-source-vm-cancel-parent",
        "Run source-backed VM parent-scope cancellation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_cancel_expression",
        "tests/workflow/test_workflow_source_vm_cancel_expression.cpp",
        "test-workflow-source-vm-cancel-expression",
        "Run source-backed VM expression-target cancellation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_try_suspension",
        "tests/workflow/test_workflow_source_vm_try_suspension.cpp",
        "test-workflow-source-vm-try-suspension",
        "Run source-backed VM suspended try/catch/finally tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_generic_activity",
        "tests/workflow/test_workflow_source_vm_nullable_generic_activity.cpp",
        "test-workflow-source-vm-nullable-generic-activity",
        "Run source-backed VM nullable generic Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_generic_schema_result",
        "tests/workflow/test_workflow_source_vm_nullable_generic_schema_result.cpp",
        "test-workflow-source-vm-nullable-generic-schema-result",
        "Run source-backed VM nullable generic schema result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_integer_static_literal_with_activity.cpp",
        "test-workflow-source-vm-integer-static-literal-with-activity",
        "Run source-backed VM integer static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_integer_helper_with_activity.cpp",
        "test-workflow-source-vm-integer-helper-with-activity",
        "Run integer helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_integer_returning_activity_with.cpp",
        "test-workflow-source-vm-integer-returning-activity-with",
        "Run integer returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_float_returning_activity_with.cpp",
        "test-workflow-source-vm-float-returning-activity-with",
        "Run float returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_boolean_returning_activity_with.cpp",
        "test-workflow-source-vm-boolean-returning-activity-with",
        "Run boolean returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_string_returning_activity_with.cpp",
        "test-workflow-source-vm-string-returning-activity-with",
        "Run string returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_null_returning_activity_with.cpp",
        "test-workflow-source-vm-null-returning-activity-with",
        "Run null returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_returning_activity_with.cpp",
        "test-workflow-source-vm-nullable-scalar-returning-activity-with",
        "Run nullable scalar returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_object_returning_activity_with.cpp",
        "test-workflow-source-vm-object-returning-activity-with",
        "Run object returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_any_returning_activity_with.cpp",
        "test-workflow-source-vm-any-returning-activity-with",
        "Run any returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_nullable_object_returning_activity_with.cpp",
        "test-workflow-source-vm-nullable-object-returning-activity-with",
        "Run nullable object returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_any_array_returning_activity_with.cpp",
        "test-workflow-source-vm-any-array-returning-activity-with",
        "Run any-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_nullable_array_returning_activity_with.cpp",
        "test-workflow-source-vm-nullable-array-returning-activity-with",
        "Run nullable-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_int_array_returning_activity_with.cpp",
        "test-workflow-source-vm-int-array-returning-activity-with",
        "Run int-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_float_array_returning_activity_with.cpp",
        "test-workflow-source-vm-float-array-returning-activity-with",
        "Run float-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_bool_array_returning_activity_with.cpp",
        "test-workflow-source-vm-bool-array-returning-activity-with",
        "Run bool-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_string_array_returning_activity_with.cpp",
        "test-workflow-source-vm-string-array-returning-activity-with",
        "Run string-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_object_array_returning_activity_with.cpp",
        "test-workflow-source-vm-object-array-returning-activity-with",
        "Run object-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_nested_int_array_returning_activity_with.cpp",
        "test-workflow-source-vm-nested-int-array-returning-activity-with",
        "Run nested-int-array returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_named_schema_returning_activity_with.cpp",
        "test-workflow-source-vm-named-schema-returning-activity-with",
        "Run named-schema returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_imported_schema_returning_activity_with.cpp",
        "test-workflow-source-vm-imported-schema-returning-activity-with",
        "Run imported-schema returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_generic_schema_returning_activity_with.cpp",
        "test-workflow-source-vm-generic-schema-returning-activity-with",
        "Run generic-schema returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_returning_activity_with",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_returning_activity_with.cpp",
        "test-workflow-source-vm-generic-alias-schema-returning-activity-with",
        "Run generic-alias schema returning Activity with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_named_schema_helper_with_activity.cpp",
        "test-workflow-source-vm-named-schema-helper-with-activity",
        "Run named-schema helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_imported_schema_helper_with_activity.cpp",
        "test-workflow-source-vm-imported-schema-helper-with-activity",
        "Run imported-schema helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_generic_schema_helper_with_activity.cpp",
        "test-workflow-source-vm-generic-schema-helper-with-activity",
        "Run generic-schema helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_helper_with_activity.cpp",
        "test-workflow-source-vm-generic-alias-schema-helper-with-activity",
        "Run generic-alias schema helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_helper_output",
        "tests/workflow/test_workflow_source_vm_imported_schema_helper_output.cpp",
        "test-workflow-source-vm-imported-schema-helper-output",
        "Run imported-schema helper output Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_helper_publish",
        "tests/workflow/test_workflow_source_vm_imported_schema_helper_publish.cpp",
        "test-workflow-source-vm-imported-schema-helper-publish",
        "Run imported-schema helper publish Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_helper_artifact",
        "tests/workflow/test_workflow_source_vm_imported_schema_helper_artifact.cpp",
        "test-workflow-source-vm-imported-schema-helper-artifact",
        "Run imported-schema helper artifact Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_helper_output",
        "tests/workflow/test_workflow_source_vm_generic_schema_helper_output.cpp",
        "test-workflow-source-vm-generic-schema-helper-output",
        "Run generic-schema helper output Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_helper_publish",
        "tests/workflow/test_workflow_source_vm_generic_schema_helper_publish.cpp",
        "test-workflow-source-vm-generic-schema-helper-publish",
        "Run generic-schema helper publish Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_helper_artifact",
        "tests/workflow/test_workflow_source_vm_generic_schema_helper_artifact.cpp",
        "test-workflow-source-vm-generic-schema-helper-artifact",
        "Run generic-schema helper artifact Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_helper_output",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_helper_output.cpp",
        "test-workflow-source-vm-generic-alias-schema-helper-output",
        "Run generic-alias-schema helper output Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_helper_publish",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_helper_publish.cpp",
        "test-workflow-source-vm-generic-alias-schema-helper-publish",
        "Run generic-alias-schema helper publish Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_helper_artifact",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_helper_artifact.cpp",
        "test-workflow-source-vm-generic-alias-schema-helper-artifact",
        "Run generic-alias-schema helper artifact Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_float_helper_with_activity.cpp",
        "test-workflow-source-vm-float-helper-with-activity",
        "Run float helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_string_helper_with_activity.cpp",
        "test-workflow-source-vm-string-helper-with-activity",
        "Run string helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_null_helper_with_activity.cpp",
        "test-workflow-source-vm-null-helper-with-activity",
        "Run null helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_boolean_helper_with_activity.cpp",
        "test-workflow-source-vm-boolean-helper-with-activity",
        "Run boolean helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_helper_with_activity.cpp",
        "test-workflow-source-vm-nullable-scalar-helper-with-activity",
        "Run nullable scalar helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_output_helper",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_output_helper.cpp",
        "test-workflow-source-vm-nullable-scalar-output-helper",
        "Run source-backed VM nullable scalar output helper tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_publish_helper",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_publish_helper.cpp",
        "test-workflow-source-vm-nullable-scalar-publish-helper",
        "Run source-backed VM nullable scalar publish helper tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_artifact_binding",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_artifact_binding.cpp",
        "test-workflow-source-vm-nullable-scalar-artifact-binding",
        "Run source-backed VM nullable scalar artifact binding tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_artifact_helper",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_artifact_helper.cpp",
        "test-workflow-source-vm-nullable-scalar-artifact-helper",
        "Run source-backed VM nullable scalar artifact helper tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_returning_activity_artifact.cpp",
        "test-workflow-source-vm-nullable-scalar-returning-activity-artifact",
        "Run source-backed VM nullable scalar returning Activity artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_returning_activity_output.cpp",
        "test-workflow-source-vm-nullable-scalar-returning-activity-output",
        "Run source-backed VM nullable scalar returning Activity output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_returning_activity_publish.cpp",
        "test-workflow-source-vm-nullable-scalar-returning-activity-publish",
        "Run source-backed VM nullable scalar returning Activity publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_helper_output",
        "tests/workflow/test_workflow_source_vm_object_helper_output.cpp",
        "test-workflow-source-vm-object-helper-output",
        "Run source-backed VM object helper output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_helper_publish",
        "tests/workflow/test_workflow_source_vm_object_helper_publish.cpp",
        "test-workflow-source-vm-object-helper-publish",
        "Run source-backed VM object helper publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_helper_artifact",
        "tests/workflow/test_workflow_source_vm_object_helper_artifact.cpp",
        "test-workflow-source-vm-object-helper-artifact",
        "Run source-backed VM object helper artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_object_returning_activity_output.cpp",
        "test-workflow-source-vm-object-returning-activity-output",
        "Run source-backed VM object returning Activity output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_object_returning_activity_publish.cpp",
        "test-workflow-source-vm-object-returning-activity-publish",
        "Run source-backed VM object returning Activity publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_object_returning_activity_artifact.cpp",
        "test-workflow-source-vm-object-returning-activity-artifact",
        "Run source-backed VM object returning Activity artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_output_literal",
        "tests/workflow/test_workflow_source_vm_any_output_literal.cpp",
        "test-workflow-source-vm-any-output-literal",
        "Run source-backed VM any output literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_input_output",
        "tests/workflow/test_workflow_source_vm_any_input_output.cpp",
        "test-workflow-source-vm-any-input-output",
        "Run source-backed VM any input output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_helper_output",
        "tests/workflow/test_workflow_source_vm_any_helper_output.cpp",
        "test-workflow-source-vm-any-helper-output",
        "Run source-backed VM any helper output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_any_returning_activity_output.cpp",
        "test-workflow-source-vm-any-returning-activity-output",
        "Run source-backed VM any returning Activity output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_publish_literal",
        "tests/workflow/test_workflow_source_vm_any_publish_literal.cpp",
        "test-workflow-source-vm-any-publish-literal",
        "Run source-backed VM any publish literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_input_publish",
        "tests/workflow/test_workflow_source_vm_any_input_publish.cpp",
        "test-workflow-source-vm-any-input-publish",
        "Run source-backed VM any input publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_helper_publish",
        "tests/workflow/test_workflow_source_vm_any_helper_publish.cpp",
        "test-workflow-source-vm-any-helper-publish",
        "Run source-backed VM any helper publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_any_returning_activity_publish.cpp",
        "test-workflow-source-vm-any-returning-activity-publish",
        "Run source-backed VM any returning Activity publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_artifact_literal",
        "tests/workflow/test_workflow_source_vm_any_artifact_literal.cpp",
        "test-workflow-source-vm-any-artifact-literal",
        "Run source-backed VM any artifact literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_input_artifact",
        "tests/workflow/test_workflow_source_vm_any_input_artifact.cpp",
        "test-workflow-source-vm-any-input-artifact",
        "Run source-backed VM any input artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_helper_artifact",
        "tests/workflow/test_workflow_source_vm_any_helper_artifact.cpp",
        "test-workflow-source-vm-any-helper-artifact",
        "Run source-backed VM any helper artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_any_returning_activity_artifact.cpp",
        "test-workflow-source-vm-any-returning-activity-artifact",
        "Run source-backed VM any returning Activity artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_output_literal",
        "tests/workflow/test_workflow_source_vm_nullable_object_output_literal.cpp",
        "test-workflow-source-vm-nullable-object-output-literal",
        "Run source-backed VM nullable object output literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_output_literal",
        "tests/workflow/test_workflow_source_vm_object_output_literal.cpp",
        "test-workflow-source-vm-object-output-literal",
        "Run source-backed VM object output literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_input_output",
        "tests/workflow/test_workflow_source_vm_nullable_object_input_output.cpp",
        "test-workflow-source-vm-nullable-object-input-output",
        "Run source-backed VM nullable object input output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_input_output",
        "tests/workflow/test_workflow_source_vm_object_input_output.cpp",
        "test-workflow-source-vm-object-input-output",
        "Run source-backed VM object input output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_helper_output",
        "tests/workflow/test_workflow_source_vm_nullable_object_helper_output.cpp",
        "test-workflow-source-vm-nullable-object-helper-output",
        "Run source-backed VM nullable object helper output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_nullable_object_returning_activity_output.cpp",
        "test-workflow-source-vm-nullable-object-returning-activity-output",
        "Run source-backed VM nullable object returning Activity output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_publish_literal",
        "tests/workflow/test_workflow_source_vm_nullable_object_publish_literal.cpp",
        "test-workflow-source-vm-nullable-object-publish-literal",
        "Run source-backed VM nullable object publish literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_publish_literal",
        "tests/workflow/test_workflow_source_vm_object_publish_literal.cpp",
        "test-workflow-source-vm-object-publish-literal",
        "Run source-backed VM object publish literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_input_publish",
        "tests/workflow/test_workflow_source_vm_nullable_object_input_publish.cpp",
        "test-workflow-source-vm-nullable-object-input-publish",
        "Run source-backed VM nullable object input publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_input_publish",
        "tests/workflow/test_workflow_source_vm_object_input_publish.cpp",
        "test-workflow-source-vm-object-input-publish",
        "Run source-backed VM object input publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_helper_publish",
        "tests/workflow/test_workflow_source_vm_nullable_object_helper_publish.cpp",
        "test-workflow-source-vm-nullable-object-helper-publish",
        "Run source-backed VM nullable object helper publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_nullable_object_returning_activity_publish.cpp",
        "test-workflow-source-vm-nullable-object-returning-activity-publish",
        "Run source-backed VM nullable object returning Activity publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_artifact_literal",
        "tests/workflow/test_workflow_source_vm_nullable_object_artifact_literal.cpp",
        "test-workflow-source-vm-nullable-object-artifact-literal",
        "Run source-backed VM nullable object artifact literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_artifact_literal",
        "tests/workflow/test_workflow_source_vm_object_artifact_literal.cpp",
        "test-workflow-source-vm-object-artifact-literal",
        "Run source-backed VM object artifact literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_input_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_object_input_artifact.cpp",
        "test-workflow-source-vm-nullable-object-input-artifact",
        "Run source-backed VM nullable object input artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_input_artifact",
        "tests/workflow/test_workflow_source_vm_object_input_artifact.cpp",
        "test-workflow-source-vm-object-input-artifact",
        "Run source-backed VM object input artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_helper_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_object_helper_artifact.cpp",
        "test-workflow-source-vm-nullable-object-helper-artifact",
        "Run source-backed VM nullable object helper artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_object_returning_activity_artifact.cpp",
        "test-workflow-source-vm-nullable-object-returning-activity-artifact",
        "Run source-backed VM nullable object returning Activity artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_publish_literal",
        "tests/workflow/test_workflow_source_vm_integer_publish_literal.cpp",
        "test-workflow-source-vm-integer-publish-literal",
        "Run source-backed VM integer publish literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_publish_binding",
        "tests/workflow/test_workflow_source_vm_integer_publish_binding.cpp",
        "test-workflow-source-vm-integer-publish-binding",
        "Run source-backed VM integer publish binding tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_publish_binding",
        "tests/workflow/test_workflow_source_vm_float_publish_binding.cpp",
        "test-workflow-source-vm-float-publish-binding",
        "Run source-backed VM float publish binding tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_helper_publish",
        "tests/workflow/test_workflow_source_vm_integer_helper_publish.cpp",
        "test-workflow-source-vm-integer-helper-publish",
        "Run source-backed VM integer helper publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_integer_returning_activity_publish.cpp",
        "test-workflow-source-vm-integer-returning-activity-publish",
        "Run source-backed VM integer returning Activity publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_integer_returning_activity_output.cpp",
        "test-workflow-source-vm-integer-returning-activity-output",
        "Run source-backed VM integer returning Activity output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_artifact_literal",
        "tests/workflow/test_workflow_source_vm_integer_artifact_literal.cpp",
        "test-workflow-source-vm-integer-artifact-literal",
        "Run source-backed VM integer artifact literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_artifact_binding",
        "tests/workflow/test_workflow_source_vm_integer_artifact_binding.cpp",
        "test-workflow-source-vm-integer-artifact-binding",
        "Run source-backed VM integer artifact binding tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_helper_artifact",
        "tests/workflow/test_workflow_source_vm_integer_helper_artifact.cpp",
        "test-workflow-source-vm-integer-helper-artifact",
        "Run source-backed VM integer helper artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_helper_output",
        "tests/workflow/test_workflow_source_vm_integer_helper_output.cpp",
        "test-workflow-source-vm-integer-helper-output",
        "Run source-backed VM integer helper output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_integer_returning_activity_artifact.cpp",
        "test-workflow-source-vm-integer-returning-activity-artifact",
        "Run source-backed VM integer returning Activity artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_artifact_literal",
        "tests/workflow/test_workflow_source_vm_float_artifact_literal.cpp",
        "test-workflow-source-vm-float-artifact-literal",
        "Run source-backed VM float artifact literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_publish_literal",
        "tests/workflow/test_workflow_source_vm_float_publish_literal.cpp",
        "test-workflow-source-vm-float-publish-literal",
        "Run source-backed VM float publish literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_artifact_binding",
        "tests/workflow/test_workflow_source_vm_float_artifact_binding.cpp",
        "test-workflow-source-vm-float-artifact-binding",
        "Run source-backed VM float artifact binding tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_helper_artifact",
        "tests/workflow/test_workflow_source_vm_float_helper_artifact.cpp",
        "test-workflow-source-vm-float-helper-artifact",
        "Run source-backed VM float helper artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_helper_output",
        "tests/workflow/test_workflow_source_vm_float_helper_output.cpp",
        "test-workflow-source-vm-float-helper-output",
        "Run source-backed VM float helper output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_helper_publish",
        "tests/workflow/test_workflow_source_vm_float_helper_publish.cpp",
        "test-workflow-source-vm-float-helper-publish",
        "Run source-backed VM float helper publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_float_returning_activity_artifact.cpp",
        "test-workflow-source-vm-float-returning-activity-artifact",
        "Run source-backed VM float returning Activity artifact tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_float_returning_activity_output.cpp",
        "test-workflow-source-vm-float-returning-activity-output",
        "Run source-backed VM float returning Activity output tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_float_returning_activity_publish.cpp",
        "test-workflow-source-vm-float-returning-activity-publish",
        "Run source-backed VM float returning Activity publish tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_artifact_literal",
        "tests/workflow/test_workflow_source_vm_boolean_artifact_literal.cpp",
        "test-workflow-source-vm-boolean-artifact-literal",
        "Run source-backed VM boolean artifact literal tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_artifact_binding",
        "tests/workflow/test_workflow_source_vm_boolean_artifact_binding.cpp",
        "test-workflow-source-vm-boolean-artifact-binding",
        "Run source-backed VM boolean artifact binding tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_object_helper_with_activity.cpp",
        "test-workflow-source-vm-object-helper-with-activity",
        "Run object helper with-Activity Workflow VM test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_object_helper_with_activity.cpp",
        "test-workflow-source-vm-nullable-object-helper-with-activity",
        "Run source-backed VM nullable object helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_any_array_helper_with_activity.cpp",
        "test-workflow-source-vm-any-array-helper-with-activity",
        "Run source-backed VM [any] array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_array_helper_with_activity.cpp",
        "test-workflow-source-vm-nullable-array-helper-with-activity",
        "Run source-backed VM nullable array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_int_array_helper_with_activity.cpp",
        "test-workflow-source-vm-int-array-helper-with-activity",
        "Run source-backed VM [int] array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_float_array_helper_with_activity.cpp",
        "test-workflow-source-vm-float-array-helper-with-activity",
        "Run source-backed VM [float] array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_bool_array_helper_with_activity.cpp",
        "test-workflow-source-vm-bool-array-helper-with-activity",
        "Run source-backed VM [bool] array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_string_array_helper_with_activity.cpp",
        "test-workflow-source-vm-string-array-helper-with-activity",
        "Run source-backed VM [string] array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_object_array_helper_with_activity.cpp",
        "test-workflow-source-vm-object-array-helper-with-activity",
        "Run source-backed VM [object] array helper Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_integer_input_with_activity",
        "tests/workflow/test_workflow_source_vm_integer_input_with_activity.cpp",
        "test-workflow-source-vm-integer-input-with-activity",
        "Run source-backed VM integer input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_input_with_activity",
        "tests/workflow/test_workflow_source_vm_float_input_with_activity.cpp",
        "test-workflow-source-vm-float-input-with-activity",
        "Run source-backed VM float input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_input_with_activity",
        "tests/workflow/test_workflow_source_vm_boolean_input_with_activity.cpp",
        "test-workflow-source-vm-boolean-input-with-activity",
        "Run source-backed VM boolean input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_input_with_activity",
        "tests/workflow/test_workflow_source_vm_string_input_with_activity.cpp",
        "test-workflow-source-vm-string-input-with-activity",
        "Run source-backed VM string input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_input_with_activity",
        "tests/workflow/test_workflow_source_vm_null_input_with_activity.cpp",
        "test-workflow-source-vm-null-input-with-activity",
        "Run source-backed VM nullable input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_input_with_activity",
        "tests/workflow/test_workflow_source_vm_object_input_with_activity.cpp",
        "test-workflow-source-vm-object-input-with-activity",
        "Run source-backed VM object input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_input_with_activity",
        "tests/workflow/test_workflow_source_vm_any_input_with_activity.cpp",
        "test-workflow-source-vm-any-input-with-activity",
        "Run source-backed VM any input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_input_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_object_input_with_activity.cpp",
        "test-workflow-source-vm-nullable-object-input-with-activity",
        "Run source-backed VM nullable object input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_any_array_input_with_activity.cpp",
        "test-workflow-source-vm-any-array-input-with-activity",
        "Run source-backed VM any array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_array_input_with_activity.cpp",
        "test-workflow-source-vm-nullable-array-input-with-activity",
        "Run source-backed VM nullable array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_int_array_input_with_activity.cpp",
        "test-workflow-source-vm-int-array-input-with-activity",
        "Run source-backed VM int array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_float_array_input_with_activity.cpp",
        "test-workflow-source-vm-float-array-input-with-activity",
        "Run source-backed VM float array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_bool_array_input_with_activity.cpp",
        "test-workflow-source-vm-bool-array-input-with-activity",
        "Run source-backed VM bool array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_string_array_input_with_activity.cpp",
        "test-workflow-source-vm-string-array-input-with-activity",
        "Run source-backed VM string array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_object_array_input_with_activity.cpp",
        "test-workflow-source-vm-object-array-input-with-activity",
        "Run source-backed VM object array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_input_with_activity",
        "tests/workflow/test_workflow_source_vm_nested_int_array_input_with_activity.cpp",
        "test-workflow-source-vm-nested-int-array-input-with-activity",
        "Run source-backed VM nested int array input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_input_with_activity",
        "tests/workflow/test_workflow_source_vm_named_schema_input_with_activity.cpp",
        "test-workflow-source-vm-named-schema-input-with-activity",
        "Run source-backed VM named schema input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_input_output",
        "tests/workflow/test_workflow_source_vm_named_schema_input_output.cpp",
        "test-workflow-source-vm-named-schema-input-output",
        "Run source-backed VM named schema input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_input_publish",
        "tests/workflow/test_workflow_source_vm_named_schema_input_publish.cpp",
        "test-workflow-source-vm-named-schema-input-publish",
        "Run source-backed VM named schema input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_input_artifact",
        "tests/workflow/test_workflow_source_vm_named_schema_input_artifact.cpp",
        "test-workflow-source-vm-named-schema-input-artifact",
        "Run source-backed VM named schema input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_input_with_activity",
        "tests/workflow/test_workflow_source_vm_imported_schema_input_with_activity.cpp",
        "test-workflow-source-vm-imported-schema-input-with-activity",
        "Run source-backed VM imported schema input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_input_output",
        "tests/workflow/test_workflow_source_vm_imported_schema_input_output.cpp",
        "test-workflow-source-vm-imported-schema-input-output",
        "Run source-backed VM imported schema input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_input_publish",
        "tests/workflow/test_workflow_source_vm_imported_schema_input_publish.cpp",
        "test-workflow-source-vm-imported-schema-input-publish",
        "Run source-backed VM imported schema input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_input_artifact",
        "tests/workflow/test_workflow_source_vm_imported_schema_input_artifact.cpp",
        "test-workflow-source-vm-imported-schema-input-artifact",
        "Run source-backed VM imported schema input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_output",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_output.cpp",
        "test-workflow-source-vm-imported-generic-input-output",
        "Run source-backed VM imported generic input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_publish",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_publish.cpp",
        "test-workflow-source-vm-imported-generic-input-publish",
        "Run source-backed VM imported generic input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_artifact",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_artifact.cpp",
        "test-workflow-source-vm-imported-generic-input-artifact",
        "Run source-backed VM imported generic input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_alias_input_output",
        "tests/workflow/test_workflow_source_vm_imported_generic_alias_input_output.cpp",
        "test-workflow-source-vm-imported-generic-alias-input-output",
        "Run source-backed VM imported generic alias input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_alias_input_publish",
        "tests/workflow/test_workflow_source_vm_imported_generic_alias_input_publish.cpp",
        "test-workflow-source-vm-imported-generic-alias-input-publish",
        "Run source-backed VM imported generic alias input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_alias_input_artifact",
        "tests/workflow/test_workflow_source_vm_imported_generic_alias_input_artifact.cpp",
        "test-workflow-source-vm-imported-generic-alias-input-artifact",
        "Run source-backed VM imported generic alias input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_float_static_literal_with_activity.cpp",
        "test-workflow-source-vm-float-static-literal-with-activity",
        "Run source-backed VM float static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_boolean_static_literal_with_activity.cpp",
        "test-workflow-source-vm-boolean-static-literal-with-activity",
        "Run source-backed VM boolean static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_string_static_literal_with_activity.cpp",
        "test-workflow-source-vm-string-static-literal-with-activity",
        "Run source-backed VM string static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_null_static_literal_with_activity.cpp",
        "test-workflow-source-vm-null-static-literal-with-activity",
        "Run source-backed VM null static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_static_literal_with_activity.cpp",
        "test-workflow-source-vm-nullable-scalar-static-literal-with-activity",
        "Run source-backed VM nullable scalar static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_object_static_literal_with_activity.cpp",
        "test-workflow-source-vm-nullable-object-static-literal-with-activity",
        "Run source-backed VM nullable object static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_any_array_static_literal_with_activity.cpp",
        "test-workflow-source-vm-any-array-static-literal-with-activity",
        "Run source-backed VM [any] array static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_nullable_array_static_literal_with_activity.cpp",
        "test-workflow-source-vm-nullable-array-static-literal-with-activity",
        "Run source-backed VM nullable array static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_fixed_array_static_literal_with_activity",
        "tests/workflow/test_workflow_source_vm_fixed_array_static_literal_with_activity.cpp",
        "test-workflow-source-vm-fixed-array-static-literal-with-activity",
        "Run source-backed VM fixed array static literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_generic_activity",
        "tests/workflow/test_workflow_source_vm_recursive_generic_activity.cpp",
        "test-workflow-source-vm-recursive-generic-activity",
        "Run source-backed VM recursive Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_result_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_result_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-result-activity-argument",
        "Run source-backed VM dynamic result Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_result_expression",
        "tests/workflow/test_workflow_source_vm_dynamic_result_expression.cpp",
        "test-workflow-source-vm-dynamic-result-expression",
        "Run source-backed VM dynamic result expression tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_result_multi_index_expression",
        "tests/workflow/test_workflow_source_vm_dynamic_result_multi_index_expression.cpp",
        "test-workflow-source-vm-dynamic-result-multi-index-expression",
        "Run source-backed VM multi-index dynamic result expression tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_result_key_indexes_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_result_key_indexes_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-result-key-indexes-activity-argument",
        "Run source-backed VM key-index-index Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_result_key_indexes_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_result_key_indexes.cpp",
        "test-workflow-source-vm-dynamic-result-key-indexes-sinks",
        "Run source-backed VM key-index-index result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_nullable_generic_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_nullable_generic_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-nullable-generic-activity-argument",
        "Run source-backed VM nullable generic Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_recursive_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_recursive_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-recursive-activity-argument",
        "Run source-backed VM recursive Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_recursive_nullable_generic_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_recursive_nullable_generic_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-recursive-nullable-generic-activity-argument",
        "Run source-backed VM dynamic recursive nullable generic Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_returning_activity",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_returning_activity.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-returning-activity",
        "Run source-backed VM recursive nullable generic returning Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_key_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_key_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-key-activity-argument",
        "Run source-backed VM dynamic generic schema key Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_key_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_key_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-key-result-sinks",
        "Run source-backed VM dynamic generic schema key result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_index_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_index_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-index-result-sinks",
        "Run source-backed VM dynamic generic schema index result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_index_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_index_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-index-activity-argument",
        "Run source-backed VM dynamic generic schema index Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_key_suffix_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_key_suffix_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-key-suffix-activity-argument",
        "Run source-backed VM dynamic generic schema key suffix Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_index_suffix_activity_argument",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_index_suffix_activity_argument.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-index-suffix-activity-argument",
        "Run source-backed VM dynamic generic schema index suffix Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_index_suffix_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_index_suffix_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-index-suffix-result-sinks",
        "Run source-backed VM dynamic generic schema index suffix result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_index_key_suffix_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_index_key_suffix_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-index-key-suffix-result-sinks",
        "Run source-backed VM dynamic generic schema index key suffix result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_generic_schema_key_suffix_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_generic_schema_key_suffix_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-generic-schema-key-suffix-result-sinks",
        "Run source-backed VM dynamic generic schema key suffix result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_recursive_generic_schema_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_recursive_generic_schema_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-recursive-generic-schema-result-sinks",
        "Run source-backed VM dynamic recursive generic schema result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_schema_result_sinks",
        "tests/workflow/test_workflow_source_vm_recursive_schema_result_sinks.cpp",
        "test-workflow-source-vm-recursive-schema-result-sinks",
        "Run source-backed VM recursive schema result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_schema_dynamic_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_schema_dynamic_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-schema-dynamic-activity-argument",
        "Run source-backed VM imported generic schema dynamic Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_aggregate_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_aggregate_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-aggregate-activity-argument",
        "Run source-backed VM imported generic aggregate Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_aggregate_with_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_aggregate_with_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-aggregate-with-activity-argument",
        "Run source-backed VM imported generic aggregate with-Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_static_struct_with_activity_argument",
        "tests/workflow/test_workflow_source_vm_static_struct_with_activity_argument.cpp",
        "test-workflow-source-vm-static-struct-with-activity-argument",
        "Run source-backed VM typed struct with-Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_static_aggregate_activity_argument",
        "tests/workflow/test_workflow_source_vm_static_aggregate_activity_argument.cpp",
        "test-workflow-source-vm-static-aggregate-activity-argument",
        "Run source-backed VM static aggregate Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_tuple_aggregate_activity_argument",
        "tests/workflow/test_workflow_source_vm_tuple_aggregate_activity_argument.cpp",
        "test-workflow-source-vm-tuple-aggregate-activity-argument",
        "Run source-backed VM tuple aggregate Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_static_struct_with_activity_parallel",
        "tests/workflow/test_workflow_source_vm_static_struct_with_activity_parallel.cpp",
        "test-workflow-source-vm-static-struct-with-activity-parallel",
        "Run source-backed VM typed struct with-Activity parallel tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_static_struct_result_sinks",
        "tests/workflow/test_workflow_source_vm_static_struct_result_sinks.cpp",
        "test-workflow-source-vm-static-struct-result-sinks",
        "Run source-backed VM typed struct result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_static_output",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_static_output.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-static-output",
        "Run source-backed VM recursive nullable generic static output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_host_output",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_host_output.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-host-output",
        "Run source-backed VM recursive nullable generic host output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_evaluator_output",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_evaluator_output.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-evaluator-output",
        "Run source-backed VM recursive nullable generic evaluator output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_generic_evaluator_sinks",
        "tests/workflow/test_workflow_source_vm_nullable_generic_evaluator_sinks.cpp",
        "test-workflow-source-vm-nullable-generic-evaluator-sinks",
        "Run source-backed VM nullable generic evaluator sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_returning_activity_output.cpp",
        "test-workflow-source-vm-recursive-nullable-returning-activity-output",
        "Run source-backed VM recursive nullable returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_boolean_returning_activity_output.cpp",
        "test-workflow-source-vm-boolean-returning-activity-output",
        "Run source-backed VM boolean returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_boolean_returning_activity_publish.cpp",
        "test-workflow-source-vm-boolean-returning-activity-publish",
        "Run source-backed VM boolean returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_string_returning_activity_output.cpp",
        "test-workflow-source-vm-string-returning-activity-output",
        "Run source-backed VM string returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_string_returning_activity_publish.cpp",
        "test-workflow-source-vm-string-returning-activity-publish",
        "Run source-backed VM string returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_publish_literal",
        "tests/workflow/test_workflow_source_vm_string_publish_literal.cpp",
        "test-workflow-source-vm-string-publish-literal",
        "Run source-backed VM string publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_publish_binding",
        "tests/workflow/test_workflow_source_vm_string_publish_binding.cpp",
        "test-workflow-source-vm-string-publish-binding",
        "Run source-backed VM string publish binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_pure_evaluator_publish",
        "tests/workflow/test_workflow_source_vm_string_pure_evaluator_publish.cpp",
        "test-workflow-source-vm-string-pure-evaluator-publish",
        "Run source-backed VM string pure evaluator publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_artifact_literal",
        "tests/workflow/test_workflow_source_vm_string_artifact_literal.cpp",
        "test-workflow-source-vm-string-artifact-literal",
        "Run source-backed VM string artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_artifact_binding",
        "tests/workflow/test_workflow_source_vm_string_artifact_binding.cpp",
        "test-workflow-source-vm-string-artifact-binding",
        "Run source-backed VM string artifact binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_helper_artifact",
        "tests/workflow/test_workflow_source_vm_string_helper_artifact.cpp",
        "test-workflow-source-vm-string-helper-artifact",
        "Run source-backed VM string helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_string_returning_activity_artifact.cpp",
        "test-workflow-source-vm-string-returning-activity-artifact",
        "Run source-backed VM string returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_output_literal",
        "tests/workflow/test_workflow_source_vm_string_output_literal.cpp",
        "test-workflow-source-vm-string-output-literal",
        "Run source-backed VM string output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_output_binding",
        "tests/workflow/test_workflow_source_vm_string_output_binding.cpp",
        "test-workflow-source-vm-string-output-binding",
        "Run source-backed VM string output binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_output_literal",
        "tests/workflow/test_workflow_source_vm_null_output_literal.cpp",
        "test-workflow-source-vm-null-output-literal",
        "Run source-backed VM null output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_output_binding",
        "tests/workflow/test_workflow_source_vm_null_output_binding.cpp",
        "test-workflow-source-vm-null-output-binding",
        "Run source-backed VM null output binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_publish_binding",
        "tests/workflow/test_workflow_source_vm_null_publish_binding.cpp",
        "test-workflow-source-vm-null-publish-binding",
        "Run source-backed VM null publish binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_publish_helper",
        "tests/workflow/test_workflow_source_vm_null_publish_helper.cpp",
        "test-workflow-source-vm-null-publish-helper",
        "Run source-backed VM null publish helper tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_output_helper",
        "tests/workflow/test_workflow_source_vm_null_output_helper.cpp",
        "test-workflow-source-vm-null-output-helper",
        "Run source-backed VM null output helper tests",
        .{ .include_tests = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_null_returning_activity_output.cpp",
        "test-workflow-source-vm-null-returning-activity-output",
        "Run source-backed VM null returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_null_returning_activity_publish.cpp",
        "test-workflow-source-vm-null-returning-activity-publish",
        "Run source-backed VM null returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_publish_literal",
        "tests/workflow/test_workflow_source_vm_null_publish_literal.cpp",
        "test-workflow-source-vm-null-publish-literal",
        "Run source-backed VM null publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_artifact_literal",
        "tests/workflow/test_workflow_source_vm_null_artifact_literal.cpp",
        "test-workflow-source-vm-null-artifact-literal",
        "Run source-backed VM null artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_artifact_binding",
        "tests/workflow/test_workflow_source_vm_null_artifact_binding.cpp",
        "test-workflow-source-vm-null-artifact-binding",
        "Run source-backed VM null artifact binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_artifact_helper",
        "tests/workflow/test_workflow_source_vm_null_artifact_helper.cpp",
        "test-workflow-source-vm-null-artifact-helper",
        "Run source-backed VM null artifact helper tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_null_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_null_returning_activity_artifact.cpp",
        "test-workflow-source-vm-null-returning-activity-artifact",
        "Run source-backed VM null returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_output_literal",
        "tests/workflow/test_workflow_source_vm_any_array_output_literal.cpp",
        "test-workflow-source-vm-any-array-output-literal",
        "Run source-backed VM [any] array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_output_literal",
        "tests/workflow/test_workflow_source_vm_nullable_array_output_literal.cpp",
        "test-workflow-source-vm-nullable-array-output-literal",
        "Run source-backed VM nullable-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_input_output",
        "tests/workflow/test_workflow_source_vm_any_array_input_output.cpp",
        "test-workflow-source-vm-any-array-input-output",
        "Run source-backed VM [any] array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_input_output",
        "tests/workflow/test_workflow_source_vm_nullable_array_input_output.cpp",
        "test-workflow-source-vm-nullable-array-input-output",
        "Run source-backed VM nullable-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_helper_output",
        "tests/workflow/test_workflow_source_vm_nullable_array_helper_output.cpp",
        "test-workflow-source-vm-nullable-array-helper-output",
        "Run source-backed VM nullable-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_nullable_array_returning_activity_output.cpp",
        "test-workflow-source-vm-nullable-array-returning-activity-output",
        "Run source-backed VM nullable-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_nullable_array_publish_literal.cpp",
        "test-workflow-source-vm-nullable-array-publish-literal",
        "Run source-backed VM nullable-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_input_publish",
        "tests/workflow/test_workflow_source_vm_nullable_array_input_publish.cpp",
        "test-workflow-source-vm-nullable-array-input-publish",
        "Run source-backed VM nullable-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_nullable_array_helper_publish.cpp",
        "test-workflow-source-vm-nullable-array-helper-publish",
        "Run source-backed VM nullable-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_nullable_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-nullable-array-returning-activity-publish",
        "Run source-backed VM nullable-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_nullable_array_artifact_literal.cpp",
        "test-workflow-source-vm-nullable-array-artifact-literal",
        "Run source-backed VM nullable-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_array_input_artifact.cpp",
        "test-workflow-source-vm-nullable-array-input-artifact",
        "Run source-backed VM nullable-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_array_helper_artifact.cpp",
        "test-workflow-source-vm-nullable-array-helper-artifact",
        "Run source-backed VM nullable-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_nullable_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-nullable-array-returning-activity-artifact",
        "Run source-backed VM nullable-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_output_literal",
        "tests/workflow/test_workflow_source_vm_int_array_output_literal.cpp",
        "test-workflow-source-vm-int-array-output-literal",
        "Run source-backed VM int-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_helper_output",
        "tests/workflow/test_workflow_source_vm_any_array_helper_output.cpp",
        "test-workflow-source-vm-any-array-helper-output",
        "Run source-backed VM [any] array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_any_array_returning_activity_output.cpp",
        "test-workflow-source-vm-any-array-returning-activity-output",
        "Run source-backed VM [any] array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_any_array_publish_literal.cpp",
        "test-workflow-source-vm-any-array-publish-literal",
        "Run source-backed VM [any] array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_input_publish",
        "tests/workflow/test_workflow_source_vm_any_array_input_publish.cpp",
        "test-workflow-source-vm-any-array-input-publish",
        "Run source-backed VM [any] array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_any_array_helper_publish.cpp",
        "test-workflow-source-vm-any-array-helper-publish",
        "Run source-backed VM [any] array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_any_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-any-array-returning-activity-publish",
        "Run source-backed VM [any] array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_any_array_artifact_literal.cpp",
        "test-workflow-source-vm-any-array-artifact-literal",
        "Run source-backed VM [any] array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_any_array_input_artifact.cpp",
        "test-workflow-source-vm-any-array-input-artifact",
        "Run source-backed VM [any] array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_any_array_helper_artifact.cpp",
        "test-workflow-source-vm-any-array-helper-artifact",
        "Run source-backed VM [any] array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_any_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_any_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-any-array-returning-activity-artifact",
        "Run source-backed VM [any] array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_output_binding",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_output_binding.cpp",
        "test-workflow-source-vm-nullable-scalar-output-binding",
        "Run source-backed VM nullable scalar output binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_scalar_publish_binding",
        "tests/workflow/test_workflow_source_vm_nullable_scalar_publish_binding.cpp",
        "test-workflow-source-vm-nullable-scalar-publish-binding",
        "Run source-backed VM nullable scalar publish binding tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_boolean_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_boolean_returning_activity_artifact.cpp",
        "test-workflow-source-vm-boolean-returning-activity-artifact",
        "Run source-backed VM boolean returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_static_publish",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_static_publish.cpp",
        "test-workflow-source-vm-recursive-nullable-static-publish",
        "Run source-backed VM recursive nullable static publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_host_publish",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_host_publish.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-host-publish",
        "Run source-backed VM recursive nullable generic host publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_returning_activity_publish.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-returning-activity-publish",
        "Run source-backed VM recursive nullable generic returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_static_artifact",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_static_artifact.cpp",
        "test-workflow-source-vm-recursive-nullable-static-artifact",
        "Run source-backed VM recursive nullable static artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_host_artifact",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_host_artifact.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-host-artifact",
        "Run source-backed VM recursive nullable generic host artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_evaluator_artifact",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_evaluator_artifact.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-evaluator-artifact",
        "Run source-backed VM recursive nullable generic evaluator artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_returning_activity_artifact.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-returning-activity-artifact",
        "Run source-backed VM recursive nullable generic returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-input-activity-argument",
        "Run source-backed VM imported generic input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_input_with_activity",
        "tests/workflow/test_workflow_source_vm_generic_schema_input_with_activity.cpp",
        "test-workflow-source-vm-generic-schema-input-with-activity",
        "Run source-backed VM generic schema input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_data_sink",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_data_sink.cpp",
        "test-workflow-source-vm-imported-generic-input-data-sink",
        "Run source-backed VM imported generic input data sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_generic_input_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_nullable_generic_input_activity_argument.cpp",
        "test-workflow-source-vm-imported-nullable-generic-input-activity-argument",
        "Run source-backed VM imported nullable generic input Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_input_activity_argument",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_input_activity_argument.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-input-activity-argument",
        "Run source-backed VM recursive nullable generic input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_generic_input_data_sink",
        "tests/workflow/test_workflow_source_vm_imported_nullable_generic_input_data_sink.cpp",
        "test-workflow-source-vm-imported-nullable-generic-input-data-sink",
        "Run source-backed VM imported nullable generic input data sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_member_data_sink",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_member_data_sink.cpp",
        "test-workflow-source-vm-imported-generic-input-member-data-sink",
        "Run source-backed VM imported generic input member data sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_index_suffix_data_sink",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_index_suffix_data_sink.cpp",
        "test-workflow-source-vm-imported-generic-input-index-suffix-data-sink",
        "Run source-backed VM imported generic input index suffix data sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_member_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_member_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-input-member-activity-argument",
        "Run source-backed VM imported generic input member Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_generic_input_member_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_nullable_generic_input_member_activity_argument.cpp",
        "test-workflow-source-vm-imported-nullable-generic-input-member-activity-argument",
        "Run source-backed VM imported nullable generic input member Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_generic_input_member_data_sink",
        "tests/workflow/test_workflow_source_vm_imported_nullable_generic_input_member_data_sink.cpp",
        "test-workflow-source-vm-imported-nullable-generic-input-member-data-sink",
        "Run source-backed VM imported nullable generic input member data sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_index_suffix_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_index_suffix_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-input-index-suffix-activity-argument",
        "Run source-backed VM imported generic input index suffix Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_index_aggregate_data_flow",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_index_aggregate_data_flow.cpp",
        "test-workflow-source-vm-imported-generic-input-index-aggregate-data-flow",
        "Run source-backed VM imported generic input index aggregate data-flow tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_key_aggregate_data_flow",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_key_aggregate_data_flow.cpp",
        "test-workflow-source-vm-imported-generic-input-key-aggregate-data-flow",
        "Run source-backed VM imported generic input key aggregate data-flow tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_input_key_suffix_data_flow",
        "tests/workflow/test_workflow_source_vm_imported_generic_input_key_suffix_data_flow.cpp",
        "test-workflow-source-vm-imported-generic-input-key-suffix-data-flow",
        "Run source-backed VM imported generic input key suffix data-flow tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_schema_dynamic_result_sinks",
        "tests/workflow/test_workflow_source_vm_imported_generic_schema_dynamic_result_sinks.cpp",
        "test-workflow-source-vm-imported-generic-schema-dynamic-result-sinks",
        "Run source-backed VM imported generic schema dynamic result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_schema_index_suffix_result_sinks",
        "tests/workflow/test_workflow_source_vm_imported_generic_schema_index_suffix_result_sinks.cpp",
        "test-workflow-source-vm-imported-generic-schema-index-suffix-result-sinks",
        "Run source-backed VM imported generic schema index suffix result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_schema_index_suffix_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_schema_index_suffix_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-schema-index-suffix-activity-argument",
        "Run source-backed VM imported generic schema index suffix Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_object_schema_key_suffix_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_generic_object_schema_key_suffix_activity_argument.cpp",
        "test-workflow-source-vm-imported-generic-object-schema-key-suffix-activity-argument",
        "Run source-backed VM imported generic object schema key suffix Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_object_schema_key_suffix_result_sinks",
        "tests/workflow/test_workflow_source_vm_imported_generic_object_schema_key_suffix_result_sinks.cpp",
        "test-workflow-source-vm-imported-generic-object-schema-key-suffix-result-sinks",
        "Run source-backed VM imported generic object schema key suffix result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_recursive_nullable_generic_activity_argument",
        "tests/workflow/test_workflow_source_vm_imported_recursive_nullable_generic_activity_argument.cpp",
        "test-workflow-source-vm-imported-recursive-nullable-generic-activity-argument",
        "Run source-backed VM imported recursive nullable generic Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_recursive_nullable_generic_input_with_activity",
        "tests/workflow/test_workflow_source_vm_recursive_nullable_generic_input_with_activity.cpp",
        "test-workflow-source-vm-recursive-nullable-generic-input-with-activity",
        "Run source-backed VM recursive nullable generic input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_recursive_nullable_generic_schema_result_sinks",
        "tests/workflow/test_workflow_source_vm_imported_recursive_nullable_generic_schema_result_sinks.cpp",
        "test-workflow-source-vm-imported-recursive-nullable-generic-schema-result-sinks",
        "Run source-backed VM imported recursive nullable generic result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_recursive_nullable_generic_schema_result_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_recursive_nullable_generic_schema_result_sinks.cpp",
        "test-workflow-source-vm-dynamic-recursive-nullable-generic-schema-result-sinks",
        "Run source-backed VM dynamic recursive nullable generic schema result sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_typed_array_activity",
        "tests/workflow/test_workflow_source_vm_typed_array_activity.cpp",
        "test-workflow-source-vm-typed-array-activity",
        "Run source-backed VM typed array Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_array_input",
        "tests/workflow/test_workflow_source_vm_nullable_array_input.cpp",
        "test-workflow-source-vm-nullable-array-input",
        "Run source-backed VM nullable array input tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_builtin_array_activity_matrix",
        "tests/workflow/test_workflow_source_vm_builtin_array_activity_matrix.cpp",
        "test-workflow-source-vm-builtin-array-activity-matrix",
        "Run source-backed VM builtin array Activity matrix tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_named_schema_literal_activity",
        "tests/workflow/test_workflow_source_vm_named_schema_literal_activity.cpp",
        "test-workflow-source-vm-named-schema-literal-activity",
        "Run source-backed VM named-schema literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_schema_literal_activity",
        "tests/workflow/test_workflow_source_vm_imported_schema_literal_activity.cpp",
        "test-workflow-source-vm-imported-schema-literal-activity",
        "Run source-backed VM imported schema literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_schema_literal_activity",
        "tests/workflow/test_workflow_source_vm_generic_schema_literal_activity.cpp",
        "test-workflow-source-vm-generic-schema-literal-activity",
        "Run source-backed VM generic-schema literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_literal_activity",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_literal_activity.cpp",
        "test-workflow-source-vm-generic-alias-schema-literal-activity",
        "Run source-backed VM generic-alias schema literal Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_alias_schema_literal_activity",
        "tests/workflow/test_workflow_source_vm_imported_generic_alias_schema_literal_activity.cpp",
        "test-workflow-source-vm-imported-generic-alias-schema-literal-activity",
        "Run source-backed VM imported generic-alias schema literal Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_generic_alias_schema_input_with_activity",
        "tests/workflow/test_workflow_source_vm_generic_alias_schema_input_with_activity.cpp",
        "test-workflow-source-vm-generic-alias-schema-input-with-activity",
        "Run source-backed VM generic alias schema input Activity argument tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_generic_alias_default_activity",
        "tests/workflow/test_workflow_source_vm_imported_generic_alias_default_activity.cpp",
        "test-workflow-source-vm-imported-generic-alias-default-activity",
        "Run source-backed VM imported generic alias default Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_object_index_key",
        "tests/workflow/test_workflow_source_vm_dynamic_object_index_key.cpp",
        "test-workflow-source-vm-dynamic-object-index-key",
        "Run the ten-index source-backed VM Workflow host test",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_object_index_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_object_index_sinks.cpp",
        "test-workflow-source-vm-dynamic-object-index-sinks",
        "Run source-backed VM dynamic object index sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_object_key_index_sinks",
        "tests/workflow/test_workflow_source_vm_dynamic_object_key_index_sinks.cpp",
        "test-workflow-source-vm-dynamic-object-key-index-sinks",
        "Run source-backed VM dynamic object key-index sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_object_key_suffix",
        "tests/workflow/test_workflow_source_vm_dynamic_object_key_suffix.cpp",
        "test-workflow-source-vm-dynamic-object-key-suffix",
        "Run source-backed VM dynamic object key suffix tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_object_key_sinks",
        "tests/workflow/test_workflow_source_vm_nullable_object_key_sinks.cpp",
        "test-workflow-source-vm-nullable-object-key-sinks",
        "Run source-backed VM nullable object key sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_dynamic_object_key",
        "tests/workflow/test_workflow_source_vm_dynamic_object_key.cpp",
        "test-workflow-source-vm-dynamic-object-key",
        "Run source-backed VM dynamic object key sink tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_input_output",
        "tests/workflow/test_workflow_source_vm_int_array_input_output.cpp",
        "test-workflow-source-vm-int-array-input-output",
        "Run source-backed VM int-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_helper_output",
        "tests/workflow/test_workflow_source_vm_int_array_helper_output.cpp",
        "test-workflow-source-vm-int-array-helper-output",
        "Run source-backed VM int-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_int_array_returning_activity_output.cpp",
        "test-workflow-source-vm-int-array-returning-activity-output",
        "Run source-backed VM int-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_int_array_publish_literal.cpp",
        "test-workflow-source-vm-int-array-publish-literal",
        "Run source-backed VM int-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_input_publish",
        "tests/workflow/test_workflow_source_vm_int_array_input_publish.cpp",
        "test-workflow-source-vm-int-array-input-publish",
        "Run source-backed VM int-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_int_array_helper_publish.cpp",
        "test-workflow-source-vm-int-array-helper-publish",
        "Run source-backed VM int-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_int_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-int-array-returning-activity-publish",
        "Run source-backed VM int-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_int_array_artifact_literal.cpp",
        "test-workflow-source-vm-int-array-artifact-literal",
        "Run source-backed VM int-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_int_array_input_artifact.cpp",
        "test-workflow-source-vm-int-array-input-artifact",
        "Run source-backed VM int-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_int_array_helper_artifact.cpp",
        "test-workflow-source-vm-int-array-helper-artifact",
        "Run source-backed VM int-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_int_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_int_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-int-array-returning-activity-artifact",
        "Run source-backed VM int-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_output_literal",
        "tests/workflow/test_workflow_source_vm_float_array_output_literal.cpp",
        "test-workflow-source-vm-float-array-output-literal",
        "Run source-backed VM float-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_input_output",
        "tests/workflow/test_workflow_source_vm_float_array_input_output.cpp",
        "test-workflow-source-vm-float-array-input-output",
        "Run source-backed VM float-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_helper_output",
        "tests/workflow/test_workflow_source_vm_float_array_helper_output.cpp",
        "test-workflow-source-vm-float-array-helper-output",
        "Run source-backed VM float-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_float_array_returning_activity_output.cpp",
        "test-workflow-source-vm-float-array-returning-activity-output",
        "Run source-backed VM float-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_float_array_publish_literal.cpp",
        "test-workflow-source-vm-float-array-publish-literal",
        "Run source-backed VM float-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_input_publish",
        "tests/workflow/test_workflow_source_vm_float_array_input_publish.cpp",
        "test-workflow-source-vm-float-array-input-publish",
        "Run source-backed VM float-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_float_array_helper_publish.cpp",
        "test-workflow-source-vm-float-array-helper-publish",
        "Run source-backed VM float-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_float_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-float-array-returning-activity-publish",
        "Run source-backed VM float-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_float_array_artifact_literal.cpp",
        "test-workflow-source-vm-float-array-artifact-literal",
        "Run source-backed VM float-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_float_array_input_artifact.cpp",
        "test-workflow-source-vm-float-array-input-artifact",
        "Run source-backed VM float-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_float_array_helper_artifact.cpp",
        "test-workflow-source-vm-float-array-helper-artifact",
        "Run source-backed VM float-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_float_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_float_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-float-array-returning-activity-artifact",
        "Run source-backed VM float-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_bool_array_artifact_literal.cpp",
        "test-workflow-source-vm-bool-array-artifact-literal",
        "Run source-backed VM bool-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_bool_array_input_artifact.cpp",
        "test-workflow-source-vm-bool-array-input-artifact",
        "Run source-backed VM bool-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_bool_array_helper_artifact.cpp",
        "test-workflow-source-vm-bool-array-helper-artifact",
        "Run source-backed VM bool-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_bool_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-bool-array-returning-activity-artifact",
        "Run source-backed VM bool-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_output_literal",
        "tests/workflow/test_workflow_source_vm_string_array_output_literal.cpp",
        "test-workflow-source-vm-string-array-output-literal",
        "Run source-backed VM string-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_output_literal",
        "tests/workflow/test_workflow_source_vm_object_array_output_literal.cpp",
        "test-workflow-source-vm-object-array-output-literal",
        "Run source-backed VM object-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_input_output",
        "tests/workflow/test_workflow_source_vm_object_array_input_output.cpp",
        "test-workflow-source-vm-object-array-input-output",
        "Run source-backed VM object-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_helper_output",
        "tests/workflow/test_workflow_source_vm_object_array_helper_output.cpp",
        "test-workflow-source-vm-object-array-helper-output",
        "Run source-backed VM object-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_object_array_returning_activity_output.cpp",
        "test-workflow-source-vm-object-array-returning-activity-output",
        "Run source-backed VM object-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_object_array_publish_literal.cpp",
        "test-workflow-source-vm-object-array-publish-literal",
        "Run source-backed VM object-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_input_publish",
        "tests/workflow/test_workflow_source_vm_object_array_input_publish.cpp",
        "test-workflow-source-vm-object-array-input-publish",
        "Run source-backed VM object-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_object_array_helper_publish.cpp",
        "test-workflow-source-vm-object-array-helper-publish",
        "Run source-backed VM object-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_object_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-object-array-returning-activity-publish",
        "Run source-backed VM object-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_object_array_artifact_literal.cpp",
        "test-workflow-source-vm-object-array-artifact-literal",
        "Run source-backed VM object-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_object_array_input_artifact.cpp",
        "test-workflow-source-vm-object-array-input-artifact",
        "Run source-backed VM object-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_object_array_helper_artifact.cpp",
        "test-workflow-source-vm-object-array-helper-artifact",
        "Run source-backed VM object-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_object_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-object-array-returning-activity-artifact",
        "Run source-backed VM object-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_output_literal",
        "tests/workflow/test_workflow_source_vm_nested_int_array_output_literal.cpp",
        "test-workflow-source-vm-nested-int-array-output-literal",
        "Run source-backed VM nested int-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_input_output",
        "tests/workflow/test_workflow_source_vm_nested_int_array_input_output.cpp",
        "test-workflow-source-vm-nested-int-array-input-output",
        "Run source-backed VM nested int-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_helper_output",
        "tests/workflow/test_workflow_source_vm_nested_int_array_helper_output.cpp",
        "test-workflow-source-vm-nested-int-array-helper-output",
        "Run source-backed VM nested int-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_nested_int_array_returning_activity_output.cpp",
        "test-workflow-source-vm-nested-int-array-returning-activity-output",
        "Run source-backed VM nested int-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_nested_int_array_publish_literal.cpp",
        "test-workflow-source-vm-nested-int-array-publish-literal",
        "Run source-backed VM nested int-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_input_publish",
        "tests/workflow/test_workflow_source_vm_nested_int_array_input_publish.cpp",
        "test-workflow-source-vm-nested-int-array-input-publish",
        "Run source-backed VM nested int-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_nested_int_array_helper_publish.cpp",
        "test-workflow-source-vm-nested-int-array-helper-publish",
        "Run source-backed VM nested int-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_nested_int_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-nested-int-array-returning-activity-publish",
        "Run source-backed VM nested int-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_nested_int_array_artifact_literal.cpp",
        "test-workflow-source-vm-nested-int-array-artifact-literal",
        "Run source-backed VM nested int-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_nested_int_array_input_artifact.cpp",
        "test-workflow-source-vm-nested-int-array-input-artifact",
        "Run source-backed VM nested int-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_nested_int_array_helper_artifact.cpp",
        "test-workflow-source-vm-nested-int-array-helper-artifact",
        "Run source-backed VM nested int-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_nested_int_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-nested-int-array-returning-activity-artifact",
        "Run source-backed VM nested int-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_input_output",
        "tests/workflow/test_workflow_source_vm_string_array_input_output.cpp",
        "test-workflow-source-vm-string-array-input-output",
        "Run source-backed VM string-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_helper_output",
        "tests/workflow/test_workflow_source_vm_string_array_helper_output.cpp",
        "test-workflow-source-vm-string-array-helper-output",
        "Run source-backed VM string-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_string_array_publish_literal.cpp",
        "test-workflow-source-vm-string-array-publish-literal",
        "Run source-backed VM string-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_input_publish",
        "tests/workflow/test_workflow_source_vm_string_array_input_publish.cpp",
        "test-workflow-source-vm-string-array-input-publish",
        "Run source-backed VM string-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_string_array_helper_publish.cpp",
        "test-workflow-source-vm-string-array-helper-publish",
        "Run source-backed VM string-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_artifact_literal",
        "tests/workflow/test_workflow_source_vm_string_array_artifact_literal.cpp",
        "test-workflow-source-vm-string-array-artifact-literal",
        "Run source-backed VM string-array artifact literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_input_artifact",
        "tests/workflow/test_workflow_source_vm_string_array_input_artifact.cpp",
        "test-workflow-source-vm-string-array-input-artifact",
        "Run source-backed VM string-array input artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_helper_artifact",
        "tests/workflow/test_workflow_source_vm_string_array_helper_artifact.cpp",
        "test-workflow-source-vm-string-array-helper-artifact",
        "Run source-backed VM string-array helper artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_returning_activity_artifact",
        "tests/workflow/test_workflow_source_vm_string_array_returning_activity_artifact.cpp",
        "test-workflow-source-vm-string-array-returning-activity-artifact",
        "Run source-backed VM string-array returning Activity artifact tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_string_array_returning_activity_output.cpp",
        "test-workflow-source-vm-string-array-returning-activity-output",
        "Run source-backed VM string-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_string_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_string_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-string-array-returning-activity-publish",
        "Run source-backed VM string-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nested_int_array_helper_with_activity",
        "tests/workflow/test_workflow_source_vm_nested_int_array_helper_with_activity.cpp",
        "test-workflow-source-vm-nested-int-array-helper-with-activity",
        "Run source-backed VM nested-int-array helper with Activity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_output_literal",
        "tests/workflow/test_workflow_source_vm_bool_array_output_literal.cpp",
        "test-workflow-source-vm-bool-array-output-literal",
        "Run source-backed VM bool-array output literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_input_output",
        "tests/workflow/test_workflow_source_vm_bool_array_input_output.cpp",
        "test-workflow-source-vm-bool-array-input-output",
        "Run source-backed VM bool-array input output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_helper_output",
        "tests/workflow/test_workflow_source_vm_bool_array_helper_output.cpp",
        "test-workflow-source-vm-bool-array-helper-output",
        "Run source-backed VM bool-array helper output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_returning_activity_output",
        "tests/workflow/test_workflow_source_vm_bool_array_returning_activity_output.cpp",
        "test-workflow-source-vm-bool-array-returning-activity-output",
        "Run source-backed VM bool-array returning Activity output tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_publish_literal",
        "tests/workflow/test_workflow_source_vm_bool_array_publish_literal.cpp",
        "test-workflow-source-vm-bool-array-publish-literal",
        "Run source-backed VM bool-array publish literal tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_input_publish",
        "tests/workflow/test_workflow_source_vm_bool_array_input_publish.cpp",
        "test-workflow-source-vm-bool-array-input-publish",
        "Run source-backed VM bool-array input publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_helper_publish",
        "tests/workflow/test_workflow_source_vm_bool_array_helper_publish.cpp",
        "test-workflow-source-vm-bool-array-helper-publish",
        "Run source-backed VM bool-array helper publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_bool_array_returning_activity_publish",
        "tests/workflow/test_workflow_source_vm_bool_array_returning_activity_publish.cpp",
        "test-workflow-source-vm-bool-array-returning-activity-publish",
        "Run source-backed VM bool-array returning Activity publish tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_fanout",
        "tests/workflow/test_workflow_source_vm_fanout.cpp",
        "test-workflow-source-vm-fanout",
        "Run source-backed VM fan-out Workflow host execution tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_object_fanout",
        "tests/workflow/test_workflow_source_vm_object_fanout.cpp",
        "test-workflow-source-vm-object-fanout",
        "Run source-backed VM object fan-out Workflow host execution tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_fanout_durable",
        "tests/workflow/test_workflow_source_vm_fanout_durable.cpp",
        "test-workflow-source-vm-fanout-durable",
        "Run source-backed VM durable fan-out save/restore tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_reduce_dynamic_projection",
        "tests/workflow/test_workflow_source_vm_reduce_dynamic_projection.cpp",
        "test-workflow-source-vm-reduce-dynamic-projection",
        "Run source-backed VM reduce-result dynamic projection tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_dynamic_projection",
        "tests/workflow/test_workflow_source_vm_map_dynamic_projection.cpp",
        "test-workflow-source-vm-map-dynamic-projection",
        "Run source-backed VM map-result dynamic projection tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_mixed_dynamic_projection",
        "tests/workflow/test_workflow_source_vm_map_mixed_dynamic_projection.cpp",
        "test-workflow-source-vm-map-mixed-dynamic-projection",
        "Run source-backed VM map-result mixed dynamic projection tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_with_activity_arguments",
        "tests/workflow/test_workflow_source_vm_map_with_activity_arguments.cpp",
        "test-workflow-source-vm-map-with-activity-arguments",
        "Run source-backed VM map-result with Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_projection_activity_arguments",
        "tests/workflow/test_workflow_source_vm_map_projection_activity_arguments.cpp",
        "test-workflow-source-vm-map-projection-activity-arguments",
        "Run source-backed VM map-result projection Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_reduce_projection_activity_arguments",
        "tests/workflow/test_workflow_source_vm_reduce_projection_activity_arguments.cpp",
        "test-workflow-source-vm-reduce-projection-activity-arguments",
        "Run source-backed VM reduce-result projection Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_reduce_projection_activity_arguments",
        "tests/workflow/test_workflow_source_vm_imported_reduce_projection_activity_arguments.cpp",
        "test-workflow-source-vm-imported-reduce-projection-activity-arguments",
        "Run source-backed VM imported reduce-result projection Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_object_alias_reduce_projection_activity_arguments",
        "tests/workflow/test_workflow_source_vm_imported_object_alias_reduce_projection_activity_arguments.cpp",
        "test-workflow-source-vm-imported-object-alias-reduce-projection-activity-arguments",
        "Run source-backed VM imported object/alias reduce projection Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_reduce_result_activity_arguments",
        "tests/workflow/test_workflow_source_vm_nullable_reduce_result_activity_arguments.cpp",
        "test-workflow-source-vm-nullable-reduce-result-activity-arguments",
        "Run source-backed VM nullable reduce-result Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_reduce_result_activity_arguments",
        "tests/workflow/test_workflow_source_vm_imported_nullable_reduce_result_activity_arguments.cpp",
        "test-workflow-source-vm-imported-nullable-reduce-result-activity-arguments",
        "Run source-backed VM imported nullable reduce-result Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_reduce_result_sinks",
        "tests/workflow/test_workflow_source_vm_nullable_reduce_result_sinks.cpp",
        "test-workflow-source-vm-nullable-reduce-result-sinks",
        "Run source-backed VM nullable reduce-result sink tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_reduce_result_sinks",
        "tests/workflow/test_workflow_source_vm_imported_nullable_reduce_result_sinks.cpp",
        "test-workflow-source-vm-imported-nullable-reduce-result-sinks",
        "Run source-backed VM imported nullable reduce-result sink tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_nullable_reduce_result_artifacts",
        "tests/workflow/test_workflow_source_vm_nullable_reduce_result_artifacts.cpp",
        "test-workflow-source-vm-nullable-reduce-result-artifacts",
        "Run source-backed VM nullable reduce-result artifact tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_imported_nullable_reduce_result_artifacts",
        "tests/workflow/test_workflow_source_vm_imported_nullable_reduce_result_artifacts.cpp",
        "test-workflow-source-vm-imported-nullable-reduce-result-artifacts",
        "Run source-backed VM imported nullable reduce-result artifact tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_aggregate_result_imported_nullable_activity_arguments",
        "tests/workflow/test_workflow_source_vm_map_aggregate_result_imported_nullable_activity_arguments.cpp",
        "test-workflow-source-vm-map-aggregate-result-imported-nullable-activity-arguments",
        "Run source-backed VM imported nullable MAP aggregate Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_aggregate_result_nullable_activity_arguments",
        "tests/workflow/test_workflow_source_vm_map_aggregate_result_nullable_activity_arguments.cpp",
        "test-workflow-source-vm-map-aggregate-result-nullable-activity-arguments",
        "Run source-backed VM nullable MAP aggregate Activity argument tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_compensation",
        "tests/workflow/test_workflow_source_vm_map_compensation.cpp",
        "test-workflow-source-vm-map-compensation",
        "Run source-backed VM map item compensation tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_source_vm_map_compensation_snapshot",
        "tests/workflow/test_workflow_source_vm_map_compensation_snapshot.cpp",
        "test-workflow-source-vm-map-compensation-snapshot",
        "Run source-backed VM MAP item compensation snapshot tests",
        .{ .flags = &.{"-std=c++20"} },
    );
    addSourceBackedTest(
        context,
        "test_workflow_native_adapter",
        "tests/workflow/test_workflow_native_adapter.cpp",
        "test-workflow-native-adapter",
        "Run Workflow native runtime ABI adapter tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_dynamic_selector_runtime_contract",
        "tests/workflow/test_workflow_dynamic_selector_runtime_contract.cpp",
        "test-workflow-dynamic-selector-runtime-contract",
        "Verify descriptor-only dynamic selector runtime materialization",
        .{ .include_src = true },
    );
    addSourceBackedTest(
        context,
        "test_workflow_state_store",
        "tests/workflow/test_workflow_state_store.cpp",
        "test-workflow-state-store",
        "Run Workflow SQLite durable state-store tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_state_store_idempotency_crash",
        "tests/workflow/test_workflow_state_store_idempotency_crash.cpp",
        "test-workflow-state-store-idempotency-crash",
        "Run Workflow idempotency crash-recovery state-store tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_state_store_idempotency_result",
        "tests/workflow/test_workflow_state_store_idempotency_result.cpp",
        "test-workflow-state-store-idempotency-result",
        "Run Workflow idempotency replay-result storage tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_runtime_snapshot",
        "tests/workflow/test_workflow_runtime_snapshot.cpp",
        "test-workflow-runtime-snapshot",
        "Run Workflow root suspension snapshot and restore tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_join_any_runtime",
        "tests/workflow/test_workflow_join_any_runtime.cpp",
        "test-workflow-join-any-runtime",
        "Run focused JOIN any first-terminal runtime tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_durable_cancel",
        "tests/workflow/test_workflow_durable_cancel.cpp",
        "test-workflow-durable-cancel",
        "Run Workflow durable cancellation snapshot cleanup tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_durable_timer_identity",
        "tests/workflow/test_workflow_durable_timer_identity.cpp",
        "test-workflow-durable-timer-identity",
        "Run Workflow durable timer resume-source identity tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_durable_cancel_after_timer_claim",
        "tests/workflow/test_workflow_durable_cancel_after_timer_claim.cpp",
        "test-workflow-durable-cancel-after-timer-claim",
        "Run Workflow durable suspension cancellation cleanup tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_once_external_recovery",
        "tests/workflow/test_workflow_once_external_recovery.cpp",
        "test-workflow-once-external-recovery",
        "Run Workflow once external-effect recovery policy tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_parallel_compensation_snapshot",
        "tests/workflow/test_workflow_parallel_compensation_snapshot.cpp",
        "test-workflow-parallel-compensation-snapshot",
        "Run Workflow parallel compensation snapshot tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_retry_parallel_compensation_snapshot",
        "tests/workflow/test_workflow_retry_parallel_compensation_snapshot.cpp",
        "test-workflow-retry-parallel-compensation-snapshot",
        "Run Workflow retry and parallel compensation snapshot tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_retry_result_replay",
        "tests/workflow/test_workflow_retry_result_replay.cpp",
        "test-workflow-retry-result-replay",
        "Run Workflow retry operation-result replay tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_retry_exponential_jitter",
        "tests/workflow/test_workflow_retry_exponential_jitter.cpp",
        "test-workflow-retry-exponential-jitter",
        "Run Workflow deterministic exponential-jitter retry tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_parallel_snapshot",
        "tests/workflow/test_workflow_parallel_snapshot.cpp",
        "test-workflow-parallel-snapshot",
        "Run Workflow parallel child-frame snapshot and restore tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_join_any_snapshot",
        "tests/workflow/test_workflow_join_any_snapshot.cpp",
        "test-workflow-join-any-snapshot",
        "Run Workflow JOIN any durable policy and cancellation replay tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_for_each_snapshot",
        "tests/workflow/test_workflow_for_each_snapshot.cpp",
        "test-workflow-for-each-snapshot",
        "Run Workflow forEach slot snapshot and restore tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_child_timeout",
        "tests/workflow/test_workflow_child_timeout.cpp",
        "test-workflow-child-timeout",
        "Run Workflow child timeout ownership tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_for_each_timeout",
        "tests/workflow/test_workflow_for_each_timeout.cpp",
        "test-workflow-for-each-timeout",
        "Run Workflow forEach child timeout persistence tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_durable_retry",
        "tests/workflow/test_workflow_durable_retry.cpp",
        "test-workflow-durable-retry",
        "Run Workflow durable retry scope tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_suspended_retry",
        "tests/workflow/test_workflow_suspended_retry.cpp",
        "test-workflow-suspended-retry",
        "Run Workflow suspended retry body tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_suspended_try",
        "tests/workflow/test_workflow_suspended_try.cpp",
        "test-workflow-suspended-try",
        "Run Workflow suspended typed try/catch/finally tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_suspended_try_timeout",
        "tests/workflow/test_workflow_suspended_try_timeout.cpp",
        "test-workflow-suspended-try-timeout",
        "Run Workflow suspended typed retry timeout tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_compensation",
        "tests/workflow/test_workflow_compensation.cpp",
        "test-workflow-compensation",
        "Run Workflow compensation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_parallel_compensation",
        "tests/workflow/test_workflow_parallel_compensation.cpp",
        "test-workflow-parallel-compensation",
        "Run Workflow parallel compensation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_compensation_validation",
        "tests/workflow/test_workflow_compensation_validation.cpp",
        "test-workflow-compensation-validation",
        "Run Workflow compensation ownership validation tests",
        .{},
    );
    addSourceBackedTest(
        context,
        "test_workflow_compensation_snapshot",
        "tests/workflow/test_workflow_compensation_snapshot.cpp",
        "test-workflow-compensation-snapshot",
        "Run Workflow compensation checkpoint tests",
        .{},
    );
}
