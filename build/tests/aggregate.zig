const compiler_core = @import("../compiler_core.zig");

/// Registers the named test-step catalogue and its small standalone test
/// artifacts. The root build entry point supplies already-created run nodes
/// and shared configuration; this module owns the public test-step wiring.
pub fn addSteps(context: anytype) void {
    const b = context.base.build;
    const cpp_flags = context.base.cpp_flags;
    const exe = context.exe;
    const optimize = context.base.optimize;
    const semantic_result = context.semantic;
    const parser_test_result = context.parser;
    const lsp_contract_result = context.lsp;
    const target = context.base.target;
    const use_libsodium = context.base.use_libsodium;
    const use_utf8proc = context.base.use_utf8proc;
    const run_hello_seq_test = context.frontend.run_hello_seq_test;
    const run_hello_test = context.frontend.run_hello_test;
    const run_test = context.frontend.run_test;
    const run_testException_parsing = context.frontend.run_testException_parsing;
    const run_testExceptions = context.frontend.run_testExceptions;
    const run_testInterface_parsing = context.frontend.run_testInterface_parsing;
    const run_testInterface_semantic = context.frontend.run_testInterface_semantic;
    const run_testInterface_types = context.frontend.run_testInterface_types;
    const run_testStringInterp = context.frontend.run_testStringInterp;
    const run_testStringInterp_parser = context.frontend.run_testStringInterp_parser;
    const run_testStringUtf8proc = context.modules.run_testStringUtf8proc;
    const run_testTryCatch = context.modules.run_testTryCatch;
    const run_test_advanced_features = context.frontend.run_test_advanced_features;
    const run_test_advanced_operators = context.frontend.run_test_advanced_operators;
    const run_test_arena = context.frontend.run_test_arena;
    const run_test_ast_clone = context.frontend.run_test_ast_clone;
    const run_test_ast_compare = context.frontend.run_test_ast_compare;
    const run_test_ast_mutate = context.frontend.run_test_ast_mutate;
    const run_test_ast_visitor = context.frontend.run_test_ast_visitor;
    const run_test_buffer = context.frontend.run_test_buffer;
    const run_test_build = context.modules.run_test_build;
    const run_test_cache_opt = context.frontend.run_test_cache_opt;
    const run_test_constraints = context.frontend.run_test_constraints;
    const run_test_db = context.modules.run_test_db;
    const run_test_db_spi_fixture = context.modules.run_test_db_spi_fixture;
    const run_test_debug = context.frontend.run_test_debug;
    const run_test_defer = context.frontend.run_test_defer;
    const run_test_docgen = context.frontend.run_test_docgen;
    const run_test_error_suggest = context.frontend.run_test_error_suggest;
    const run_test_ffi = context.frontend.run_test_ffi;
    const run_test_for_loop_enhancements = context.frontend.run_test_for_loop_enhancements;
    const run_test_for_loops = context.frontend.run_test_for_loops;
    const run_test_gc = context.frontend.run_test_gc;
    const run_test_generics = context.frontend.run_test_generics;
    const run_test_generics_integration = context.frontend.run_test_generics_integration;
    const run_test_generics_semantic = context.frontend.run_test_generics_semantic;
    const run_test_hashtable = context.frontend.run_test_hashtable;
    const run_test_http = context.modules.run_test_http;
    const run_test_http_regression = context.modules.run_test_http_regression;
    const run_test_impl_interface = context.frontend.run_test_impl_interface;
    const run_test_json = context.modules.run_test_json;
    const run_test_lazy_init = context.frontend.run_test_lazy_init;
    const run_test_leak_detect = context.frontend.run_test_leak_detect;
    const run_test_lexer_comprehensive = context.frontend.run_test_lexer_comprehensive;
    const run_test_logging = context.modules.run_test_logging;
    const run_test_mem_compact = context.frontend.run_test_mem_compact;
    const run_test_mem_integration = context.frontend.run_test_mem_integration;
    const run_test_mem_profile = context.frontend.run_test_mem_profile;
    const run_test_memory = context.frontend.run_test_memory;
    const run_test_module = context.modules.run_test_module;
    const run_test_module_coverage = context.frontend.run_test_module_coverage;
    const run_test_module_edge_cases = context.modules.run_test_module_edge_cases;
    const run_test_module_visibility = context.modules.run_test_module_visibility;
    const run_test_monomorph = context.frontend.run_test_monomorph;
    const run_test_native_runtime_strings = context.frontend.run_test_native_runtime_strings;
    const run_test_native_route_plan_generation = context.frontend.run_test_native_route_plan_generation;
    const run_test_native_process_channel = context.frontend.run_test_native_process_channel;
    const run_test_nested_modules = context.modules.run_test_nested_modules;
    const run_test_obj_size = context.frontend.run_test_obj_size;
    const run_test_operators = context.frontend.run_test_operators;
    const run_test_package = context.modules.run_test_package;
    const run_test_platform = context.frontend.run_test_platform;
    const run_test_preprocessor = context.frontend.run_test_preprocessor;
    const run_test_profiler = context.frontend.run_test_profiler;
    const run_test_re_stdlib_regression = context.modules.run_test_re_stdlib_regression;
    const run_test_regex = context.modules.run_test_regex;
    const run_test_stdlib = context.frontend.run_test_stdlib;
    const run_test_str_compress = context.frontend.run_test_str_compress;
    const run_test_symbol_table = context.frontend.run_test_symbol_table;
    const run_test_testing = context.modules.run_test_testing;
    const run_test_type_alias_coverage = context.frontend.run_test_type_alias_coverage;
    const run_test_types = context.frontend.run_test_types;
    const run_test_use_statements = context.modules.run_test_use_statements;
    const run_test_vector = context.frontend.run_test_vector;
    const run_test_visibility = context.frontend.run_test_visibility;
    const run_test_visualizer = context.frontend.run_test_visualizer;
    const run_test_vj_logger_fallback = context.modules.run_test_vj_logger_fallback;
    const run_test_vjpm = context.modules.run_test_vjpm;
    const run_test_w15_backend_run_batch_long = context.frontend.run_test_w15_backend_run_batch_long;
    const run_test_w15_backend_run_batch_quick = context.frontend.run_test_w15_backend_run_batch_quick;
    const run_test_w15_lexer_parser_batch = context.frontend.run_test_w15_lexer_parser_batch;
    const run_test_w15_midend_integration = context.frontend.run_test_w15_midend_integration;
    const run_test_xml = context.modules.run_test_xml;
    const run_test_xxhash = context.modules.run_test_xxhash;
    const vj_camelcase_gate_cmd = context.lsp.vj_camelcase_gate_cmd;
    const vj_editor_grammar_contract_cmd = context.lsp.vj_editor_grammar_contract_cmd;
    const vjfmt_contract_cmd = context.lsp.vjfmt_contract_cmd;
    const vjfmt_grammar_combinations_cmd = context.lsp.vjfmt_grammar_combinations_cmd;
    const vjfmt_grammar_coverage_cmd = context.lsp.vjfmt_grammar_coverage_cmd;
    const vjfmt_source_corpus_cmd = context.lsp.vjfmt_source_corpus_cmd;
    const vjls_analysis_cmd = context.lsp.vjls_analysis_cmd;
    const vjls_capability_closure_cmd = context.lsp.vjls_capability_closure_cmd;
    const vjls_capability_matrix_cmd = context.lsp.vjls_capability_matrix_cmd;
    const vjls_core_parity_cmd = context.lsp.vjls_core_parity_cmd;
    const vjls_diagnostic_parity_cmd = context.lsp.vjls_diagnostic_parity_cmd;
    const vjls_formatter_parity_cmd = context.lsp.vjls_formatter_parity_cmd;
    const vjls_lsp_corpus_cmd = context.lsp.vjls_lsp_corpus_cmd;
    const vjls_performance_cmd = context.lsp.vjls_performance_cmd;
    const vjls_restart_cmd = context.lsp.vjls_restart_cmd;
    const vjls_rich_parity_cmd = context.lsp.vjls_rich_parity_cmd;
    const vjls_stdio_cmd = context.lsp.vjls_stdio_cmd;
    const vjls_ts_native_capability_parity_cmd = context.lsp.vjls_ts_native_capability_parity_cmd;
    const workflow_dynamic_fixture_contract_cmd = context.lsp.workflow_dynamic_fixture_contract_cmd;
    const workflow_fixture_ownership_cmd = context.lsp.workflow_fixture_ownership_cmd;
    const workflow_vm_native_parity_inventory_cmd = context.lsp.workflow_vm_native_parity_inventory_cmd;
    const workflow_vm_native_terminal_parity_cmd = context.lsp.workflow_vm_native_terminal_parity_cmd;

    const analyze_step = b.step("analyze", "Run static analysis tools");
    const analyze_cmd = b.addSystemCommand(&.{
        "bash",
        "tools/static-analysis/run_analysis.sh",
        "-q",
    });
    analyze_step.dependOn(&analyze_cmd.step);

    // Individual test steps
    const test_semantic_analyzer_step = b.step("test-semantic-analyzer", "Run semantic analyzer integration tests");
    test_semantic_analyzer_step.dependOn(&semantic_result.semantic_analyzer_run.step);

    const test_vj_camelcase_gate_step = b.step("test-vj-camelcase-gate", "Run the launch-scope VJ camelCase naming gate");
    test_vj_camelcase_gate_step.dependOn(&vj_camelcase_gate_cmd.step);

    const test_vj_grammar_contract_step = b.step("test-vj-grammar-contract", "Check the source-driven VJ token and grammar inventory");
    test_vj_grammar_contract_step.dependOn(&lsp_contract_result.vj_grammar_contract_cmd.step);
    test_vj_grammar_contract_step.dependOn(&parser_test_result.vj_grammar_run.step);
    test_vj_grammar_contract_step.dependOn(&parser_test_result.llstar_parser_run.step);

    const test_vj_ast_pass_matrix_step = b.step("test-vj-ast-pass-matrix", "Check AST kind classification and formatter/visualizer case coverage");
    test_vj_ast_pass_matrix_step.dependOn(&lsp_contract_result.vj_ast_pass_matrix_cmd.step);

    const test_vjfmt_contract_step = b.step("test-vjfmt-contract", "Run the canonical vjfmt formatting acceptance gate");
    test_vjfmt_contract_step.dependOn(&vjfmt_contract_cmd.step);

    const test_vjfmt_source_corpus_step = b.step(
        "test-vjfmt-source-corpus",
        "Run the full vjfmt source-corpus round-trip and idempotence gate",
    );
    test_vjfmt_source_corpus_step.dependOn(&vjfmt_source_corpus_cmd.step);
    test_vjfmt_source_corpus_step.dependOn(&workflow_dynamic_fixture_contract_cmd.step);
    test_vjfmt_source_corpus_step.dependOn(&workflow_fixture_ownership_cmd.step);

    const test_vjfmt_grammar_coverage_step = b.step(
        "test-vjfmt-grammar-coverage",
        "Check that every grammar rule reaches an owned formatter path",
    );
    test_vjfmt_grammar_coverage_step.dependOn(&vjfmt_grammar_coverage_cmd.step);

    const test_vjfmt_grammar_combinations_step = b.step(
        "test-vjfmt-grammar-combinations",
        "Run cross-family vjfmt grammar combination round-trip and idempotence gate",
    );
    test_vjfmt_grammar_combinations_step.dependOn(&vjfmt_grammar_combinations_cmd.step);

    const test_vj_editor_grammar_step = b.step("test-vj-editor-grammar", "Check the VS Code grammar against the canonical VJ token contract");
    test_vj_editor_grammar_step.dependOn(&vj_editor_grammar_contract_cmd.step);

    const test_vjls_transport_step = b.step("test-vjls-transport", "Run the native vjls stdio and diagnostics contract");
    test_vjls_transport_step.dependOn(&vjls_stdio_cmd.step);

    const test_vjls_analysis_step = b.step("test-vjls-analysis", "Run the native vjls AST/index/navigation contract");
    test_vjls_analysis_step.dependOn(&vjls_analysis_cmd.step);

    const test_vjls_lsp_corpus_step = b.step("test-vjls-lsp-corpus", "Run the versioned native vjls source corpus");
    test_vjls_lsp_corpus_step.dependOn(&vjls_lsp_corpus_cmd.step);
    test_vjls_lsp_corpus_step.dependOn(&workflow_dynamic_fixture_contract_cmd.step);
    test_vjls_lsp_corpus_step.dependOn(&workflow_fixture_ownership_cmd.step);

    const test_workflow_vm_native_terminal_parity_step = b.step(
        "test-workflow-vm-native-terminal-parity",
        "Compare focused Workflow VM/native terminal and diagnostic contracts",
    );
    test_workflow_vm_native_terminal_parity_step.dependOn(&workflow_vm_native_parity_inventory_cmd.step);
    test_workflow_vm_native_terminal_parity_step.dependOn(&workflow_vm_native_terminal_parity_cmd.step);

    const test_vjls_diagnostic_parity_step = b.step("test-vjls-diagnostic-parity", "Compare vjls diagnostics with the canonical VJ CLI");
    test_vjls_diagnostic_parity_step.dependOn(&vjls_diagnostic_parity_cmd.step);

    const test_vjls_restart_step = b.step("test-vjls-restart", "Verify native vjls restart rehydrates document state");
    test_vjls_restart_step.dependOn(&vjls_restart_cmd.step);

    const test_vjls_performance_step = b.step("test-vjls-performance", "Measure native vjls latency and memory budgets");
    test_vjls_performance_step.dependOn(&vjls_performance_cmd.step);

    const test_vjls_formatter_parity_step = b.step("test-vjls-formatter-parity", "Compare vjls formatting with vjfmt");
    test_vjls_formatter_parity_step.dependOn(&vjls_formatter_parity_cmd.step);

    const test_vjls_capability_matrix_step = b.step(
        "test-vjls-capability-matrix",
        "Enforce TypeScript/native VJLS capability parity",
    );
    test_vjls_capability_matrix_step.dependOn(&vjls_capability_matrix_cmd.step);

    const test_vjls_ts_native_capability_parity_step = b.step(
        "test-vjls-ts-native-capability-parity",
        "Compare the advertised TypeScript/native VJLS capability matrix",
    );
    test_vjls_ts_native_capability_parity_step.dependOn(&vjls_ts_native_capability_parity_cmd.step);

    const test_vjls_rich_parity_step = b.step(
        "test-vjls-rich-parity",
        "Compare rich TypeScript/native VJLS feature responses",
    );
    test_vjls_rich_parity_step.dependOn(&vjls_rich_parity_cmd.step);

    const test_vjls_core_parity_step = b.step(
        "test-vjls-core-parity",
        "Compare core TypeScript/native VJLS feature responses",
    );
    test_vjls_core_parity_step.dependOn(&vjls_core_parity_cmd.step);

    const test_vjls_capability_closure_step = b.step(
        "test-vjls-capability-closure",
        "Run the user-facing native vjls and vjfmt capability closure gate",
    );
    test_vjls_capability_closure_step.dependOn(&vjls_capability_closure_cmd.step);

    const test_vj_doc_examples_step = b.step("test-vj-doc-examples", "Check the source-driven VJ documentation example inventory");
    test_vj_doc_examples_step.dependOn(&lsp_contract_result.vj_doc_examples_cmd.step);

    const test_vj_vm_native_parity_step = b.step("test-vj-vm-native-parity", "Compare representative VJ capability behavior in VM and native builds");
    test_vj_vm_native_parity_step.dependOn(&lsp_contract_result.vj_vm_native_parity_cmd.step);

    const test_stage11_vj_camelcase_whole_surface_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "stage11-whole-surface",
    });
    test_stage11_vj_camelcase_whole_surface_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_whole_surface_step = b.step(
        "test-stage11-vj-camelcase-whole-surface",
        "Run the Stage11 whole-surface VJ camelCase scan",
    );
    test_stage11_vj_camelcase_whole_surface_step.dependOn(
        &test_stage11_vj_camelcase_whole_surface_cmd.step,
    );

    const test_stage11_vj_camelcase_report_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "stage11-whole-surface",
        "--write-report",
        "scripts/loop_runtime/stage11/remaining-debt-report.json",
    });
    test_stage11_vj_camelcase_report_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_report_step = b.step(
        "test-stage11-vj-camelcase-report",
        "Write the machine-readable Stage11 VJ camelCase debt report",
    );
    test_stage11_vj_camelcase_report_step.dependOn(
        &test_stage11_vj_camelcase_report_cmd.step,
    );

    const test_stage11_temporary_exemptions_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/stages/check_stage11_temporary_exemptions.py",
    });
    test_stage11_temporary_exemptions_cmd.setCwd(b.path("."));

    const test_stage11_temporary_exemptions_step = b.step(
        "test-stage11-temporary-exemptions",
        "Verify Stage11 temporary exemptions are documented as tracked debt",
    );
    test_stage11_temporary_exemptions_step.dependOn(
        &test_stage11_temporary_exemptions_cmd.step,
    );

    const test_stage11_vj_camelcase_stdlib_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "stdlib",
    });
    test_stage11_vj_camelcase_stdlib_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_stdlib_step = b.step(
        "test-stage11-vj-camelcase-stdlib",
        "Run the Stage11 stdlib-only VJ camelCase scan",
    );
    test_stage11_vj_camelcase_stdlib_step.dependOn(
        &test_stage11_vj_camelcase_stdlib_cmd.step,
    );

    const test_stage11_vj_camelcase_vjblog_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "vjblog",
    });
    test_stage11_vj_camelcase_vjblog_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_vjblog_step = b.step(
        "test-stage11-vj-camelcase-vjblog",
        "Run the Stage11 vjblog-only VJ camelCase scan",
    );
    test_stage11_vj_camelcase_vjblog_step.dependOn(
        &test_stage11_vj_camelcase_vjblog_cmd.step,
    );

    const test_stage11_vj_camelcase_examples_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "examples",
    });
    test_stage11_vj_camelcase_examples_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_examples_step = b.step(
        "test-stage11-vj-camelcase-examples",
        "Run the Stage11 examples-only VJ camelCase scan",
    );
    test_stage11_vj_camelcase_examples_step.dependOn(
        &test_stage11_vj_camelcase_examples_cmd.step,
    );

    const test_stage11_vj_camelcase_canonical_tests_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "canonical-tests",
    });
    test_stage11_vj_camelcase_canonical_tests_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_canonical_tests_step = b.step(
        "test-stage11-vj-camelcase-canonical-tests",
        "Run the Stage11 canonical-test VJ camelCase scan",
    );
    test_stage11_vj_camelcase_canonical_tests_step.dependOn(
        &test_stage11_vj_camelcase_canonical_tests_cmd.step,
    );

    const test_stage11_vj_camelcase_deferred_fixtures_cmd = b.addSystemCommand(&.{
        "python3",
        "scripts/checks/language/check_vj_camelcase.py",
        "--scope",
        "deferred-fixtures",
    });
    test_stage11_vj_camelcase_deferred_fixtures_cmd.setCwd(b.path("."));

    const test_stage11_vj_camelcase_deferred_fixtures_step = b.step(
        "test-stage11-vj-camelcase-deferred-fixtures",
        "Run the Stage11 deferred-fixture VJ camelCase scan",
    );
    test_stage11_vj_camelcase_deferred_fixtures_step.dependOn(
        &test_stage11_vj_camelcase_deferred_fixtures_cmd.step,
    );

    const test_stage11_vj_camelcase_scopes_step = b.step(
        "test-stage11-vj-camelcase-scopes",
        "Run the Stage11 per-surface VJ camelCase scans",
    );
    test_stage11_vj_camelcase_scopes_step.dependOn(&test_stage11_vj_camelcase_stdlib_cmd.step);
    test_stage11_vj_camelcase_scopes_step.dependOn(&test_stage11_vj_camelcase_stdlib_express_cmd.step);
    test_stage11_vj_camelcase_scopes_step.dependOn(&test_stage11_vj_camelcase_vjblog_cmd.step);
    test_stage11_vj_camelcase_scopes_step.dependOn(&test_stage11_vj_camelcase_examples_cmd.step);
    test_stage11_vj_camelcase_scopes_step.dependOn(&test_stage11_vj_camelcase_canonical_tests_cmd.step);
    test_stage11_vj_camelcase_scopes_step.dependOn(&test_stage11_vj_camelcase_deferred_fixtures_cmd.step);

    const test_module_step = b.step("test-module", "Run module system tests");
    test_module_step.dependOn(&run_test_module.step);
    test_module_step.dependOn(&run_test_module_edge_cases.step);

    const test_nested_modules_step = b.step("test-nested-modules", "Run nested module tests");
    test_nested_modules_step.dependOn(&run_test_nested_modules.step);

    const test_use_statements_step = b.step("test-use-statements", "Run use statement tests");
    test_use_statements_step.dependOn(&run_test_use_statements.step);

    const testTryCatch_step = b.step("test-try-catch", "Run try-catch-finally tests");
    testTryCatch_step.dependOn(&run_testTryCatch.step);

    const test_module_visibility_step = b.step("test-visibility-rules", "Run module visibility rules tests");
    test_module_visibility_step.dependOn(&run_test_module_visibility.step);

    const test_visibility_semantic_step = b.step("test-visibility-semantic", "Run semantic visibility access tests");
    test_visibility_semantic_step.dependOn(&run_test_visibility.step);

    const test_package_step = b.step("test-package", "Run package manager tests");
    test_package_step.dependOn(&run_test_package.step);
    test_package_step.dependOn(&run_test_vjpm.step);

    const test_package_stdlib_heavy_step = b.step(
        "test-package-stdlib-heavy",
        "Run the named package stdlib-heavy correctness lane",
    );
    test_package_stdlib_heavy_step.dependOn(&run_test_package.step);
    test_package_stdlib_heavy_step.dependOn(&run_test_vjpm.step);

    const test_config_parsing_stdlib_heavy_step = b.step(
        "test-config-parsing-stdlib-heavy",
        "Run the named config parsing stdlib-heavy correctness lane",
    );
    test_config_parsing_stdlib_heavy_step.dependOn(&run_test_vjpm.step);

    const test_vjpm_step = b.step("test-vjpm", "Run vjpm CLI tests");
    test_vjpm_step.dependOn(&run_test_vjpm.step);

    const test_build_step = b.step("test-build", "Run build system tests");
    test_build_step.dependOn(&run_test_build.step);

    const test_lexer_step = b.step("test-lexer", "Run lexer unit tests");
    test_lexer_step.dependOn(&run_test.step);
    test_lexer_step.dependOn(&run_test_lexer_comprehensive.step);
    test_lexer_step.dependOn(&run_testStringInterp.step);
    test_lexer_step.dependOn(&run_test_preprocessor.step);

    const test_hello_step = b.step("test-hello", "Run hello.vj integration tests");
    test_hello_step.dependOn(&run_hello_test.step);

    const test_sequence_step = b.step("test-sequence", "Run hello.vj token sequence validation");
    test_sequence_step.dependOn(&run_hello_seq_test.step);

    const test_utils_step = b.step("test-utils", "Run utils tests");
    test_utils_step.dependOn(&run_test_vector.step);
    test_utils_step.dependOn(&run_test_hashtable.step);
    test_utils_step.dependOn(&run_test_buffer.step);
    test_utils_step.dependOn(&run_test_arena.step);
    test_utils_step.dependOn(&run_test_debug.step);
    test_utils_step.dependOn(&run_test_profiler.step);

    const test_semantic_step = b.step("test-semantic", "Run semantic tests");
    test_semantic_step.dependOn(&run_test_symbol_table.step);
    test_semantic_step.dependOn(&run_test_visibility.step);
    test_semantic_step.dependOn(&semantic_result.semantic_analyzer_run.step);
    test_semantic_step.dependOn(&run_test_generics.step);
    test_semantic_step.dependOn(&run_test_generics_semantic.step);
    test_semantic_step.dependOn(&run_test_constraints.step);

    const test_generics_step = b.step("test-generics", "Run generic type system tests");
    test_generics_step.dependOn(&run_test_generics.step);
    test_generics_step.dependOn(&run_test_generics_semantic.step);
    test_generics_step.dependOn(&run_test_constraints.step);
    test_generics_step.dependOn(&run_test_monomorph.step);
    test_generics_step.dependOn(&run_test_generics_integration.step);

    const test_monomorph_step = b.step("test-monomorph", "Run monomorphization tests");
    test_monomorph_step.dependOn(&run_test_monomorph.step);

    const test_generics_integration_step = b.step("test-generics-integration", "Run generics integration tests");
    test_generics_integration_step.dependOn(&run_test_generics_integration.step);

    const test_w15_lexer_parser_batch_step = b.step(
        "test-w15-lexer-parser",
        "Week 15 batch Lexer+Parser integration on example .vj files",
    );
    test_w15_lexer_parser_batch_step.dependOn(&run_test_w15_lexer_parser_batch.step);

    const test_w15_midend_integration_step = b.step(
        "test-w15-midend",
        "Week 15 Semantic + IR + Optimizer integration tests",
    );
    test_w15_midend_integration_step.dependOn(&run_test_w15_midend_integration.step);

    const test_w15_backend_run_batch_step = b.step(
        "test-w15-backend",
        "Week 15 quick Codegen+VM integration via vj run on tests/**/test_*.vj",
    );
    test_w15_backend_run_batch_step.dependOn(&run_test_w15_backend_run_batch_quick.step);

    const test_w15_backend_run_batch_long_step = b.step(
        "test-w15-backend-long",
        "Week 15 long-running Codegen+VM validation including profile-heavy cases",
    );
    test_w15_backend_run_batch_long_step.dependOn(&run_test_w15_backend_run_batch_long.step);

    const test_runtime_step = b.step("test-runtime", "Run runtime tests");
    test_runtime_step.dependOn(&run_test_gc.step);
    test_runtime_step.dependOn(&run_test_memory.step);
    test_runtime_step.dependOn(&run_test_mem_compact.step);
    test_runtime_step.dependOn(&run_test_obj_size.step);
    test_runtime_step.dependOn(&run_test_str_compress.step);
    test_runtime_step.dependOn(&run_test_mem_profile.step);
    test_runtime_step.dependOn(&run_test_cache_opt.step);
    test_runtime_step.dependOn(&run_test_lazy_init.step);
    test_runtime_step.dependOn(&run_test_leak_detect.step);
    test_runtime_step.dependOn(&run_test_mem_integration.step);
    test_runtime_step.dependOn(&run_test_types.step);
    test_runtime_step.dependOn(&run_testExceptions.step);
    test_runtime_step.dependOn(&run_test_ffi.step);

    const test_mem_compact_step = b.step("test-mem-compact", "Run memory compaction tests");
    test_mem_compact_step.dependOn(&run_test_mem_compact.step);

    const test_obj_size_step = b.step("test-obj-size", "Run object size optimization tests");
    test_obj_size_step.dependOn(&run_test_obj_size.step);

    const test_str_compress_step = b.step("test-str-compress", "Run string compression tests");
    test_str_compress_step.dependOn(&run_test_str_compress.step);

    const test_mem_profile_step = b.step("test-mem-profile", "Run memory profiling tests");
    test_mem_profile_step.dependOn(&run_test_mem_profile.step);

    const test_cache_opt_step = b.step("test-cache-opt", "Run cache optimization tests");
    test_cache_opt_step.dependOn(&run_test_cache_opt.step);

    const test_lazy_init_step = b.step("test-lazy-init", "Run lazy initialization tests");
    test_lazy_init_step.dependOn(&run_test_lazy_init.step);

    const test_leak_detect_step = b.step("test-leak-detect", "Run leak detection tests");
    test_leak_detect_step.dependOn(&run_test_leak_detect.step);

    const test_mem_integration_step = b.step("test-mem-integration", "Run memory integration tests");
    test_mem_integration_step.dependOn(&run_test_mem_integration.step);

    const test_gc_step = b.step("test-gc", "Run GC tests");
    test_gc_step.dependOn(&run_test_gc.step);

    const test_stdlib_step = b.step("test-stdlib", "Run stdlib tests");
    test_stdlib_step.dependOn(&run_test_stdlib.step);

    const test_native_runtime_strings_step = b.step("test-native-runtime-strings", "Run native runtime string ABI tests");
    test_native_runtime_strings_step.dependOn(&run_test_native_runtime_strings.step);

    const test_native_route_plan_generation_step = b.step(
        "test-native-route-plan-generation",
        "Run focused native route-plan generation tests",
    );
    test_native_route_plan_generation_step.dependOn(&run_test_native_route_plan_generation.step);

    const test_native_process_channel_step = b.step(
        "test-native-process-channel",
        "Run real native framed process-channel tests",
    );
    test_native_process_channel_step.dependOn(&run_test_native_process_channel.step);

    const test_platform_step = b.step("test-platform", "Run cross-platform tests");
    test_platform_step.dependOn(&run_test_platform.step);
    const test_string_interpolation_step = b.step("test-string-interpolation", "Run LL(*) string interpolation parser tests");
    test_string_interpolation_step.dependOn(&run_testStringInterp_parser.step);

    const testInterface_parsing_step = b.step("test-interface-parsing", "Run interface parsing tests");
    testInterface_parsing_step.dependOn(&run_testInterface_parsing.step);

    const testInterface_semantic_step = b.step("test-interface-semantic", "Run interface semantic analysis tests");
    testInterface_semantic_step.dependOn(&run_testInterface_semantic.step);

    const test_impl_interface_step = b.step("test-impl-interface", "Run interface implementation checking tests");
    test_impl_interface_step.dependOn(&run_test_impl_interface.step);

    const testInterface_types_step = b.step("test-interface-types", "Run interface types tests");
    testInterface_types_step.dependOn(&run_testInterface_types.step);

    const test_visualizer_step = b.step("test-visualizer", "Run AST visualizer tests");
    test_visualizer_step.dependOn(&run_test_visualizer.step);

    const test_error_suggest_step = b.step("test-error-suggest", "Run error suggestion tests");
    test_error_suggest_step.dependOn(&run_test_error_suggest.step);

    const test_ast_visitor_step = b.step("test-ast-visitor", "Run AST visitor tests");
    test_ast_visitor_step.dependOn(&run_test_ast_visitor.step);

    const test_ast_compare_step = b.step("test-ast-compare", "Run AST comparison tests");
    test_ast_compare_step.dependOn(&run_test_ast_compare.step);

    const test_ast_clone_step = b.step("test-ast-clone", "Run AST cloning tests");
    test_ast_clone_step.dependOn(&run_test_ast_clone.step);

    const test_ast_mutate_step = b.step("test-ast-mutate", "Run AST mutation tests");
    test_ast_mutate_step.dependOn(&run_test_ast_mutate.step);

    const test_defer_step = b.step("test-defer", "Run defer statement tests");
    test_defer_step.dependOn(&run_test_defer.step);

    const test_for_loops_step = b.step("test-for-loops", "Run for loop coverage tests");
    test_for_loops_step.dependOn(&run_test_for_loops.step);

    const test_operators_step = b.step("test-operators", "Run operator coverage tests");
    test_operators_step.dependOn(&run_test_operators.step);

    const test_type_alias_coverage_step = b.step("test-type-alias-coverage", "Run type alias extended coverage tests");
    test_type_alias_coverage_step.dependOn(&run_test_type_alias_coverage.step);

    const testException_parsing_step = b.step("test-exception-parsing", "Run exception handling parsing tests");
    testException_parsing_step.dependOn(&run_testException_parsing.step);

    const test_module_coverage_step = b.step("test-module-coverage", "Run module system coverage tests");
    test_module_coverage_step.dependOn(&run_test_module_coverage.step);

    const test_advanced_features_step = b.step("test-advanced-features", "Run advanced language features tests (generics, pattern matching, decorators, etc.)");
    test_advanced_features_step.dependOn(&run_test_advanced_features.step);

    const test_advanced_operators_step = b.step("test-advanced-operators", "Run advanced operators tests (power, ternary, elvis, null coalesce, safe nav, ranges)");
    test_advanced_operators_step.dependOn(&run_test_advanced_operators.step);

    const test_for_loop_enhancements_step = b.step("test-for-loop-enhancements", "Run for loop enhancements tests (C-style, ranges, destructuring)");
    test_for_loop_enhancements_step.dependOn(&run_test_for_loop_enhancements.step);

    // Disabled - runtime test needs bytecode assembly helpers
    // const test_for_in_destructuring_step = b.step("test-for-in-destructuring",
    //         "Run for-in destructuring runtime tests");
    // test_for_in_destructuring_step.dependOn(&run_test_for_in_destructuring.step);

    const test_docgen_step = b.step("test-docgen", "Run documentation generator tests");
    test_docgen_step.dependOn(&run_test_docgen.step);

    const test_regex_step = b.step("test-regex", "Run regex library tests");
    test_regex_step.dependOn(&run_test_regex.step);
    test_regex_step.dependOn(&run_test_re_stdlib_regression.step);

    const test_utf8proc_step = b.step("test-utf8proc", "Run utf8proc-backed Unicode regression tests");
    if (use_utf8proc) {
        test_utf8proc_step.dependOn(&run_testStringUtf8proc.step);
    }

    const test_xxhash_step = b.step("test-xxhash", "Run xxHash stability unit tests");
    if (run_test_xxhash) |r| test_xxhash_step.dependOn(&r.step);

    const test_json_step = b.step("test-json", "Run JSON library tests");
    test_json_step.dependOn(&run_test_json.step);

    const test_xml_step = b.step("test-xml", "Run XML library tests");
    test_xml_step.dependOn(&run_test_xml.step);

    const test_http_step = b.step("test-http", "Run HTTP library tests");
    test_http_step.dependOn(&run_test_http.step);

    const test_http_regression_step = b.step("test-http-regression", "Run HTTP regression tests against a live VJ server");
    test_http_regression_step.dependOn(&run_test_http_regression.step);

    const test_db_step = b.step("test-db", "Run database library tests");
    if (run_test_db) |r| test_db_step.dependOn(&r.step);

    const test_db_spi_fixture_step = b.step("test-db-spi-fixture", "Run database SPI fixture tests (fictional out-of-tree driver)");
    if (run_test_db_spi_fixture) |r| test_db_spi_fixture_step.dependOn(&r.step);

    const test_testing_step = b.step("test-testing", "Run testing framework tests");
    test_testing_step.dependOn(&run_test_testing.step);

    const test_logging_step = b.step("test-logging", "Run logging library tests");
    test_logging_step.dependOn(&run_test_logging.step);

    const test_vj_logger_fallback_step = b.step("test-vj-logger-fallback", "Run vj_logger fallback facade tests");
    test_vj_logger_fallback_step.dependOn(&run_test_vj_logger_fallback.step);

    // Test Crypto Library
    const test_crypto_exe = b.addExecutable(.{
        .name = "test_crypto",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_crypto_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/stdlib/test_crypto.cpp",
        },

        .flags = cpp_flags,
    });

    test_crypto_exe.root_module.linkSystemLibrary("c++", .{});
    test_crypto_exe.root_module.link_libc = true;
    test_crypto_exe.root_module.addIncludePath(b.path("include"));
    test_crypto_exe.root_module.addIncludePath(b.path("tests"));
    compiler_core.linkThirdPartyCrypto(b, test_crypto_exe, target.result, cpp_flags, use_libsodium, .{});
    const run_test_crypto = b.addRunArtifact(test_crypto_exe);

    const test_crypto_step = b.step("test-crypto", "Run crypto library tests");
    test_crypto_step.dependOn(&run_test_crypto.step);

    // Test Path Library
    const test_path_exe = b.addExecutable(.{
        .name = "test_path",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });
    test_path_exe.root_module.addCSourceFiles(.{
        .files = &.{
            "tests/stdlib/test_path.cpp",
        },

        .flags = cpp_flags,
    });

    test_path_exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/path.cpp"), .flags = cpp_flags });
    test_path_exe.root_module.addCSourceFile(.{ .file = b.path("src/stdlib/path_legacy_interop.cpp"), .flags = cpp_flags });
    test_path_exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/dir.cpp"), .flags = cpp_flags });
    test_path_exe.root_module.addCSourceFile(.{ .file = b.path("src/runtime/dir_interop.cpp"), .flags = cpp_flags });
    // path.cpp owns the public filesystem API for this test. The platform
    // layer is still required for environment/home-directory access, but its
    // legacy duplicate filesystem definitions must not enter this target.
    compiler_core.addCompilerCorePlatformWithoutFilesystem(b, test_path_exe, cpp_flags);
    test_path_exe.root_module.linkSystemLibrary("c++", .{});
    test_path_exe.root_module.link_libc = true;
    test_path_exe.root_module.addIncludePath(b.path("include"));
    test_path_exe.root_module.addIncludePath(b.path("tests"));
    const run_test_path = b.addRunArtifact(test_path_exe);

    const test_path_step = b.step("test-path", "Run path library tests");
    test_path_step.dependOn(&run_test_path.step);
}
