const std = @import("std");
const build_context = @import("../context.zig");

pub const Context = struct {
    base: *const build_context.BuildContext,
    install_vj_core_artifact: *std.Build.Step.InstallArtifact,
    install_vjls_artifact: *std.Build.Step.InstallArtifact,
    install_vjfmt_artifact: *std.Build.Step.InstallArtifact,
    vj_install_artifact: *std.Build.Step.InstallArtifact,
    run_test_visualizer: *std.Build.Step.Run,
};

pub const Result = struct {
    vj_grammar_contract_cmd: *std.Build.Step.Run,
    vj_ast_pass_matrix_cmd: *std.Build.Step.Run,
    vj_doc_examples_cmd: *std.Build.Step.Run,
    vj_vm_native_parity_cmd: *std.Build.Step.Run,
    language_contract_step: *std.Build.Step,
    vj_camelcase_gate_cmd: *std.Build.Step.Run,
    vjfmt_contract_cmd: *std.Build.Step.Run,
    vjfmt_source_corpus_cmd: *std.Build.Step.Run,
    vjfmt_grammar_coverage_cmd: *std.Build.Step.Run,
    vjfmt_grammar_combinations_cmd: *std.Build.Step.Run,
    formatter_test_step: *std.Build.Step,
    vj_editor_grammar_contract_cmd: *std.Build.Step.Run,
    vjls_stdio_cmd: *std.Build.Step.Run,
    vjls_analysis_cmd: *std.Build.Step.Run,
    vjls_lsp_corpus_cmd: *std.Build.Step.Run,
    vjls_diagnostic_parity_cmd: *std.Build.Step.Run,
    vjls_restart_cmd: *std.Build.Step.Run,
    vjls_performance_cmd: *std.Build.Step.Run,
    vjls_formatter_parity_cmd: *std.Build.Step.Run,
    vjls_capability_matrix_cmd: *std.Build.Step.Run,
    vjls_ts_native_capability_parity_cmd: *std.Build.Step.Run,
    vjls_rich_parity_cmd: *std.Build.Step.Run,
    vjls_core_parity_cmd: *std.Build.Step.Run,
    vjls_capability_closure_cmd: *std.Build.Step.Run,
    workflow_dynamic_fixture_contract_cmd: *std.Build.Step.Run,
    workflow_fixture_ownership_cmd: *std.Build.Step.Run,
    workflow_vm_native_parity_inventory_cmd: *std.Build.Step.Run,
    workflow_vm_native_terminal_parity_cmd: *std.Build.Step.Run,
};

pub fn addSteps(context: *const Context) Result {
    const b = context.base.build;
    const install_vj_core_artifact = context.install_vj_core_artifact;
    const install_vjls_artifact = context.install_vjls_artifact;
    const install_vjfmt_artifact = context.install_vjfmt_artifact;
    const vj_install_artifact = context.vj_install_artifact;
    const run_test_visualizer = context.run_test_visualizer;

    const vj_camelcase_gate_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "launch-stdlib",
        "--baseline",
        "scripts/checks/language/data/vj_camelcase_launch_baseline.txt",
        "--fail-on-new-violations",
    });
    vj_camelcase_gate_cmd.setCwd(b.path("."));

    const vj_grammar_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_language_grammar_contract.py",
    });
    vj_grammar_contract_cmd.setCwd(b.path("."));

    const vj_ast_pass_matrix_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_ast_pass_matrix.py",
    });
    vj_ast_pass_matrix_cmd.setCwd(b.path("."));

    const vjfmt_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vjfmt_contract.py",
        b.getInstallPath(.bin, "vj"),
        b.getInstallPath(.bin, "vjfmt"),
    });
    vjfmt_contract_cmd.setCwd(b.path("."));
    vjfmt_contract_cmd.step.dependOn(&vj_install_artifact.step);
    vjfmt_contract_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjfmt_contract_cmd.step.dependOn(&install_vjfmt_artifact.step);
    vjfmt_contract_cmd.step.dependOn(&run_test_visualizer.step);

    const vjfmt_source_corpus_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vjfmt_source_corpus.py",
        b.getInstallPath(.bin, "vj"),
        b.getInstallPath(.bin, "vjfmt"),
    });
    vjfmt_source_corpus_cmd.setCwd(b.path("."));
    vjfmt_source_corpus_cmd.step.dependOn(&vj_install_artifact.step);
    vjfmt_source_corpus_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjfmt_source_corpus_cmd.step.dependOn(&install_vjfmt_artifact.step);

    const workflow_dynamic_fixture_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/workflow/gates/check_workflow_dynamic_fixture_contract.py",
    });
    workflow_dynamic_fixture_contract_cmd.setCwd(b.path("."));

    const workflow_fixture_ownership_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/workflow/gates/check_workflow_fixture_ownership.py",
    });
    workflow_fixture_ownership_cmd.setCwd(b.path("."));

    const workflow_vm_native_parity_inventory_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py",
    });
    workflow_vm_native_parity_inventory_cmd.setCwd(b.path("."));

    const workflow_vm_native_terminal_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/workflow/gates/check_workflow_vm_native_terminal_parity.py",
        b.getInstallPath(.bin, "vj"),
    });
    workflow_vm_native_terminal_parity_cmd.setCwd(b.path("."));
    workflow_vm_native_terminal_parity_cmd.step.dependOn(&workflow_vm_native_parity_inventory_cmd.step);
    workflow_vm_native_terminal_parity_cmd.step.dependOn(&vj_install_artifact.step);

    const vjfmt_grammar_coverage_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vjfmt_grammar_coverage.py",
        b.getInstallPath(.bin, "vj"),
        b.getInstallPath(.bin, "vjfmt"),
    });
    vjfmt_grammar_coverage_cmd.setCwd(b.path("."));
    vjfmt_grammar_coverage_cmd.step.dependOn(&vj_install_artifact.step);
    vjfmt_grammar_coverage_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjfmt_grammar_coverage_cmd.step.dependOn(&install_vjfmt_artifact.step);

    const vjfmt_grammar_combinations_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vjfmt_grammar_combinations.py",
        b.getInstallPath(.bin, "vj"),
        b.getInstallPath(.bin, "vjfmt"),
    });
    vjfmt_grammar_combinations_cmd.setCwd(b.path("."));
    vjfmt_grammar_combinations_cmd.step.dependOn(&vj_install_artifact.step);
    vjfmt_grammar_combinations_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjfmt_grammar_combinations_cmd.step.dependOn(&install_vjfmt_artifact.step);

    const vj_editor_grammar_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_editor_grammar_contract.py",
    });
    vj_editor_grammar_contract_cmd.setCwd(b.path("."));

    const vj_llstar_only_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_llstar_only_migration.py",
    });
    vj_llstar_only_cmd.setCwd(b.path("."));

    const vjls_stdio_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/tests/editor/test_vjls_stdio.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_stdio_cmd.setCwd(b.path("."));
    vjls_stdio_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_stdio_cmd.step.dependOn(&install_vjls_artifact.step);
    // test_vjls_stdio.py derives the sibling vj executable to validate
    // edited-source AST parsing; keep that executable in the same build graph.
    vjls_stdio_cmd.step.dependOn(&vj_install_artifact.step);

    const vjls_analysis_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/tests/editor/test_vjls_analysis.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_analysis_cmd.setCwd(b.path("."));
    vjls_analysis_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_analysis_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_lsp_corpus_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/tests/editor/test_vjls_lsp_corpus.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_lsp_corpus_cmd.setCwd(b.path("."));
    vjls_lsp_corpus_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_lsp_corpus_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_diagnostic_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_native_diagnostic_parity.py",
        b.getInstallPath(.bin, "vjls"),
        b.getInstallPath(.bin, "vj"),
    });
    vjls_diagnostic_parity_cmd.setCwd(b.path("."));
    vjls_diagnostic_parity_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_diagnostic_parity_cmd.step.dependOn(&install_vjls_artifact.step);
    vjls_diagnostic_parity_cmd.step.dependOn(&vj_install_artifact.step);

    const vjls_restart_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/tests/editor/test_vjls_restart.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_restart_cmd.setCwd(b.path("."));
    vjls_restart_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_restart_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_performance_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/benchmarks/measure_vjls_performance.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_performance_cmd.setCwd(b.path("."));
    vjls_performance_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_performance_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_formatter_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_formatter_parity.py",
        b.getInstallPath(.bin, "vjls"),
        b.getInstallPath(.bin, "vjfmt"),
    });
    vjls_formatter_parity_cmd.setCwd(b.path("."));
    vjls_formatter_parity_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_formatter_parity_cmd.step.dependOn(&install_vjls_artifact.step);
    vjls_formatter_parity_cmd.step.dependOn(&install_vjfmt_artifact.step);

    const vjls_capability_matrix_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_capability_matrix.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_capability_matrix_cmd.setCwd(b.path("."));
    vjls_capability_matrix_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_capability_matrix_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_ts_native_capability_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_ts_native_capability_parity.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_ts_native_capability_parity_cmd.setCwd(b.path("."));
    vjls_ts_native_capability_parity_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_ts_native_capability_parity_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_rich_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_ts_native_rich_parity.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_rich_parity_cmd.setCwd(b.path("."));
    vjls_rich_parity_cmd.setEnvironmentVariable("VJ_VJFMT_PATH", b.getInstallPath(.bin, "vjfmt"));
    vjls_rich_parity_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_rich_parity_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_core_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_ts_native_core_parity.py",
        b.getInstallPath(.bin, "vjls"),
    });
    vjls_core_parity_cmd.setCwd(b.path("."));
    vjls_core_parity_cmd.setEnvironmentVariable("VJ_VJFMT_PATH", b.getInstallPath(.bin, "vjfmt"));
    vjls_core_parity_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_core_parity_cmd.step.dependOn(&install_vjls_artifact.step);

    const vjls_capability_closure_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/editor/check_vjls_capability_closure.py",
        b.getInstallPath(.bin, "vjls"),
        b.getInstallPath(.bin, "vjfmt"),
    });
    vjls_capability_closure_cmd.setCwd(b.path("."));
    vjls_capability_closure_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    vjls_capability_closure_cmd.setEnvironmentVariable("VJ_VJFMT_PATH", b.getInstallPath(.bin, "vjfmt"));
    vjls_capability_closure_cmd.step.dependOn(&install_vj_core_artifact.step);
    vjls_capability_closure_cmd.step.dependOn(&install_vjls_artifact.step);
    vjls_capability_closure_cmd.step.dependOn(&install_vjfmt_artifact.step);
    vjls_capability_closure_cmd.step.dependOn(&vjls_ts_native_capability_parity_cmd.step);

    const vj_doc_examples_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_doc_examples.py",
        "--compile-contract",
        "--compile-grammar-contract",
    });
    vj_doc_examples_cmd.setCwd(b.path("."));
    vj_doc_examples_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    vj_doc_examples_cmd.step.dependOn(&vj_install_artifact.step);

    const vj_vm_native_parity_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_vm_native_parity.py",
    });
    vj_vm_native_parity_cmd.setCwd(b.path("."));
    vj_vm_native_parity_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    vj_vm_native_parity_cmd.step.dependOn(b.getInstallStep());

    const vj_typescript_server_cmd = b.addSystemCommand(&.{
        "npm",
        "run",
        "test:typescript-server",
    });
    vj_typescript_server_cmd.setCwd(b.path("vscode-vj"));
    vjls_capability_closure_cmd.step.dependOn(&vj_typescript_server_cmd.step);
    vjls_rich_parity_cmd.step.dependOn(&vj_typescript_server_cmd.step);
    vjls_core_parity_cmd.step.dependOn(&vj_typescript_server_cmd.step);

    const vj_vscode_package_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/general/check_vscode_package_contract.py",
    });
    vj_vscode_package_contract_cmd.setCwd(b.path("."));

    const test_vj_editor_parity_step = b.step(
        "test-vj-editor-parity",
        "Run the coupled TypeScript/native vjls and vjfmt editor parity gate",
    );
    test_vj_editor_parity_step.dependOn(&vj_typescript_server_cmd.step);
    test_vj_editor_parity_step.dependOn(&vj_vscode_package_contract_cmd.step);
    test_vj_editor_parity_step.dependOn(&vj_ast_pass_matrix_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjfmt_contract_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjfmt_source_corpus_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjfmt_grammar_coverage_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjfmt_grammar_combinations_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjls_analysis_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjls_lsp_corpus_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjls_diagnostic_parity_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjls_restart_cmd.step);
    test_vj_editor_parity_step.dependOn(&vjls_capability_closure_cmd.step);

    const formatter_test_step = b.step(
        "test-vjfmt",
        "Run the independent vjfmt contract, source-corpus, and grammar gates",
    );
    formatter_test_step.dependOn(&vjfmt_contract_cmd.step);
    formatter_test_step.dependOn(&vjfmt_source_corpus_cmd.step);
    formatter_test_step.dependOn(&vjfmt_grammar_coverage_cmd.step);
    formatter_test_step.dependOn(&vjfmt_grammar_combinations_cmd.step);
    formatter_test_step.dependOn(&vj_ast_pass_matrix_cmd.step);

    const vj_language_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_language_contract_ci.py",
    });
    vj_language_contract_cmd.setCwd(b.path("."));
    vj_language_contract_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    vj_language_contract_cmd.step.dependOn(b.getInstallStep());
    const vj_module_inheritance_contract_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_module_inheritance_contract.py",
    });
    vj_module_inheritance_contract_cmd.setCwd(b.path("."));
    vj_module_inheritance_contract_cmd.setEnvironmentVariable("VJ_ARTIFACT_ROOT", b.install_prefix);
    vj_module_inheritance_contract_cmd.step.dependOn(b.getInstallStep());
    const test_vj_language_contract_step = b.step("test-vj-language-contract", "Run the complete VJ language contract gate");
    test_vj_language_contract_step.dependOn(&vj_language_contract_cmd.step);
    test_vj_language_contract_step.dependOn(&vj_module_inheritance_contract_cmd.step);
    test_vj_language_contract_step.dependOn(&vj_editor_grammar_contract_cmd.step);
    test_vj_language_contract_step.dependOn(&vj_llstar_only_cmd.step);
    // Keep the language contract independent from the editor/formatter
    // capability closure. The latter is an explicit vjls/editor lane and
    // must not make the default aggregate build or language contract start
    // the formatter source corpus implicitly.

    return .{
        .vj_grammar_contract_cmd = vj_grammar_contract_cmd,
        .vj_ast_pass_matrix_cmd = vj_ast_pass_matrix_cmd,
        .vj_doc_examples_cmd = vj_doc_examples_cmd,
        .vj_vm_native_parity_cmd = vj_vm_native_parity_cmd,
        .language_contract_step = test_vj_language_contract_step,
        .vj_camelcase_gate_cmd = vj_camelcase_gate_cmd,
        .vjfmt_contract_cmd = vjfmt_contract_cmd,
        .vjfmt_source_corpus_cmd = vjfmt_source_corpus_cmd,
        .vjfmt_grammar_coverage_cmd = vjfmt_grammar_coverage_cmd,
        .vjfmt_grammar_combinations_cmd = vjfmt_grammar_combinations_cmd,
        .formatter_test_step = formatter_test_step,
        .vj_editor_grammar_contract_cmd = vj_editor_grammar_contract_cmd,
        .vjls_stdio_cmd = vjls_stdio_cmd,
        .vjls_analysis_cmd = vjls_analysis_cmd,
        .vjls_lsp_corpus_cmd = vjls_lsp_corpus_cmd,
        .vjls_diagnostic_parity_cmd = vjls_diagnostic_parity_cmd,
        .vjls_restart_cmd = vjls_restart_cmd,
        .vjls_performance_cmd = vjls_performance_cmd,
        .vjls_formatter_parity_cmd = vjls_formatter_parity_cmd,
        .vjls_capability_matrix_cmd = vjls_capability_matrix_cmd,
        .vjls_ts_native_capability_parity_cmd = vjls_ts_native_capability_parity_cmd,
        .vjls_rich_parity_cmd = vjls_rich_parity_cmd,
        .vjls_core_parity_cmd = vjls_core_parity_cmd,
        .vjls_capability_closure_cmd = vjls_capability_closure_cmd,
        .workflow_dynamic_fixture_contract_cmd = workflow_dynamic_fixture_contract_cmd,
        .workflow_fixture_ownership_cmd = workflow_fixture_ownership_cmd,
        .workflow_vm_native_parity_inventory_cmd = workflow_vm_native_parity_inventory_cmd,
        .workflow_vm_native_terminal_parity_cmd = workflow_vm_native_terminal_parity_cmd,
    };
}
