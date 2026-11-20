# Makefile for vjlanguage
# Convenience wrapper around Zig build system

.PHONY: check-cpp20-source-residue check-cpp20-public-api-docs check-canonical-progress
.PHONY: check-vj-ga-module-score update-vj-ga-module-score
.PHONY: vjblog-native-full check-vjblog-split-native check-vjblog-native-artifact-startup check-vjblog-route-boundary-reason check-vjblog-health-typed-status-lowering check-vjblog-taxonomy-typed-row-lowering check-vjblog-nested-json-response-lowering check-vjblog-direct-response-array-lowering check-vj-startup-trace check-vj-native-feedback-trace-budget check-vj-native-feedback-trace-runtime check-vj-tier-accounting check-vj-portable-module-cache check-vj-component-tiers check-vj-http-representative-contract check-vj-http-async-route-dispatch check-vj-http-async-route-contract check-vj-http-middleware-contract check-vj-http-cutover check-vj-checked-package-invalidation check-vj-package-cycle-rejection
.PHONY: bench-vj-native-tier bench-vj-baseline-tier
.PHONY: check-vjblog-jwt-http check-vjblog-graceful-shutdown check-vjblog-schema-lifecycle check-vjblog-publish-worker check-vjblog-publish-worker-loop check-vjblog-host-effects check-server-core-dependency-boundary
.PHONY: check-vjblog-ga check-vjblog-ga-module check-vjblog-ga-list check-vjblog-ga-status

.PHONY: all build clean test test-vjfmt test-vj-editor-parity run help install format format-cpp format-cpp-check generate-compile-commands tidy-cpp tidy-cpp-fix-safe tidy-cpp-remove-unused-includes docs debug release examples coverage coverage-html coverage-clean wasm-check wasm-run wasm-clone check-links check-namespaces check-script-namespaces check-workflow-test-namespaces check-vj-language-complexity-budget check-vj-language-foundation-contract check-vj-build-entrypoints check-vj-live-build-ownership check-vj-component-product-owner vj-dev-resource-report vj-dev-resource-check vj-dev-resource-prune vj-dev-resource-throttle vj-dev-resource-maintain vj-dev-resource-docker-prune vj-dev-resource-schedule-install vj-dev-resource-schedule-uninstall vj-dev-resource-schedule-status loop-auto stage9-loop-auto stage9-loop-logs stage9-loop-events stage9-loop-status stage10-loop-auto stage10-loop-logs stage10-loop-events stage10-loop-status stage11-loop-auto stage11-loop-logs stage11-loop-events stage11-loop-status stage12_1-loop-auto stage12_1-loop-logs stage12_1-loop-events stage12_1-loop-status stage12_1-html-guardrail stage12_2-loop-auto stage12_2-loop-logs stage12_2-loop-events stage12_2-loop-status release-candidate-matrix check-release-candidate-build-matrix check-release-candidate-matrix-binaries check-release-package-channel-contract check-workflow-connector-effect-bridge check-workflow-connector-public-sdk check-vjblog-jwt-local check-vjblog-ga-local clean-vjblog-local check-docs-english

# Loop settings belong in `.env`. Command-line make vars still win:
#   make LOOP_MODEL=gpt-5.4 loop-auto
LOOP_MAKE_VARS := MODEL LOOP_STAGE LOOP_MODEL LOOP_FALLBACK_MODEL \
	LOOP_PAUSE_SECONDS LOOP_TURN_TIMEOUT_SECONDS LOOP_HEARTBEAT_SECONDS \
	LOOP_STALL_SECONDS LOOP_RETRY_SECONDS LOOP_FAILURE_BACKOFF_THRESHOLD \
	LOOP_FAILURE_BACKOFF_SECONDS LOOP_FAILURE_STOP_THRESHOLD \
	LOOP_COMPLETION_SIGNAL_THRESHOLD LOOP_COMPLETION_SIGNAL_TEXT \
	LOOP_PROMPT_FILE LOOP_STATE_FILE LOOP_SKILL_FILES LOOP_LOG_DIR \
	LOOP_LOG_CHECK_SCRIPT LOOP_RUNTIME_DIR_STAGE9 LOOP_RUNTIME_DIR_STAGE10 \
	LOOP_RUNTIME_DIR_STAGE11 LOOP_RUNTIME_DIR_STAGE12_1 LOOP_RUNTIME_DIR_STAGE12_2
$(foreach v,$(LOOP_MAKE_VARS),$(if $(filter command line environment,$(origin $(v))),$(eval export $(v))))
ZIG ?= zig
VJ_BUILD_TIMEOUT_SECONDS ?= 7200
# Admit a build only with 35 GiB free; stop its process group if free space
# falls below the 20 GiB reserve while it runs.
VJ_BUILD_MIN_FREE_KB ?= 36700160
VJ_BUILD_STOP_FREE_KB ?= 20971520
VJ_BUILD_NICE ?= 10
VJ_NATIVE_PIPELINE_JOBS ?= 4
VJ_BUILD = VJ_BUILD_TIMEOUT_SECONDS=$(VJ_BUILD_TIMEOUT_SECONDS) VJ_BUILD_MIN_FREE_KB=$(VJ_BUILD_MIN_FREE_KB) VJ_BUILD_STOP_FREE_KB=$(VJ_BUILD_STOP_FREE_KB) VJ_BUILD_NICE=$(VJ_BUILD_NICE) VJ_NATIVE_PIPELINE_JOBS=$(VJ_NATIVE_PIPELINE_JOBS) ./scripts/maintenance/vj_build.sh
# Build products are target/configuration-owned. Commands that consume a
# product require the caller to provide the exact namespace selected by Zig.
VJ_ARTIFACT_ROOT ?=
VJ_BIN = $(if $(VJ_ARTIFACT_ROOT),$(VJ_ARTIFACT_ROOT)/bin/vj,$(error VJ_ARTIFACT_ROOT is required for product-consuming make targets))
VJ_FMT = $(if $(VJ_ARTIFACT_ROOT),$(VJ_ARTIFACT_ROOT)/bin/vjfmt,$(error VJ_ARTIFACT_ROOT is required for product-consuming make targets))
VJ_LS = $(if $(VJ_ARTIFACT_ROOT),$(VJ_ARTIFACT_ROOT)/bin/vjls,$(error VJ_ARTIFACT_ROOT is required for product-consuming make targets))

# Default target
all: build

# Build the project (debug mode by default)
build:
	@echo "Building vjlanguage..."
	@$(VJ_BUILD)

# Build with debug symbols (explicit)
debug:
	@echo "Building vjlanguage in debug mode..."
	@$(VJ_BUILD) -Doptimize=Debug

# Build with optimizations
release:
	@echo "Building vjlanguage in release mode..."
	@$(VJ_BUILD) -Doptimize=ReleaseFast

# Build with release-safe (optimized + safety checks)
release-safe:
	@echo "Building vjlanguage in release-safe mode..."
	@$(VJ_BUILD) -Doptimize=ReleaseSafe

check-vj-http-retired-imports:
	@python3 scripts/checks/product/check_vj_http_retired_imports.py

check-vj-http-representative-contract:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/runtime/check_vj_http_representative_contract.sh

check-vj-http-async-route-dispatch:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/runtime/check_vj_runtime_http_async_route_dispatch.sh

check-vj-http-async-route-contract:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/runtime/check_vj_runtime_http_async_route_contract.sh

check-vj-http-middleware-contract:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/check_vj_http_middleware_contract.sh

check-vj-http-cutover:
	@$(MAKE) check-vj-http-retired-imports
	@$(MAKE) check-vj-http-representative-contract
	@$(MAKE) check-vj-http-async-route-dispatch
	@$(MAKE) check-vj-http-async-route-contract
	@$(MAKE) check-vj-http-middleware-contract

check-vj-component-product-owner:
	@python3 scripts/checks/product/check_vj_component_product_owner.py

check-vj-checked-package-invalidation:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/check_vj_checked_package_invalidation.sh

check-vj-package-cycle-rejection:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/check_vj_package_cycle_rejection.sh

# Verify the single one-point-per-module GA score and its source catalogs.
check-vj-ga-module-score:
	@python3 scripts/checks/product/check_vj_ga_module_score.py
	@python3 scripts/checks/product/check_vj_ga_remaining_modules.py

update-vj-ga-module-score:
	@python3 scripts/checks/product/check_vj_ga_module_score.py --refresh

# Kept as a command alias for existing build scripts; it uses the module ledger.
check-canonical-progress: check-vj-ga-module-score

# Cross-platform release builds
release-all:
	@echo "Building vjlanguage for all platforms..."
	@$(VJ_BUILD) release-all

release-candidate-matrix:
	@echo "Building the current validation-host candidate release matrix..."
	@$(VJ_BUILD) candidate-release-matrix
	# Canonical command: @$(ZIG) build candidate-release-matrix
	@if [ -n "$(VJ_CANDIDATE_DIRECT_ZIG)" ]; then $(ZIG) build candidate-release-matrix; fi

candidate-release-matrix-direct:
	@$(ZIG) build candidate-release-matrix

check-release-package-channel-contract:
	@python3 scripts/checks/release/check_release_package_channel_contract.py

release-linux:
	@echo "Building vjlanguage for Linux x86_64..."
	@$(VJ_BUILD) release-linux-x86_64

release-linux-arm:
	@echo "Building vjlanguage for Linux ARM64..."
	@$(VJ_BUILD) release-linux-aarch64

release-macos:
	@echo "Building vjlanguage for macOS x86_64..."
	@$(VJ_BUILD) release-macos-x86_64

release-macos-arm:
	@echo "Building vjlanguage for macOS ARM64..."
	@$(VJ_BUILD) release-macos-aarch64

# Show available cross-platform targets
platform-info:
	@$(VJ_BUILD) platform-info

# Build with sanitizers
sanitize:
	@echo "Building with sanitizers..."
	@$(VJ_BUILD) -Dsanitizers=true

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	@rm -rf zig-cache zig-out
	@rm -rf *.o *.a *.so

check-vj-build-entrypoints:
	@python3 scripts/checks/maintenance/check_vj_build_entrypoints.py

check-vj-live-build-ownership:
	@python3 scripts/checks/maintenance/check_vj_live_build_ownership.py

vj-dev-resource-report:
	@./scripts/maintenance/vj_dev_resource_guard.sh report

vj-dev-resource-check:
	@./scripts/maintenance/vj_dev_resource_guard.sh check

vj-dev-resource-prune:
	@./scripts/maintenance/vj_dev_resource_guard.sh prune

vj-dev-resource-throttle:
	@./scripts/maintenance/vj_dev_resource_guard.sh throttle

vj-dev-resource-maintain:
	@./scripts/maintenance/vj_dev_resource_guard.sh check
	@VJ_DEV_RESOURCE_QUIET=1 ./scripts/maintenance/vj_dev_resource_guard.sh prune
	@./scripts/maintenance/vj_dev_resource_guard.sh throttle
	@python3 scripts/checks/maintenance/check_vj_build_entrypoints.py

vj-dev-resource-docker-prune:
	@./scripts/maintenance/vj_dev_resource_guard.sh docker-prune

vj-dev-resource-schedule-install:
	@./scripts/maintenance/vj_dev_resource_schedule.sh install

vj-dev-resource-schedule-uninstall:
	@./scripts/maintenance/vj_dev_resource_schedule.sh uninstall

vj-dev-resource-schedule-status:
	@./scripts/maintenance/vj_dev_resource_schedule.sh status

# Run tests
test:
	@echo "Running default tests (formatter lane is opt-in; use make test-vjfmt when needed)..."
	@$(VJ_BUILD) test

# Formatter is an independent, opt-in verification lane. It is deliberately
# excluded from the default test aggregate and from product/runtime benchmarks.
test-vjfmt:
	@echo "Running vjfmt contract tests..."
	@$(VJ_BUILD) test-vjfmt

test-vj-editor-parity:
	@echo "Running vjls/vjfmt editor parity tests..."
	@$(VJ_BUILD) test-vj-editor-parity

# Run the main executable
run:
	@echo "Running vjlanguage..."
	@$(VJ_BUILD) run

# Run with arguments (use: make run-args ARGS="arg1 arg2")
run-args:
	@$(VJ_BUILD) run -- $(ARGS)

# Stage-specific loop launchers.
# `make loop-auto` reads LOOP_STAGE and the rest of LOOP_* from `.env`.
loop-auto:
	@./scripts/loop/loop-auto.sh

stage9-loop-auto:
	@./scripts/loop/stage9-loop-auto.sh

stage10-loop-auto:
	@./scripts/loop/stage10-loop-auto.sh

stage11-loop-auto:
	@./scripts/loop/stage11-loop-auto.sh

stage12_1-loop-auto:
	@./scripts/loop/stage12_1-loop-auto.sh

stage12_2-loop-auto:
	@./scripts/loop/stage12_2-loop-auto.sh

# Follow the most recent Stage 9 loop log
stage9-loop-logs:
	@./scripts/loop/stage9-loop-logs.sh

# Follow loop-level event alerts and failure streaks
stage9-loop-events:
	@./scripts/loop/stage9-loop-events.sh

# Show loop health summary
stage9-loop-status:
	@./scripts/loop/stage9-loop-status.sh

stage10-loop-events:
	@./scripts/loop/stage10-loop-events.sh

stage10-loop-status:
	@./scripts/loop/stage10-loop-status.sh

stage10-loop-logs:
	@./scripts/loop/stage10-loop-logs.sh

stage11-loop-events:
	@./scripts/loop/stage11-loop-events.sh

stage11-loop-status:
	@./scripts/loop/stage11-loop-status.sh

stage11-loop-logs:
	@./scripts/loop/stage11-loop-logs.sh

stage12_1-loop-events:
	@./scripts/loop/stage12_1-loop-events.sh

stage12_1-loop-status:
	@./scripts/loop/stage12_1-loop-status.sh

stage12_1-loop-logs:
	@./scripts/loop/stage12_1-loop-logs.sh

stage12_2-loop-events:
	@./scripts/loop/stage12_2-loop-events.sh

stage12_2-loop-status:
	@./scripts/loop/stage12_2-loop-status.sh

stage12_2-loop-logs:
	@./scripts/loop/stage12_2-loop-logs.sh

# Run Stage12.1 inline page/document HTML assembly guardrail check
stage12_1-html-guardrail:
	@python3 scripts/checks/stages/check_stage12_1_vjblog_html_guardrail.py

# Build examples
examples:
	@echo "Building examples..."
	@$(VJ_BUILD) examples

# Install to system (repo-dev helper only; helper preflight owns rebuild/prereq checks)
install:
	@echo "Installing repo-local vj helper to /usr/local/bin from this checkout..."
	@bash scripts/distribution/install.sh
	@echo "Not a public release installer; see docs/project/RELEASE.md#system-install-mode-decision"

# Install to user directory (repo-dev helper only; helper preflight owns rebuild/prereq checks)
install-user:
	@echo "Installing repo-local vj helper to ~/.local/bin from this checkout..."
	@bash scripts/distribution/install-local.sh
	@echo "Not a public release installer; see docs/project/RELEASE.md#local-user-install-mode-decision"

# Format Zig build scripts and Zig sources
format:
	@echo "Formatting Zig code..."
	@zig fmt build.zig src/

# Format project C++ (exclude vendor/ and third_party/)
format-cpp:
	@chmod +x scripts/quality/format-cpp.sh
	@./scripts/quality/format-cpp.sh

format-cpp-check:
	@chmod +x scripts/quality/format-cpp.sh
	@./scripts/quality/format-cpp.sh --check

generate-compile-commands:
	@python3 scripts/build/tooling/generate-compile-commands.py

tidy-cpp-remove-unused-includes:
	@python3 scripts/quality/tidy-cpp-remove-unused-includes.py

tidy-cpp:
	@chmod +x scripts/quality/tidy-cpp.sh
	@./scripts/quality/tidy-cpp.sh

tidy-cpp-fix-safe:
	@chmod +x scripts/quality/tidy-cpp-fix-safe.sh
	@if [ "$(ALL)" = "1" ]; then \
		if [ "$(INCLUDES)" = "1" ]; then \
			./scripts/quality/tidy-cpp-fix-safe.sh --all --includes; \
		else \
			./scripts/quality/tidy-cpp-fix-safe.sh --all; \
		fi; \
	else \
		if [ "$(INCLUDES)" = "1" ]; then \
			./scripts/quality/tidy-cpp-fix-safe.sh $(FILE) --includes; \
		else \
			./scripts/quality/tidy-cpp-fix-safe.sh $(FILE); \
		fi; \
	fi

tidy-cpp-quiet:
	@chmod +x scripts/quality/tidy-cpp.sh
	@./scripts/quality/tidy-cpp.sh --quiet

# Check format without modifying
format-check:
	@echo "Checking format..."
	@zig fmt --check build.zig src/

# Generate documentation
docs:
	@echo "Generating documentation..."
	@chmod +x tools/generate_docs.sh
	@./tools/generate_docs.sh

# Generate and open documentation
docs-open:
	@echo "Generating and opening documentation..."
	@chmod +x tools/generate_docs.sh
	@./tools/generate_docs.sh --open

# Clean generated documentation
docs-clean:
	@echo "Cleaning generated documentation..."
	@chmod +x tools/generate_docs.sh
	@./tools/generate_docs.sh --clean

# Check if Doxygen is installed
docs-check:
	@chmod +x tools/generate_docs.sh
	@./tools/generate_docs.sh --check
	@python3 scripts/checks/general/check_english_documentation.py

check-docs-english:
	@python3 scripts/checks/general/check_english_documentation.py

check-generated-surfaces:
	@python3 scripts/checks/general/check_generated_surface_policy.py

check-vj-language-value-type-boundary:
	@python3 scripts/checks/language/check_vj_language_value_type_boundary.py

check-vj-language-dynamic-boundary-tax:
	@python3 scripts/checks/language/check_vj_language_dynamic_boundary_tax.py

check-vj-language-type-composition-contract:
	@python3 scripts/checks/language/check_vj_language_type_composition_contract.py

check-vj-language-complexity-budget:
	@python3 scripts/checks/language/check_vj_language_complexity_budget.py

check-vj-language-foundation-contract:
	@python3 scripts/checks/language/check_vj_language_foundation_contract.py

check-vj-product-perf-gate:
	@python3 scripts/checks/language/check_vj_perf_regression_gate.py

check-vj-stage-four-server:
	@./scripts/checks/stages/check_vj_stage_four_server_clean_env.sh

check-vj-stage-four-server-concurrency-gc:
	@python3 scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_limits_contract.py
	@./scripts/checks/stages/check_vj_stage_four_server_concurrency_gc_vm_native.sh

check-vj-stage-four-game:
	@python3 scripts/checks/stages/check_vj_stage_four_game_fixture_requirements_contract.py
	@./scripts/checks/stages/check_vj_stage_four_game_product_vm_native.sh
	@python3 scripts/checks/stages/check_vj_stage_four_game_regression_contract.py

check-vj-stage-four-game-runtime:
	@python3 scripts/checks/stages/check_vj_stage_four_game_non_guarantees_contract.py
	@./scripts/checks/stages/check_vj_stage_four_game_runtime_boundaries_vm_native.sh

check-vj-stage-four-game-host:
	@python3 scripts/checks/stages/check_vj_stage_four_game_host_contracts_contract.py

check-vj-raylib-host:
	@./scripts/checks/language/check_vj_raylib_host.sh

check-vj-host-release-promotion:
	@python3 scripts/checks/language/check_vj_host_release_promotion_decision.py

check-vj-libuv-task-bridge:
	@./scripts/checks/language/check_vj_libuv_task_bridge.sh

check-vj-caf-mailbox-api:
	@./scripts/checks/language/check_vj_caf_mailbox_api.sh

check-vj-stage-four-tool:
	@python3 scripts/checks/stages/check_vj_stage_four_tool_fixture_requirements_contract.py
	@./scripts/checks/stages/check_vj_stage_four_tool_product_vm_native.sh
	@python3 scripts/checks/stages/check_vj_stage_four_tool_regression_contract.py

check-vj-stage-four-tool-cli:
	@python3 scripts/checks/stages/check_vj_stage_four_tool_cli_contract.py
	@./scripts/checks/stages/check_vj_stage_four_tool_cli_vm_native.sh

check-vj-stage-four-tool-acceptance:
	@./scripts/checks/stages/check_vj_stage_four_tool_vm_native_compare.sh
	@./scripts/checks/stages/check_vj_stage_four_tool_module_package.sh
	@./scripts/checks/stages/check_vj_stage_four_tool_clean_env.sh
	@python3 scripts/checks/stages/check_vj_stage_four_tool_parity_matrix_row.py

check-vj-stage-four-acceptance:
	@./scripts/checks/stages/check_vj_stage_four_acceptance.sh

check-vj-stage-five-cli-inventory:
	@python3 scripts/checks/stages/check_vj_stage_five_cli_inventory_contract.py
	@./scripts/checks/stages/check_vj_stage_five_cli_smoke.sh

check-vj-stage-five-clean-install:
	@./scripts/checks/stages/check_vj_stage_five_clean_install.sh

check-vj-stage-five-package-ecosystem:
	@./scripts/checks/stages/check_vj_stage_five_package_ecosystem.sh

check-vj-stage-five-product-docs:
	@python3 scripts/checks/stages/check_vj_stage_five_product_docs_contract.py

check-vj-stage-five-change-proposal-process:
	@python3 scripts/checks/stages/check_vj_stage_five_change_proposal_process_contract.py

check-vj-async-await:
	@./scripts/checks/language/concurrency/check_vj_async_await_vm_native.sh

check-vj-async-await-nodejs-semantics:
	@./scripts/checks/language/concurrency/check_vj_async_await_nodejs_semantics.sh

check-vj-event-loop-microtask:
	@./scripts/checks/language/concurrency/check_vj_event_loop_microtask.sh

check-vj-event-loop-nexttick:
	@./scripts/checks/language/concurrency/check_vj_event_loop_nexttick.sh

check-vj-event-loop-macrotask:
	@./scripts/checks/language/concurrency/check_vj_event_loop_macrotask.sh

check-vj-promise-p1:
	@./scripts/checks/language/concurrency/check_vj_promise_p1.sh

check-vj-promise-p2:
	@./scripts/checks/language/concurrency/check_vj_promise_p2.sh

check-vj-promise-p3:
	@./scripts/checks/language/concurrency/check_vj_promise_p3.sh

check-vj-promise-p4:
	@./scripts/checks/language/concurrency/check_vj_promise_p4.sh

check-vj-await-a1:
	@./scripts/checks/language/concurrency/check_vj_await_a1.sh

check-vj-await-a2-a3:
	@./scripts/checks/language/concurrency/check_vj_await_a2_a3.sh

check-vj-await-s1:
	@./scripts/checks/language/concurrency/check_vj_await_s1.sh

check-vj-await-h1-h2:
	@./scripts/checks/language/concurrency/check_vj_await_h1_h2.sh

check-vj-await-s2:
	@./scripts/checks/language/concurrency/check_vj_await_s2.sh

check-vj-async-await-nodejs-mechanism:
	@./scripts/checks/language/concurrency/check_vj_async_await_nodejs_mechanism.sh

check-vj-stdlib-layering-deferred-triage:
	@python3 scripts/checks/language/stdlib/check_vj_stdlib_layering_deferred_triage_contract.py
	@python3 scripts/checks/stages/check_vj_stage_two_coverage_deferred_matrix_contract.py

check-vj-database-driver-spi:
	@python3 scripts/checks/language/check_vj_database_driver_spi_contract.py

check-vj-database-ecosystem-docs:
	@python3 scripts/checks/language/check_vj_database_ecosystem_docs_contract.py

check-vj-std-args-exit:
	@./scripts/checks/language/stdlib/check_vj_std_args_exit.sh

check-vj-std-args-parse:
	@./scripts/checks/language/stdlib/check_vj_std_args_parse.sh

check-vj-std-task-close-on-cancel:
	@./scripts/checks/language/stdlib/check_vj_std_task_close_on_cancel.sh

check-vj-std-typed-for-in-library:
	@./scripts/checks/language/stdlib/check_vj_std_typed_for_in_library.sh

check-vj-cwave-followup:
	@python3 scripts/checks/language/check_vj_cwave_followup_contract.py

check-vj-std-log:
	@./scripts/checks/language/stdlib/check_vj_std_log.sh

check-vj-std-bytes:
	@./scripts/checks/language/stdlib/check_vj_std_bytes.sh

check-vj-std-fs-handles:
	@./scripts/checks/language/stdlib/check_vj_std_fs_handles.sh

check-vj-std-path-resolve-within:
	@./scripts/checks/language/stdlib/check_vj_std_path_resolve_within.sh

check-vj-std-math-prng:
	@./scripts/checks/language/stdlib/check_vj_std_math_prng.sh

check-vj-std-crypto-random-bytes:
	@./scripts/checks/language/stdlib/check_vj_std_crypto_random_bytes.sh

check-vj-std-db-pool-statement:
	@./scripts/checks/language/stdlib/check_vj_std_db_pool_statement.sh

check-vj-stage-five-compatibility-migration:
	@./scripts/checks/stages/check_vj_stage_five_compatibility_migration.sh

check-vj-stage-five-quality-gates:
	@./scripts/checks/stages/check_vj_stage_five_quality_gates.sh

check-vj-stage-five-acceptance:
	@./scripts/checks/stages/check_vj_stage_five_acceptance.sh

check-stage11-camelcase-whole-surface:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope stage11-whole-surface

check-stage11-camelcase-report:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope stage11-whole-surface --write-report scripts/loop_runtime/stage11/remaining-debt-report.json

check-stage11-temporary-exemptions:
	@python3 scripts/checks/stages/check_stage11_temporary_exemptions.py

check-stage11-camelcase-stdlib:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope stdlib

check-stage11-camelcase-vjblog:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope vjblog

check-stage11-camelcase-examples:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope examples

check-stage11-camelcase-canonical-tests:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope canonical-tests

check-stage11-camelcase-deferred-fixtures:
	@python3 scripts/checks/language/check_vj_camelcase.py --scope deferred-fixtures

check-stage11-camelcase-scopes:
	@$(MAKE) check-stage11-camelcase-stdlib
	@$(MAKE) check-stage11-camelcase-vjblog
	@$(MAKE) check-stage11-camelcase-examples
	@$(MAKE) check-stage11-camelcase-canonical-tests
	@$(MAKE) check-stage11-camelcase-deferred-fixtures

check-dual-track-ownership:
	@python3 scripts/checks/general/check_dual_track_ownership_policy.py

check-release-ga-naming-scope:
	@python3 scripts/checks/release/check_release_ga_naming_scope.py

check-release-ga-sanitizer-tests:
	@$(MAKE) check-release-candidate-test-build-gates
	@python3 scripts/checks/release/check_release_ga_sanitizer_tests.py

check-release-ga-release-build-matrix:
	@$(MAKE) check-release-candidate-build-matrix
	@$(VJ_BUILD) candidate-release-matrix
	@python3 scripts/checks/release/check_release_ga_release_build_matrix.py

check-release-ga-candidate-matrix-binaries:
	@$(MAKE) check-release-candidate-matrix-binaries
	@python3 scripts/checks/release/check_release_ga_candidate_matrix_binaries.py

check-release-ga-release-builds:
	@$(MAKE) check-release-ga-release-build-matrix
	@$(MAKE) check-release-ga-candidate-matrix-binaries
	@python3 scripts/checks/release/check_release_ga_release_builds.py

check-release-ga-package-manager-smoke:
	@$(MAKE) check-release-vjpm-candidate-smoke
	@python3 scripts/checks/release/check_release_ga_package_manager_smoke.py

check-release-ga-archive-evidence:
	@$(MAKE) check-release-core-tests-no-retry-masking
	@$(MAKE) check-release-ga-sanitizer-tests
	@$(MAKE) check-release-ga-release-builds
	@$(MAKE) check-release-ga-package-manager-smoke
	@$(MAKE) check-release-ga-install-onboarding
	@$(MAKE) check-release-ga-install-onboarding-command-order
	@$(MAKE) check-release-ga-realistic-app-flow
	@$(MAKE) check-release-ga-realistic-app-evidence-archive
	@python3 scripts/checks/release/check_release_ga_archive_evidence.py

check-release-ga-install-onboarding:
	@$(MAKE) check-release-candidate-clean-machine-onboarding
	@python3 scripts/checks/release/check_release_ga_install_onboarding.py

check-release-module-import-docs:
	@python3 scripts/checks/release/check_release_module_import_docs.py

check-release-module-accessor-policy:
	@python3 scripts/checks/release/check_release_module_accessor_policy.py

check-release-tutorial-onboarding-camelcase:
	@python3 scripts/checks/release/check_release_tutorial_onboarding_camelcase.py
	@for file in examples/tutorial/05Functions.vj examples/tutorial/08EnumsDemo.vj examples/tutorial/08EnumsMatch.vj examples/tutorial/08EnumsSimple.vj examples/tutorial/09ErrorHandling.vj; do \
		$(VJ_BUILD) vjc -- --check $$file; \
	done

check-release-demo-below-ga-lane:
	@python3 scripts/checks/release/check_release_demo_below_ga_lane.py

check-release-advanced-below-ga-lane:
	@python3 scripts/checks/release/check_release_advanced_below_ga_lane.py

check-release-remaining-snake-case-inventory:
	@python3 scripts/checks/release/check_release_remaining_snake_case_inventory.py

check-release-non-ga-snake-case-quarantine:
	@python3 scripts/checks/release/check_release_non_ga_snake_case_quarantine.py

check-release-calculator-demo-naming:
	@python3 scripts/checks/release/check_release_calculator_demo_naming.py

check-release-public-non-ga-snake-case-paths:
	@python3 scripts/checks/release/check_release_public_non_ga_snake_case_paths.py

check-release-archive-snake-case-docs:
	@python3 scripts/checks/release/check_release_archive_snake_case_docs.py

check-release-archive-snake-case-historical-labels:
	@python3 scripts/checks/release/check_release_archive_snake_case_historical_labels.py

check-stdlib-snake-case-inventory:
	@python3 scripts/checks/general/check_stdlib_snake_case_inventory.py

check-release-target-sources:
	@python3 scripts/checks/release/check_release_target_source_policy.py

check-release-build-target-source-audit:
	@$(MAKE) check-release-target-sources
	@$(MAKE) check-dev-target-sources
	@python3 scripts/checks/release/check_release_build_target_source_audit_policy.py

check-release-platform-matrix:
	@python3 scripts/checks/release/check_release_platform_matrix.py

check-release-target-inventory:
	@python3 scripts/checks/release/check_release_target_inventory.py

check-release-target-drivers:
	@python3 scripts/checks/release/check_release_target_driver_policy.py

check-release-target-verification:
	@python3 scripts/checks/release/check_release_target_verification_policy.py

check-release-support-tiers:
	@python3 scripts/checks/release/check_release_support_tier_policy.py

check-release-supported-build-matrix:
	@$(MAKE) check-release-target-inventory
	@$(MAKE) check-release-target-drivers
	@$(MAKE) check-release-platform-matrix
	@$(MAKE) check-release-target-verification
	@$(MAKE) check-release-support-tiers
	@python3 scripts/checks/release/check_release_supported_build_matrix_policy.py

check-release-verification-provenance:
	@$(MAKE) check-release-target-verification
	@$(MAKE) check-release-support-tiers
	@$(MAKE) check-release-reproducibility
	@python3 scripts/checks/release/check_release_verification_provenance_policy.py

check-release-artifact-layout:
	@python3 scripts/checks/release/check_release_artifact_layout_policy.py

check-release-artifact-contract:
	@$(MAKE) check-release-artifact-layout
	@$(MAKE) check-release-install-binary-inventory
	@$(MAKE) check-release-aux-tools-public-install-contract
	@$(MAKE) check-release-aux-tools-stage9-disposition
	@$(MAKE) check-release-artifact-bundle-repeatability
	@$(MAKE) check-release-archive-naming
	@$(MAKE) check-release-checksum-manifest
	@python3 scripts/checks/release/check_release_artifact_contract_policy.py

check-release-archive-naming:
	@python3 scripts/checks/release/check_release_archive_naming_policy.py

check-release-bundle-layout:
	@python3 scripts/checks/release/check_release_bundle_layout_policy.py

check-release-checksum-manifest:
	@python3 scripts/checks/release/check_release_checksum_manifest_policy.py

check-release-reproducibility:
	@python3 scripts/checks/release/check_release_reproducibility_policy.py

check-release-host-prerequisites:
	@python3 scripts/checks/release/check_release_host_prerequisites_policy.py

check-release-smoke-version:
	@python3 scripts/checks/release/check_release_smoke_version_policy.py

check-release-smoke-hello-world:
	@python3 scripts/checks/release/check_release_smoke_hello_world_policy.py

check-release-smoke-basic-module-import:
	@python3 scripts/checks/release/check_release_smoke_basic_module_import_policy.py

check-release-shipped-artifact-smoke:
	@python3 scripts/checks/release/check_release_shipped_artifact_smoke_policy.py
	@$(MAKE) check-release-smoke-version
	@$(MAKE) check-release-smoke-hello-world
	@$(MAKE) check-release-smoke-basic-module-import

check-release-default-script-run:
	@python3 scripts/checks/release/check_release_default_script_run_policy.py

check-release-vj-cli-contract:
	@python3 scripts/checks/release/check_release_vj_cli_contract.py

check-release-default-dev-loop:
	@python3 scripts/checks/release/check_release_default_dev_loop_policy.py

check-release-default-benchmark:
	@python3 scripts/checks/release/check_release_default_benchmark_policy.py

check-release-default-execution-paths:
	@python3 scripts/checks/release/check_release_default_execution_paths_policy.py

check-release-cli-build-performance-claims:
	@python3 scripts/checks/release/check_release_cli_build_performance_policy.py

check-release-runtime-stdlib-performance-claims:
	@python3 scripts/checks/release/check_release_runtime_stdlib_performance_policy.py

check-release-performance-baseline-targets:
	@python3 scripts/checks/release/check_release_performance_baseline_targets_policy.py

check-release-cpp20-migration-comparisons:
	@python3 scripts/checks/release/check_release_cpp20_migration_comparisons_policy.py

check-cpp20-public-headers:
	@python3 scripts/checks/migration/check_cpp20_public_headers.py

check-cpp20-public-api-docs:
	@python3 scripts/checks/migration/check_cpp20_public_api_docs.py

check-cpp20-source-residue:
	@python3 scripts/checks/migration/check_cpp20_source_residue.py

check-cpp20-obsolete-artifacts:
	@python3 scripts/checks/migration/check_cpp20_obsolete_artifacts.py

check-release-representative-benchmark-suites:
	@$(MAKE) check-release-cli-benchmark-suite
	@$(MAKE) check-release-module-benchmark-suite
	@$(MAKE) check-release-json-benchmark-suite
	@python3 scripts/checks/release/check_release_representative_benchmark_suites_policy.py

check-release-readme-maturity:
	@python3 scripts/checks/release/check_release_readme_maturity.py

check-release-faq-maturity:
	@python3 scripts/checks/release/check_release_faq_maturity.py

check-release-current-state:
	@python3 scripts/checks/release/check_release_current_state_policy.py

check-release-stage-overview-maturity:
	@python3 scripts/checks/release/check_release_stage_overview_maturity.py

check-release-readiness-owner:
	@python3 scripts/checks/release/check_release_readiness_owner.py

check-release-readiness-summary:
	@python3 scripts/checks/release/check_release_readiness_summary.py

check-release-readiness-doc-status:
	@python3 scripts/checks/release/check_release_readiness_doc_status.py

check-release-doc-truth-source-status:
	@python3 scripts/checks/release/check_release_doc_truth_source_status.py

check-release-archive-reference-doc-status:
	@python3 scripts/checks/release/check_release_archive_reference_doc_status.py

check-release-source-of-truth:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-readiness-owner
	@$(MAKE) check-release-readiness-summary
	@$(MAKE) check-release-readiness-doc-status
	@$(MAKE) check-release-doc-truth-source-status
	@$(MAKE) check-release-archive-reference-doc-status
	@python3 scripts/checks/release/check_release_source_of_truth_policy.py

check-release-public-doc-maturity-policy:
	@python3 scripts/checks/release/check_release_public_doc_maturity_policy.py

check-release-public-doc-maturity:
	@$(MAKE) check-release-readme-maturity
	@$(MAKE) check-release-faq-maturity
	@$(MAKE) check-release-changelog-notes-maturity
	@python3 scripts/checks/release/check_release_public_doc_maturity_policy.py

check-release-ga-maturity-contradictions-policy:
	@python3 scripts/checks/release/check_release_ga_maturity_contradictions_policy.py

check-release-ga-maturity-contradictions:
	@$(MAKE) check-release-public-doc-maturity
	@$(MAKE) check-release-version-consistency
	@python3 scripts/checks/release/check_release_ga_maturity_contradictions_policy.py

check-release-public-doc-release-story-policy:
	@python3 scripts/checks/release/check_release_public_doc_release_story_policy.py

check-release-public-doc-release-story:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-public-doc-maturity
	@$(MAKE) check-release-version-consistency
	@python3 scripts/checks/release/check_release_public_doc_release_story_policy.py

check-release-readme-faq-stage-entrypoints-policy:
	@python3 scripts/checks/release/check_release_readme_faq_stage_entrypoints_policy.py

check-release-readme-faq-stage-entrypoints:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-readme-maturity
	@$(MAKE) check-release-faq-maturity
	@$(MAKE) check-release-stage-overview-maturity
	@$(MAKE) check-release-doc-truth-source-status
	@python3 scripts/checks/release/check_release_readme_faq_stage_entrypoints_policy.py

check-release-readme-final-candidate-maturity:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-readme-maturity
	@$(MAKE) check-release-public-train-naming
	@$(MAKE) check-release-doc-truth-source-status
	@python3 scripts/checks/release/check_release_readme_final_candidate_maturity.py

check-release-stage-readme-final-candidate-maturity:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-stage-overview-maturity
	@$(MAKE) check-release-public-train-naming
	@$(MAKE) check-release-doc-truth-source-status
	@python3 scripts/checks/release/check_release_stage_readme_final_candidate_maturity.py

check-release-final-candidate-status-docs:
	@$(MAKE) check-release-readme-final-candidate-maturity
	@$(MAKE) check-release-stage-readme-final-candidate-maturity
	@python3 scripts/checks/release/check_release_final_candidate_status_docs.py

check-release-final-candidate-cli-driver-docs:
	@$(MAKE) check-release-target-drivers
	@python3 scripts/checks/release/check_release_final_candidate_cli_driver_docs.py

check-release-final-candidate-cli-exceptions:
	@$(MAKE) check-dual-track-ownership
	@python3 scripts/checks/release/check_release_final_candidate_cli_exceptions.py

check-release-final-candidate-non-release-tool-entrypoints:
	@$(MAKE) check-release-aux-tools
	@$(MAKE) check-release-install-binary-inventory
	@$(MAKE) check-release-aux-tools-stage9-disposition
	@python3 scripts/checks/release/check_release_final_candidate_non_release_tool_entrypoints.py

check-release-final-candidate-cli-driver-truth:
	@$(MAKE) check-release-final-candidate-cli-driver-docs
	@$(MAKE) check-release-final-candidate-cli-exceptions
	@$(MAKE) check-release-final-candidate-non-release-tool-entrypoints
	@python3 scripts/checks/release/check_release_final_candidate_cli_driver_truth.py

check-release-stage-queue-release-story-policy:
	@python3 scripts/checks/release/check_release_stage_queue_release_story_policy.py

check-release-stage-queue-release-story:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-public-maturity-wording
	@$(MAKE) check-release-readme-faq-stage-entrypoints
	@python3 scripts/checks/release/check_release_stage_queue_release_story_policy.py

check-release-documentation-maturity-entrypoints-policy:
	@python3 scripts/checks/release/check_release_documentation_maturity_entrypoints.py

check-release-documentation-maturity-entrypoints:
	@$(MAKE) check-release-readme-faq-stage-entrypoints
	@$(MAKE) check-release-final-candidate-status-docs
	@$(MAKE) check-release-stage-queue-release-story
	@python3 scripts/checks/release/check_release_documentation_maturity_entrypoints.py

check-release-framework-changelog-release-governance-maturity-policy:
	@python3 scripts/checks/release/check_release_framework_changelog_release_governance_maturity.py

check-release-framework-changelog-release-governance-maturity:
	@$(MAKE) check-release-changelog-notes-maturity
	@$(MAKE) check-release-public-maturity-wording
	@python3 scripts/checks/release/check_release_framework_changelog_release_governance_maturity.py

check-release-public-maturity-wording-policy:
	@python3 scripts/checks/release/check_release_public_maturity_wording_policy.py

check-release-public-maturity-wording:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-public-doc-maturity
	@$(MAKE) check-release-maturity-terms
	@python3 scripts/checks/release/check_release_public_maturity_wording_policy.py

check-release-stage7-certification-boundary:
	@python3 scripts/checks/release/check_release_stage7_certification_boundary.py

check-release-stage7-truth-source-link:
	@python3 scripts/checks/release/check_release_stage7_truth_source_link.py

check-release-stage7-certification-story:
	@$(MAKE) check-release-stage7-certification-boundary
	@$(MAKE) check-release-stage7-truth-source-link
	@python3 scripts/checks/release/check_release_stage7_certification_story_policy.py

check-release-stage7-gate-inventory:
	@python3 scripts/checks/release/check_release_stage7_gate_inventory.py

check-release-stage7-gate-mapping:
	@python3 scripts/checks/release/check_release_stage7_gate_mapping.py

check-release-stage7-wording-retirement:
	@python3 scripts/checks/release/check_release_stage7_wording_retirement.py

check-release-stage7-gate-carry-forward:
	@$(MAKE) check-release-stage7-gate-inventory
	@$(MAKE) check-release-stage7-gate-mapping
	@$(MAKE) check-release-stage7-wording-retirement
	@python3 scripts/checks/release/check_release_stage7_gate_carry_forward.py

check-release-scoped-ga-tracker:
	@python3 scripts/checks/release/check_release_scoped_ga_tracker.py

check-release-no-open-p0-p1-release-blockers:
	@$(MAKE) check-release-scoped-ga-tracker
	@python3 scripts/checks/release/check_release_no_open_p0_p1_release_blockers.py

check-release-non-scoped-blocker-exclusions:
	@$(MAKE) check-release-vjpm-ga-blocked-without-public-registry
	@python3 scripts/checks/release/check_release_non_scoped_blocker_exclusions.py

check-release-flake-policy:
	@python3 scripts/checks/release/check_release_flake_policy.py

check-release-workaround-scope:
	@python3 scripts/checks/release/check_release_workaround_scope.py

check-release-final-candidate-stdlib-workaround-free:
	@python3 scripts/checks/release/check_release_final_candidate_stdlib_workaround_free.py

check-release-final-candidate-retained-workaround-notes:
	@python3 scripts/checks/release/check_release_final_candidate_retained_workaround_notes.py

check-release-final-candidate-stdlib-workaround-truth:
	@$(MAKE) check-release-final-candidate-stdlib-workaround-free
	@$(MAKE) check-release-final-candidate-retained-workaround-notes
	@python3 scripts/checks/release/check_release_final_candidate_stdlib_workaround_truth.py

check-release-no-product-owned-stdlib-workaround:
	@$(MAKE) check-release-workaround-scope
	@$(MAKE) check-release-final-candidate-stdlib-workaround-free
	@$(MAKE) check-release-final-candidate-retained-workaround-notes
	@python3 scripts/checks/release/check_release_no_product_owned_stdlib_workaround.py

check-release-changelog-notes-maturity:
	@python3 scripts/checks/release/check_release_changelog_notes_maturity.py

check-release-changelog-unreleased:
	@python3 scripts/checks/release/check_release_changelog_unreleased.py

check-release-changelog-structure-credible:
	@$(MAKE) check-release-changelog-notes-maturity
	@$(MAKE) check-release-changelog-unreleased
	@python3 scripts/checks/release/check_release_changelog_structure_credible.py

check-release-maturity-terms:
	@python3 scripts/checks/release/check_release_maturity_terms.py

check-release-train-order:
	@python3 scripts/checks/release/check_release_train_order.py

check-release-stage-entry-criteria:
	@python3 scripts/checks/release/check_release_stage_entry_criteria.py

check-release-stage-exit-criteria:
	@python3 scripts/checks/release/check_release_stage_exit_criteria.py

check-release-alpha-stage:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-train-order
	@$(MAKE) check-release-stage-entry-criteria
	@$(MAKE) check-release-stage-exit-criteria
	@python3 scripts/checks/release/check_release_alpha_stage_policy.py

check-release-beta-stage:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-train-order
	@$(MAKE) check-release-active-version-series
	@$(MAKE) check-release-stage-entry-criteria
	@$(MAKE) check-release-stage-exit-criteria
	@$(MAKE) check-release-stage-evidence-bundle
	@$(MAKE) check-release-beta-branch-policy
	@python3 scripts/checks/release/check_release_beta_stage_policy.py

check-release-rc-stage:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-train-order
	@$(MAKE) check-release-active-version-series
	@$(MAKE) check-release-stage-entry-criteria
	@$(MAKE) check-release-stage-exit-criteria
	@$(MAKE) check-release-stage-evidence-bundle
	@$(MAKE) check-release-rc-branch-policy
	@python3 scripts/checks/release/check_release_rc_stage_policy.py

check-release-ga-stage:
	@$(MAKE) check-release-current-state
	@$(MAKE) check-release-train-order
	@$(MAKE) check-release-active-version-series
	@$(MAKE) check-release-stage-entry-criteria
	@$(MAKE) check-release-stage-exit-criteria
	@$(MAKE) check-release-stage-evidence-bundle
	@$(MAKE) check-release-ga-branch-tag-policy
	@python3 scripts/checks/release/check_release_ga_stage_policy.py

check-release-stage-evidence-bundle:
	@python3 scripts/checks/release/check_release_stage_evidence_bundle.py

check-release-stage-governance:
	@$(MAKE) check-release-stage-entry-criteria
	@$(MAKE) check-release-stage-exit-criteria
	@$(MAKE) check-release-stage-evidence-bundle
	@python3 scripts/checks/release/check_release_stage_governance_policy.py

check-release-beta-branch-policy:
	@python3 scripts/checks/release/check_release_beta_branch_policy.py

check-release-rc-branch-policy:
	@python3 scripts/checks/release/check_release_rc_branch_policy.py

check-release-ga-branch-tag-policy:
	@python3 scripts/checks/release/check_release_ga_branch_tag_policy.py

check-release-candidate-branch-tag-procedure:
	@python3 scripts/checks/release/check_release_candidate_branch_tag_procedure.py

check-release-candidate-evidence-bundle:
	@python3 scripts/checks/release/check_release_candidate_evidence_bundle.py

check-release-candidate-evidence-archive-location:
	@$(MAKE) check-release-candidate-evidence-bundle
	@python3 scripts/checks/release/check_release_candidate_evidence_archive_location.py

check-release-candidate-evidence-archive-contents:
	@$(MAKE) check-release-candidate-evidence-bundle
	@python3 scripts/checks/release/check_release_candidate_evidence_archive_contents.py

check-release-candidate-realistic-app-flow:
	@python3 scripts/checks/release/check_release_candidate_realistic_app_flow.py

check-release-ga-realistic-app-flow:
	@$(MAKE) check-release-candidate-realistic-app-flow
	@python3 scripts/checks/release/check_release_ga_realistic_app_flow.py

check-release-ga-realistic-app-evidence-archive:
	@$(MAKE) check-release-candidate-realistic-app-flow
	@$(MAKE) check-release-candidate-evidence-archive-contents
	@python3 scripts/checks/release/check_release_ga_realistic_app_evidence_archive.py

check-release-stage-allowed-breakage:
	@python3 scripts/checks/release/check_release_stage_allowed_breakage.py

check-release-stage-stable-surfaces:
	@python3 scripts/checks/release/check_release_stage_stable_surfaces.py

check-release-stage-prerelease-stability:
	@$(MAKE) check-release-stage-allowed-breakage
	@$(MAKE) check-release-stage-stable-surfaces
	@python3 scripts/checks/release/check_release_stage_prerelease_stability_policy.py

check-release-stage-explicitness:
	@$(MAKE) check-release-train-order
	@$(MAKE) check-release-stage-governance
	@$(MAKE) check-release-stage-prerelease-stability
	@python3 scripts/checks/release/check_release_stage_explicitness.py

check-release-surface-compatibility-promises:
	@$(MAKE) check-release-stage-prerelease-stability
	@$(MAKE) check-release-prep-compatibility-artifact-readiness
	@python3 scripts/checks/release/check_release_surface_compatibility_promises.py

check-release-public-train-naming:
	@python3 scripts/checks/release/check_release_public_train_naming.py

check-release-active-version-series:
	@python3 scripts/checks/release/check_release_active_version_series.py

check-release-subsystem-maturity-inventory:
	@python3 scripts/checks/release/check_release_subsystem_maturity_inventory.py

check-release-public-doc-link-inventory:
	@python3 scripts/checks/release/check_release_public_doc_link_inventory.py

check-release-compile-latency-baseline:
	@python3 scripts/checks/release/check_release_compile_latency_baseline_policy.py

check-release-compile-latency-comparison:
	@python3 scripts/checks/release/check_release_compile_latency_comparison.py

check-release-runtime-throughput-baseline:
	@python3 scripts/checks/release/check_release_runtime_throughput_baseline_policy.py

check-release-runtime-throughput-comparison:
	@python3 scripts/checks/release/check_release_runtime_throughput_comparison.py

check-release-runtime-startup-baseline:
	@python3 scripts/checks/release/check_release_runtime_startup_baseline_policy.py

check-release-runtime-startup-comparison:
	@python3 scripts/checks/release/check_release_runtime_startup_comparison.py

check-release-memory-usage-baseline:
	@python3 scripts/checks/release/check_release_memory_usage_baseline_policy.py

check-release-memory-usage-comparison:
	@python3 scripts/checks/release/check_release_memory_usage_comparison.py

check-release-benchmark-evidence-archive:
	@python3 scripts/checks/release/check_release_benchmark_evidence_archive_policy.py

check-release-public-performance-claims-map:
	@python3 scripts/checks/release/check_release_public_performance_claims_map.py

check-release-competitiveness-claims:
	@python3 scripts/checks/release/check_release_competitiveness_claims.py

check-release-performance-thresholds:
	@python3 scripts/checks/release/check_release_performance_threshold_policy.py

check-release-performance-requirements-boundary:
	@python3 scripts/checks/release/check_release_performance_requirements_boundary.py

check-release-default-deployment:
	@python3 scripts/checks/release/check_release_default_deployment_policy.py

check-release-validation-sequence:
	@python3 scripts/checks/release/check_release_validation_sequence.py

check-release-aux-tools:
	@python3 scripts/checks/release/check_release_aux_tools_policy.py

check-release-aux-tools-install-lane:
	@python3 scripts/checks/release/check_release_aux_tools_install_lane.py

check-release-aux-tools-stage9-disposition:
	@python3 scripts/checks/release/check_release_aux_tools_stage9_disposition.py

check-release-vjc-tool-contract:
	@python3 scripts/checks/release/check_release_vjc_tool_contract.py

check-release-vjbuild-tool-contract:
	@python3 scripts/checks/release/check_release_vjbuild_tool_contract.py

check-release-vjfmt-tool-contract:
	@python3 scripts/checks/release/check_release_vjfmt_tool_contract.py

check-vjfmt-grammar-coverage:
	@python3 scripts/checks/language/check_vjfmt_grammar_coverage.py $(VJ_BIN) $(VJ_FMT)

check-vjfmt-grammar-combinations:
	@python3 scripts/checks/language/check_vjfmt_grammar_combinations.py $(VJ_BIN) $(VJ_FMT)

check-vjls-capability-closure:
	@python3 scripts/checks/editor/check_vjls_capability_closure.py $(VJ_LS) $(VJ_FMT)

check-release-vjpm-tool-contract:
	@python3 scripts/checks/release/check_release_vjpm_tool_contract.py

check-release-vjdoc-tool-contract:
	@python3 scripts/checks/release/check_release_vjdoc_tool_contract.py

check-release-install-binary-inventory:
	@python3 scripts/checks/release/check_release_install_binary_inventory_policy.py

check-release-public-install-surface:
	@$(MAKE) check-release-unpack-and-run
	@$(MAKE) check-release-install-binary-inventory
	@$(MAKE) check-release-package-manager-install
	@$(MAKE) check-release-shipped-artifact-smoke
	@$(MAKE) check-release-validation-sequence
	@python3 scripts/checks/release/check_release_public_install_surface_policy.py

check-release-artifact-bundle-repeatability:
	@python3 scripts/checks/release/check_release_artifact_bundle_repeatability_policy.py
	@$(MAKE) check-release-install-binary-inventory
	@$(MAKE) check-release-bundle-layout
	@$(MAKE) check-release-aux-tools-public-install-contract
	@$(MAKE) check-release-aux-tools-stage9-disposition

check-release-aux-tools-public-install-contract:
	@python3 scripts/checks/release/check_release_aux_tools_public_install_contract_policy.py

check-release-aux-tools-default-location:
	@python3 scripts/checks/release/check_release_aux_tools_default_location_policy.py

check-release-aux-tools-install-discovery:
	@$(MAKE) check-release-aux-tools-public-install-contract
	@$(MAKE) check-release-aux-tools-default-location
	@python3 scripts/checks/release/check_release_aux_tools_install_discovery_policy.py

check-release-aux-tool-discoverability:
	@$(MAKE) check-release-aux-tools-public-install-contract
	@$(MAKE) check-release-aux-tools-stage9-disposition
	@$(MAKE) check-release-aux-tools-default-location
	@$(MAKE) check-release-aux-tools-install-lane
	@$(MAKE) check-release-vjc-tool-contract
	@$(MAKE) check-release-vjpm-tool-contract
	@$(MAKE) check-release-vjbuild-tool-contract
	@$(MAKE) check-release-vjfmt-tool-contract
	@$(MAKE) check-release-vjdoc-tool-contract
	@python3 scripts/checks/release/check_release_aux_tool_discoverability_policy.py

check-release-local-user-install:
	@python3 scripts/checks/release/check_release_local_user_install_policy.py

check-release-system-install:
	@python3 scripts/checks/release/check_release_system_install_policy.py

check-release-unpack-and-run:
	@python3 scripts/checks/release/check_release_unpack_and_run_policy.py

check-release-candidate-clean-machine-onboarding:
	@python3 scripts/checks/release/check_release_candidate_clean_machine_onboarding.py

check-release-ga-install-onboarding-command-order:
	@$(MAKE) check-release-candidate-clean-machine-onboarding
	@python3 scripts/checks/release/check_release_ga_install_onboarding_command_order.py

check-release-public-install-upgrade-version-changelog:
	@$(MAKE) check-release-public-install-surface
	@$(MAKE) check-release-install-modes
	@$(MAKE) check-release-candidate-clean-machine-onboarding
	@$(MAKE) check-release-prior-prerelease-upgrade
	@$(MAKE) check-release-version-source-truth
	@$(MAKE) check-release-version-consistency
	@$(MAKE) check-release-changelog-structure-credible
	@python3 scripts/checks/release/check_release_public_install_upgrade_version_changelog.py

check-release-package-manager-install:
	@python3 scripts/checks/release/check_release_package_manager_install_policy.py

check-release-install-modes:
	@$(MAKE) check-release-local-user-install
	@$(MAKE) check-release-system-install
	@$(MAKE) check-release-unpack-and-run
	@$(MAKE) check-release-package-manager-install
	@python3 scripts/checks/release/check_release_install_modes_policy.py

check-release-no-rerun-failure-classification:
	@python3 scripts/checks/release/check_release_no_rerun_failure_classification.py

check-release-vjpm-interim-story:
	@python3 scripts/checks/release/check_release_vjpm_interim_story.py

check-release-vjpm-ga-decision:
	@python3 scripts/checks/release/check_release_vjpm_ga_decision.py

check-release-vjpm-ga-blocked-without-public-registry:
	@python3 scripts/checks/release/check_release_vjpm_ga_blocked_without_public_registry.py

check-release-vjpm-no-public-registry-strategy:
	@$(MAKE) check-release-vjpm-interim-story
	@$(MAKE) check-release-vjpm-ga-blocked-without-public-registry
	@python3 scripts/checks/release/check_release_vjpm_no_public_registry_strategy.py

check-release-vjpm-registry-e2e-split:
	@$(VJ_BUILD) test-vjpm
	@python3 scripts/checks/release/check_release_vjpm_registry_e2e_split.py

check-release-vjpm-candidate-smoke:
	@python3 scripts/checks/release/check_release_vjpm_candidate_smoke.py

check-release-vjpm-first-install-lockfile:
	@python3 scripts/checks/release/check_release_vjpm_first_install_lockfile.py

check-release-vjpm-reinstall-lockfile:
	@python3 scripts/checks/release/check_release_vjpm_reinstall_lockfile.py

check-release-vjpm-frozen-contract:
	@python3 scripts/checks/release/check_release_vjpm_frozen_contract.py

check-release-vjpm-frozen-clean-env:
	@python3 scripts/checks/release/check_release_vjpm_frozen_clean_env.py

check-release-vjpm-stdlib-package-api-semver:
	@python3 scripts/checks/release/check_release_vjpm_stdlib_package_api_semver.py

check-release-vjpm-manifest-lockfile-semver:
	@python3 scripts/checks/release/check_release_vjpm_manifest_lockfile_semver.py

check-release-vjpm-cli-semver:
	@python3 scripts/checks/release/check_release_vjpm_cli_semver.py

check-release-vjpm-lockfile-reproducibility:
	@python3 scripts/checks/release/check_release_vjpm_lockfile_reproducibility.py

check-release-vjpm-core-lifecycle:
	@python3 scripts/checks/release/check_release_vjpm_core_lifecycle.py
	@$(VJ_BUILD) test-vjpm

check-release-vjpm-local-path-source:
	@python3 scripts/checks/release/check_release_vjpm_local_path_source.py

check-release-vjpm-remote-source:
	@python3 scripts/checks/release/check_release_vjpm_remote_source.py

check-release-vjpm-private-source-auth:
	@python3 scripts/checks/release/check_release_vjpm_private_source_auth.py

check-release-vjpm-source-contract:
	@python3 scripts/checks/release/check_release_vjpm_source_contract.py

check-release-vjpm-publish-classification:
	@python3 scripts/checks/release/check_release_vjpm_publish_classification.py

check-release-vjpm-search-info-classification:
	@python3 scripts/checks/release/check_release_vjpm_search_info_classification.py

check-release-vjpm-outdated-audit-cache-classification:
	@python3 scripts/checks/release/check_release_vjpm_outdated_audit_cache_classification.py

check-release-vjpm-remaining-ga-required-commands:
	@python3 scripts/checks/release/check_release_vjpm_remaining_ga_required_commands.py

check-release-vjpm-truth-surface:
	@python3 scripts/checks/release/check_release_vjpm_truth_surface.py
	@$(MAKE) check-release-vjpm-command-surface
	@$(MAKE) check-release-vjpm-support-tiers
	@$(MAKE) check-release-vjpm-ga-decision
	@$(MAKE) check-release-vjpm-local-path-source
	@$(MAKE) check-release-vjpm-source-contract
	@$(MAKE) check-release-vjpm-publish-classification
	@$(MAKE) check-release-vjpm-search-info-classification
	@$(MAKE) check-release-vjpm-outdated-audit-cache-classification
	@$(MAKE) check-release-vjpm-remaining-ga-required-commands
	@$(MAKE) check-release-vjpm-unshipped-ecosystem

check-release-vjpm-command-surface:
	@python3 scripts/checks/release/check_release_vjpm_command_surface.py

check-release-vjpm-command-coverage-inventory:
	@python3 scripts/checks/release/check_release_vjpm_command_coverage_inventory.py
	@$(MAKE) check-release-vjpm-support-tiers

check-release-vjpm-smoke-coverage-inventory:
	@python3 scripts/checks/release/check_release_vjpm_smoke_coverage_inventory.py
	@$(MAKE) check-release-aux-tool-version-identity

check-release-vjpm-alias-option-inventory:
	@python3 scripts/checks/release/check_release_vjpm_alias_option_inventory.py
	@$(MAKE) check-release-vjpm-command-surface

check-release-vjpm-placeholder-inventory:
	@python3 scripts/checks/release/check_release_vjpm_placeholder_inventory.py
	@$(MAKE) check-release-vjpm-command-surface
	@$(MAKE) check-release-vjpm-unshipped-ecosystem

check-release-vjpm-inventory-truth:
	@$(MAKE) check-release-vjpm-command-coverage-inventory
	@$(MAKE) check-release-vjpm-smoke-coverage-inventory
	@$(MAKE) check-release-vjpm-alias-option-inventory
	@$(MAKE) check-release-vjpm-placeholder-inventory
	@python3 scripts/checks/release/check_release_vjpm_inventory_truth.py

check-release-vjpm-unshipped-ecosystem:
	@python3 scripts/checks/release/check_release_vjpm_unshipped_ecosystem.py

check-release-vjpm-support-tiers:
	@python3 scripts/checks/release/check_release_vjpm_support_tiers.py

check-release-uninstall-steps:
	@python3 scripts/checks/release/check_release_uninstall_steps_policy.py

check-release-upgrade-replacement:
	@python3 scripts/checks/release/check_release_upgrade_replacement_policy.py

check-release-prerelease-leftovers:
	@python3 scripts/checks/release/check_release_prerelease_leftovers_policy.py

check-release-upgrade-baseline:
	@python3 scripts/checks/release/check_release_upgrade_baseline_policy.py

check-release-upgrade-observation:
	@python3 scripts/checks/release/check_release_upgrade_observation_policy.py

check-release-upgrade-pair-readiness:
	@python3 scripts/checks/release/check_release_upgrade_pair_readiness_policy.py

check-release-upgrade-proof:
	@python3 scripts/checks/release/check_release_upgrade_proof_policy.py

check-release-prior-prerelease-upgrade:
	@$(MAKE) check-release-upgrade-baseline
	@$(MAKE) check-release-upgrade-observation
	@$(MAKE) check-release-upgrade-pair-readiness
	@$(MAKE) check-release-upgrade-proof
	@python3 scripts/checks/release/check_release_prior_prerelease_upgrade_policy.py

check-release-upgrade-path:
	@$(MAKE) check-release-upgrade-replacement
	@$(MAKE) check-release-prerelease-leftovers
	@$(MAKE) check-release-upgrade-baseline
	@$(MAKE) check-release-upgrade-observation
	@$(MAKE) check-release-upgrade-pair-readiness
	@$(MAKE) check-release-upgrade-proof
	@$(MAKE) check-release-rollback-policy
	@$(MAKE) check-release-rollback-state
	@python3 scripts/checks/release/check_release_upgrade_path_policy.py

check-release-rollback-policy:
	@python3 scripts/checks/release/check_release_rollback_policy.py

check-release-rollback-state:
	@python3 scripts/checks/release/check_release_rollback_state_policy.py

check-release-rollback-expectations:
	@$(MAKE) check-release-rollback-policy
	@$(MAKE) check-release-rollback-state
	@python3 scripts/checks/release/check_release_rollback_expectations_policy.py

check-release-cli-version-identity:
	@python3 scripts/checks/release/check_release_cli_version_identity.py

check-release-aux-tool-version-identity:
	@$(VJ_BUILD) vjc vjbuild vjfmt vjpm vjdoc
	@python3 scripts/checks/release/check_release_aux_tool_version_identity.py

check-release-identity:
	@python3 scripts/checks/release/check_release_identity_policy.py

check-release-build-output-identity:
	@$(MAKE) check-release-cli-version-identity
	@$(MAKE) check-release-aux-tool-version-identity
	@$(MAKE) check-release-identity
	@python3 scripts/checks/release/check_release_build_output_identity.py

check-release-version-sources:
	@python3 scripts/checks/release/check_release_version_source_policy.py

check-release-version-sync:
	@python3 scripts/checks/release/check_release_version_sync_policy.py

check-release-version-source-truth:
	@$(MAKE) check-release-version-sources
	@$(MAKE) check-release-version-sync
	@python3 scripts/checks/release/check_release_version_source_truth_policy.py

check-release-version-consistency-policy:
	@python3 scripts/checks/release/check_release_version_consistency_policy.py

check-release-version-consistency:
	@$(MAKE) check-release-public-doc-maturity
	@$(MAKE) check-release-cli-version-identity
	@$(MAKE) check-release-aux-tool-version-identity
	@$(MAKE) check-release-identity
	@$(MAKE) check-release-version-sources
	@$(MAKE) check-release-version-sync

check-release-enforceable-version-policy:
	@$(MAKE) check-release-version-consistency
	@$(MAKE) check-release-pre-tag-evidence-sync
	@python3 scripts/checks/release/check_release_enforceable_version_policy.py

check-release-line-identity:
	@$(MAKE) check-release-version-consistency
	@$(MAKE) check-release-candidate-branch-tag-procedure
	@python3 scripts/checks/release/check_release_line_identity.py

check-release-candidate-release-identity:
	@$(MAKE) check-release-candidate-branch-tag-identity
	@$(MAKE) check-release-candidate-changelog-version-notes-identity
	@$(MAKE) check-release-line-identity
	@python3 scripts/checks/release/check_release_candidate_release_identity.py

check-release-candidate-changelog-version-notes-identity:
	@$(MAKE) check-release-version-consistency
	@$(MAKE) check-release-changelog-notes-maturity
	@python3 scripts/checks/release/check_release_candidate_changelog_version_notes_identity.py

check-release-candidate-branch-tag-identity:
	@$(MAKE) check-release-beta-branch-policy
	@$(MAKE) check-release-rc-branch-policy
	@$(MAKE) check-release-ga-branch-tag-policy
	@$(MAKE) check-release-candidate-branch-tag-procedure
	@python3 scripts/checks/release/check_release_candidate_branch_tag_identity.py

release-upgrade-validate:
	@bash scripts/build/tooling/release_upgrade_validate.sh

check-release-prep-changelog-readiness:
	@$(MAKE) check-release-changelog-notes-maturity
	@$(MAKE) check-release-changelog-unreleased
	@python3 scripts/checks/release/check_release_prep_changelog_readiness.py

check-release-prep-migration-notes-readiness:
	@$(MAKE) check-release-changelog-notes-maturity
	@$(MAKE) check-release-upgrade-observation
	@python3 scripts/checks/release/check_release_prep_migration_notes_readiness.py

check-release-candidate-test-build-gates:
	@$(VJ_BUILD) test
	@$(VJ_BUILD) test -Dasan=true -Dubsan=true

check-release-candidate-build-matrix:
	@python3 scripts/checks/release/check_release_candidate_build_matrix.py

check-release-candidate-matrix-binaries:
	@$(MAKE) check-release-candidate-build-matrix
	@$(VJ_BUILD) candidate-release-matrix
	@python3 scripts/checks/release/check_release_candidate_matrix_binaries.py

check-release-candidate-bundle-docs:
	@$(MAKE) check-release-bundle-layout
	@$(MAKE) check-release-changelog-notes-maturity
	@python3 scripts/checks/release/check_release_candidate_bundle_docs.py

check-release-candidate-checksum-manifest:
	@$(MAKE) check-release-archive-naming
	@$(MAKE) check-release-checksum-manifest
	@python3 scripts/checks/release/check_release_candidate_checksum_manifest.py

check-release-prep-compatibility-artifact-readiness:
	@$(MAKE) check-release-stage-stable-surfaces
	@$(MAKE) check-release-validation-sequence
	@python3 scripts/checks/release/check_release_prep_compatibility_artifact_readiness.py

check-release-pre-tag-commands:
	@$(MAKE) check-release-version-consistency
	@$(MAKE) check-release-prep-changelog-readiness
	@$(MAKE) check-release-prep-migration-notes-readiness
	@$(MAKE) check-release-candidate-test-build-gates
	@$(MAKE) check-release-vjpm-candidate-smoke
	@$(MAKE) check-release-candidate-build-matrix
	@$(MAKE) check-release-prep-compatibility-artifact-readiness
	@$(MAKE) check-release-tag-approval
	@python3 scripts/checks/release/check_release_pre_tag_commands.py

check-release-candidate-declared-gates:
	@$(MAKE) check-release-candidate-test-build-gates
	@$(MAKE) check-release-vjpm-candidate-smoke
	@$(MAKE) check-release-candidate-build-matrix
	@$(VJ_BUILD) candidate-release-matrix
	@$(MAKE) check-release-prep-compatibility-artifact-readiness
	@$(MAKE) release-validate
	@python3 scripts/checks/release/check_release_candidate_declared_gates.py

check-release-full-pre-tag-checklist:
	@$(MAKE) check-release-candidate-test-build-gates
	@$(MAKE) release-validate
	@$(MAKE) check-release-version-consistency
	@$(MAKE) check-release-prep-changelog-readiness
	@python3 scripts/checks/release/check_release_full_pre_tag_checklist.py

check-release-stress-checklist:
	@$(MAKE) check-release-flake-policy
	@$(MAKE) check-release-candidate-evidence-bundle
	@python3 scripts/checks/release/check_release_stress_checklist.py

check-release-candidate-procedure:
	@$(MAKE) check-release-candidate-branch-tag-procedure
	@$(MAKE) check-release-candidate-test-build-gates
	@$(MAKE) check-release-pre-tag-commands
	@python3 scripts/checks/release/check_release_candidate_procedure.py

check-release-candidate-checklist-docs:
	@$(MAKE) check-release-candidate-procedure
	@$(MAKE) check-release-candidate-declared-gates
	@$(MAKE) check-release-full-pre-tag-checklist
	@python3 scripts/checks/release/check_release_candidate_checklist_docs.py

check-release-tag-approval:
	@$(MAKE) check-release-tag-approval-authority
	@$(MAKE) check-release-tag-approval-review-evidence
	@python3 scripts/checks/release/check_release_tag_approval_policy.py

check-release-pre-tag-evidence-requirements:
	@$(MAKE) check-release-tag-approval
	@python3 scripts/checks/release/check_release_pre_tag_evidence_requirements_policy.py

check-release-pre-tag-evidence-sync:
	@$(MAKE) check-release-pre-tag-evidence-requirements
	@$(MAKE) check-release-candidate-evidence-bundle
	@$(MAKE) check-release-final-ga-review-step
	@python3 scripts/checks/release/check_release_pre_tag_evidence_sync.py

check-release-final-ga-review-step:
	@$(MAKE) check-release-ga-branch-tag-policy
	@$(MAKE) check-release-candidate-evidence-bundle
	@$(MAKE) check-release-tag-approval
	@python3 scripts/checks/release/check_release_final_ga_review_step.py

check-release-tag-evidence-attachment:
	@$(MAKE) check-release-final-ga-review-step
	@python3 scripts/checks/release/check_release_tag_evidence_attachment.py

check-release-ga-tag-review-attachment:
	@$(MAKE) check-release-final-ga-review-step
	@$(MAKE) check-release-tag-evidence-attachment
	@python3 scripts/checks/release/check_release_ga_tag_review_attachment.py

check-release-ga-tag-final-step:
	@$(MAKE) check-release-candidate-declared-gates
	@$(MAKE) check-release-final-ga-review-step
	@$(MAKE) check-release-tag-evidence-attachment
	@python3 scripts/checks/release/check_release_ga_tag_final_step.py

check-release-candidate-evidence-reviewable:
	@$(MAKE) check-release-candidate-evidence-bundle
	@$(MAKE) check-release-candidate-declared-gates
	@$(MAKE) check-release-line-identity
	@$(MAKE) check-release-ga-tag-final-step
	@python3 scripts/checks/release/check_release_candidate_evidence_reviewable.py

check-release-public-ga-candidate-tag-confidence:
	@$(MAKE) check-release-candidate-branch-tag-procedure
	@$(MAKE) check-release-full-pre-tag-checklist
	@$(MAKE) check-release-candidate-evidence-reviewable
	@python3 scripts/checks/release/check_release_public_ga_candidate_tag_confidence.py

check-release-supported-platform-evidence:
	@$(MAKE) check-release-candidate-test-build-gates
	@$(MAKE) check-release-vjpm-candidate-smoke
	@$(MAKE) check-release-candidate-build-matrix
	@$(MAKE) release-validate
	@python3 scripts/checks/release/check_release_supported_platform_evidence.py

check-release-tag-approval-authority:
	@python3 scripts/checks/release/check_release_tag_approval_authority.py

check-release-tag-approval-review-evidence:
	@python3 scripts/checks/release/check_release_tag_approval_review_evidence.py

check-release-hotfix-allowance:
	@python3 scripts/checks/release/check_release_hotfix_allowance_policy.py

check-release-hotfix-governance:
	@$(MAKE) check-release-hotfix-allowance
	@python3 scripts/checks/release/check_release_hotfix_governance_policy.py

check-release-install-helper-prerequisites:
	@python3 scripts/checks/release/check_release_install_helper_prerequisites_policy.py

check-release-install-helper-boundary:
	@python3 scripts/checks/release/check_release_install_helper_boundary_policy.py

check-release-install-helper-contract:
	@$(MAKE) check-release-local-user-install
	@$(MAKE) check-release-system-install
	@$(MAKE) check-release-install-helper-prerequisites
	@$(MAKE) check-release-install-helper-boundary
	@$(MAKE) check-release-source-checkout-validation-sequence
	@python3 scripts/checks/release/check_release_install_helper_contract_policy.py

check-release-source-checkout-validation-sequence:
	@python3 scripts/checks/release/check_release_source_checkout_validation_sequence.py

source-checkout-validate:
	@bash scripts/distribution/source_checkout_validate.sh

release-validate:
	@bash scripts/build/tooling/release_validate.sh

check-vjblog-release-artifacts:
	@bash scripts/checks/product/vjblog/check_vjblog_release_artifacts.sh

check-vjblog-npm-package:
	@python3 scripts/checks/product/vjblog/check_vjblog_npm_package.py

check-vjblog-linux-container:
	@bash scripts/checks/product/vjblog/check_vjblog_linux_container.sh

check-vjblog-clean-machine-onboarding:
	@bash scripts/checks/product/vjblog/check_vjblog_clean_machine_onboarding.sh

check-vjblog-api-dependency-boundary:
	@python3 scripts/checks/product/vjblog/check_vjblog_api_dependency_boundary.py

check-vjblog-api-http:
	@bash vjblog/tests/integration/test_public_api_http.sh

check-vjblog-jwt-http:
	@bash vjblog/tests/integration/test_jwt_api_http.sh

.PHONY: check-vjblog-jwt-http check-vjblog-jwt-security-source
check-vjblog-jwt-security-source:
	@python3 scripts/checks/product/vjblog/check_vjblog_jwt_security.py

check-vjblog-ga:
	@test -n "$(MODULE)" || (echo 'MODULE is required; use check-vjblog-ga-list to see module IDs' >&2; exit 2)
	@bash scripts/checks/product/vjblog/check_vjblog_ga.sh --module "$(MODULE)" $(if $(filter 1 true yes,$(FORCE)),--force,)

check-vjblog-ga-module: check-vjblog-ga

check-vjblog-ga-list:
	@bash scripts/checks/product/vjblog/check_vjblog_ga.sh --list

check-vjblog-ga-status:
	@bash scripts/checks/product/vjblog/check_vjblog_ga.sh --status

check-vjblog-operations-recovery:
	@bash scripts/checks/product/vjblog/check_vjblog_operations_recovery.sh

check-vjblog-schema-lifecycle:
	@bash scripts/checks/product/vjblog/check_vjblog_schema_lifecycle.sh

check-vjblog-publish-worker:
	@bash scripts/checks/product/vjblog/check_vjblog_publish_worker.sh

check-vjblog-publish-worker-loop:
	@bash scripts/checks/product/vjblog/check_vjblog_publish_worker_loop.sh

check-vjblog-host-effects:
	@bash scripts/checks/product/vjblog/check_vjblog_host_effects.sh

check-vjblog-jwt-migration-rehearsal:
	@bash scripts/checks/product/vjblog/check_vjblog_jwt_retirement.sh

check-vjblog-jwt-security:
	@bash scripts/checks/product/vjblog/check_vjblog_jwt_security.sh

.PHONY: vjblog-dev
vjblog-dev:
	@bash scripts/product/vjblog/run_local_native_full.sh --build

vjblog-native-full:
	@bash scripts/product/vjblog/run_local_native_full.sh

check-server-core-dependency-boundary:
	@bash scripts/checks/runtime/check_server_core_dependency_boundary.sh

check-vjblog-split-native:
	@python3 scripts/checks/product/vjblog/check_vjblog_split_native.py

check-vjblog-native-artifact-startup:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(VJ_ARTIFACT_CONFIGURATION="$${VJ_ARTIFACT_CONFIGURATION:-ReleaseFast}" scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/vjblog/check_vjblog_native_artifact_startup.sh

check-vjblog-route-boundary-reason:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/vjblog/check_vjblog_route_boundary_reason.sh

check-vjblog-nested-json-response-lowering:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/vjblog/check_vjblog_nested_json_response_lowering.sh

check-vjblog-direct-response-array-lowering:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" bash scripts/checks/product/vjblog/check_vjblog_direct_response_array_lowering.sh

check-vj-startup-trace:
	@VJ_ARTIFACT_ROOT="$$(scripts/lib/artifacts/resolve_root.sh)" python3 scripts/checks/stages/check_vj_startup_trace.py
	@root="$$(VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" scripts/lib/artifacts/resolve_root.sh)"; \
		python3 scripts/checks/product/check_startup_trace_budget.py "$${root}/bin/vj" --duration "$${VJ_STARTUP_TRACE_BUDGET_DURATION:-10}" --max-bytes "$${VJ_STARTUP_TRACE_MAX_BYTES:-65536}"

# The storage check is intentionally named as such: an ordinary producer may
# not enable the retired native feedback hook.  Runtime coverage has a
# separate strict target and requires an explicitly supplied instrumented
# fixture, so an empty event stream can never be reported as runtime coverage.
check-vj-native-feedback-trace-budget:
	@root="$$(VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" scripts/lib/artifacts/resolve_root.sh)"; \
		python3 scripts/checks/product/check_native_feedback_trace_budget.py "$${root}/bin/vj" --max-bytes "$${VJ_NATIVE_FEEDBACK_MAX_BYTES:-16777216}"

check-vj-native-feedback-trace-runtime:
	@test -n "$${VJ_NATIVE_FEEDBACK_FIXTURE:-}" || (echo 'VJ_NATIVE_FEEDBACK_FIXTURE is required for strict runtime feedback coverage' >&2; exit 2)
	@root="$$(VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(scripts/lib/artifacts/resolve_root.sh)}" scripts/lib/artifacts/resolve_root.sh)"; \
		python3 scripts/checks/product/check_native_feedback_trace_budget.py "$${root}/bin/vj" --fixture "$${VJ_NATIVE_FEEDBACK_FIXTURE}" --max-bytes "$${VJ_NATIVE_FEEDBACK_MAX_BYTES:-16777216}" --require-runtime-events

check-vj-tier-accounting:
	@test -n "$${VJ_TIER_EVIDENCE:-}" || (echo 'VJ_TIER_EVIDENCE is required; pass the exact source/program/AOT evidence directory' >&2; exit 2)
	@python3 scripts/checks/product/check_vj_tier_coverage.py "$${VJ_TIER_EVIDENCE}"

check-vj-portable-module-cache:
	@VJ_ARTIFACT_ROOT="$${VJ_ARTIFACT_ROOT:-$$(VJ_ARTIFACT_CONFIGURATION=ReleaseFast scripts/lib/artifacts/resolve_root.sh)}" python3 scripts/checks/stages/check_vj_portable_module_cache.py

check-vj-component-tiers:
	@$(VJ_BUILD) test-component-product

bench-vj-native-tier:
	@VJ_ARTIFACT_ROOT="$$(scripts/lib/artifacts/resolve_root.sh)" python3 scripts/benchmarks/bench_vj_native_tier.py --vj-only --iterations $(or $(BENCH_ITERATIONS),3)

bench-vj-baseline-tier:
	@VJ_ARTIFACT_ROOT="$$(VJ_ARTIFACT_CONFIGURATION=ReleaseFast scripts/lib/artifacts/resolve_root.sh)" python3 scripts/benchmarks/bench_vj_baseline_tier.py --iterations $(or $(BENCH_ITERATIONS),9)

check-vjblog-jwt-local:
	@bash scripts/product/vjblog/run_local_checks.sh jwt

check-vjblog-ga-local:
	@test -n "$(MODULE)" || (echo 'MODULE is required; use check-vjblog-ga-list to see module IDs' >&2; exit 2)
	@bash scripts/product/vjblog/run_local_checks.sh ga "$(MODULE)"

clean-vjblog-local:
	@bash scripts/product/vjblog/clean_local.sh

test-vjblog-integration:
	@VJBLOG_SINGLE_INSTANCE_SUITE=full bash scripts/product/vjblog/run_vjblog_single_instance_integration_tests.sh

release-aux-tools-validate:
	@bash scripts/build/tooling/release_aux_tools_validate.sh

check-dev-target-sources:
	@python3 scripts/checks/general/check_dev_target_source_policy.py

# Verify Markdown links in migration / design docs (Week 17 scope)
check-links:
	@chmod +x scripts/lib/maintenance/check-links.sh
	@./scripts/lib/maintenance/check-links.sh --scope migration

check-namespaces:
	@chmod +x scripts/lib/maintenance/check-namespaces.sh
	@./scripts/lib/maintenance/check-namespaces.sh

check-script-namespaces: check-workflow-test-namespaces
	@python3 scripts/checks/general/check_script_namespace_policy.py

check-workflow-test-namespaces:
	@python3 scripts/workflow/gates/check_workflow_test_namespace.py

# Run linter (C sources)
lint:
	@chmod +x scripts/quality/lint.sh
	@./scripts/quality/lint.sh all

# Run linter for C++ sources only (*.cpp / *.hpp, excluding vendor)
lint-cpp:
	@chmod +x scripts/quality/lint.sh
	@./scripts/quality/lint.sh lint-cpp

# Code coverage
coverage:
	@echo "Running code coverage analysis..."
	@chmod +x tools/coverage/run_coverage.sh
	@./tools/coverage/run_coverage.sh

# Code coverage with HTML report
coverage-html:
	@echo "Running code coverage with HTML report..."
	@chmod +x tools/coverage/run_coverage.sh
	@./tools/coverage/run_coverage.sh --html

# Clean coverage data
coverage-clean:
	@echo "Cleaning coverage data..."
	@chmod +x tools/coverage/run_coverage.sh
	@./tools/coverage/run_coverage.sh --clean

# Benchmarking targets
benchmark:
	@$(VJ_BUILD) bench

# Run specific benchmark (use: make bench-lexer, make bench-parser, etc.)
bench-lexer:
	@chmod +x tools/benchmark/run_benchmark.sh
	@./tools/benchmark/run_benchmark.sh lexer

bench-parser:
	@$(VJ_BUILD) bench-parser

bench-cli:
	@$(VJ_BUILD) bench-cli

bench-module:
	@$(VJ_BUILD) bench-module

bench-json:
	@$(VJ_BUILD) bench-json

bench-json-stdlib-heavy:
	@$(VJ_BUILD) bench-json-stdlib-heavy

bench-node-vj-http:
	@bash scripts/benchmarks/run_node_vj_http_benchmark.sh

bench-vjblog-api:
	@bash scripts/benchmarks/run_vjblog_api_baseline.sh

check-vjblog-graceful-shutdown:
	@BENCHMARK_ROUNDS=1 BENCHMARK_REQUESTS=3 BENCHMARK_CONCURRENCY=1 BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 bash scripts/benchmarks/run_vjblog_api_baseline.sh

bench-router-stdlib-heavy:
	@$(VJ_BUILD) bench-router-stdlib-heavy

test-package-stdlib-heavy:
	@$(VJ_BUILD) test-package-stdlib-heavy

test-config-parsing-stdlib-heavy:
	@$(VJ_BUILD) test-config-parsing-stdlib-heavy

bench-runtime:
	@$(VJ_BUILD) bench-runtime

bench-memory:
	@$(VJ_BUILD) bench-memory

bench-vm:
	@chmod +x tools/benchmark/run_benchmark.sh
	@./tools/benchmark/run_benchmark.sh vm

bench-data:
	@chmod +x tools/benchmark/run_benchmark.sh
	@./tools/benchmark/run_benchmark.sh data-structures

# Save benchmark baseline
bench-baseline:
	@echo "Saving benchmark baseline..."
	@chmod +x tools/benchmark/run_benchmark.sh
	@./tools/benchmark/run_benchmark.sh -a -s --json

# Compare against baseline
bench-compare:
	@echo "Comparing against baseline..."
	@chmod +x tools/benchmark/run_benchmark.sh
	@./tools/benchmark/run_benchmark.sh -a -b

# CI benchmark check (fails on regression)
bench-ci:
	@chmod +x tools/benchmark/run_benchmark.sh
	@./tools/benchmark/run_benchmark.sh --ci

# Performance regression check
bench-regression:
	@echo "Checking for performance regression..."
	@chmod +x scripts/benchmarks/bench_regression.sh
	@./scripts/benchmarks/bench_regression.sh

# Phase 10: regression and SCA scripts
bench-regression-update: ## Update benchmark baseline from current run
	@chmod +x scripts/benchmarks/bench_regression.sh
	@./scripts/benchmarks/bench_regression.sh --update

check-release-cli-benchmark-suite:
	@$(VJ_BUILD) bench-cli -- -i 1 -q
	@python3 scripts/checks/release/check_release_cli_benchmark_suite_policy.py

check-release-module-benchmark-suite:
	@$(VJ_BUILD) bench-module -- -i 1 -q
	@python3 scripts/checks/release/check_release_module_benchmark_suite_policy.py

check-release-json-benchmark-suite:
	@$(VJ_BUILD) bench-json -- -i 1 -q
	@python3 scripts/checks/release/check_release_json_benchmark_suite_policy.py

check-release-json-stdlib-heavy-lane:
	@$(VJ_BUILD) bench-json-stdlib-heavy -- -i 1 -q
	@python3 scripts/checks/release/check_release_json_stdlib_heavy_lane.py

check-release-router-profile-truth:
	@python3 scripts/checks/release/check_release_router_profile_truth.py

check-release-router-stdlib-heavy-lane:
	@$(VJ_BUILD) bench-router-stdlib-heavy -- -i 1 -q
	@python3 scripts/checks/release/check_release_router_stdlib_heavy_lane.py

check-release-package-stdlib-heavy-lane:
	@$(VJ_BUILD) test-package-stdlib-heavy
	@python3 scripts/checks/release/check_release_package_stdlib_heavy_lane.py

check-release-config-parsing-stdlib-heavy-lane:
	@$(VJ_BUILD) test-config-parsing-stdlib-heavy
	@python3 scripts/checks/release/check_release_config_parsing_stdlib_heavy_lane.py

check-release-stdlib-heavy-repeat-run-coverage:
	@$(MAKE) check-release-router-stdlib-heavy-lane
	@$(MAKE) check-release-json-stdlib-heavy-lane
	@$(MAKE) check-release-package-stdlib-heavy-lane
	@$(MAKE) check-release-config-parsing-stdlib-heavy-lane
	@python3 scripts/checks/release/check_release_stdlib_heavy_repeat_run_coverage.py

wasm-check: ## Check available wasm runtimes (wasmtime/wasmer)
	@bash scripts/build/platform/wasm_runtime.sh check

wasm-run: ## Build FILE to wasm and run it (optional: RUNTIME=wasmtime|wasmer)
	@if [ -z "$(FILE)" ]; then \
		echo "Usage: make wasm-run FILE=path/to/program.vj [RUNTIME=wasmtime|wasmer]"; \
		exit 1; \
	fi
	@$(VJ_BIN) build --target wasm "$(FILE)"
	@VJ_WASM_RUNTIME="$(RUNTIME)" bash scripts/build/platform/wasm_runtime.sh run a.wasm

wasm-clone: ## Clone wasm runtime source repos (wasmtime/wasmer)
	@bash scripts/build/platform/wasm_runtime.sh clone

sca: ## Run software composition analysis (license + CVE + freshness)
	@chmod +x scripts/quality/sca_scan.sh
	@./scripts/quality/sca_scan.sh

# Help
help:
	@echo "vjlanguage Makefile"
	@echo ""
	@echo "Build Targets:"
	@echo "  make              - Build debug version (default)"
	@echo "  make debug        - Build debug version with tests"
	@echo "  make release      - Build release version"
	@echo "  make release-safe - Build release with safety checks"
	@echo ""
	@echo "Cross-Platform Builds:"
	@echo "  make release-all       - Build all four Linux/macOS release targets"
	@echo "  make release-linux     - Build Linux x86_64"
	@echo "  make release-linux-arm - Build Linux ARM64"
	@echo "  make release-macos     - Build macOS x86_64"
	@echo "  make release-macos-arm - Build macOS ARM64"
	@echo "  make platform-info     - Show available targets"
	@echo ""
	@echo "Other Targets:"
	@echo "  make test      - Run all tests"
	@echo "  make test-vjfmt - Run the independent formatter contract lane"
	@echo "  make test-vj-editor-parity - Run the explicit vjls/vjfmt editor parity lane"
	@echo "  make coverage  - Generate code coverage report"
	@echo "  make docs      - Generate API documentation"
	@echo "  make docs-open - Generate docs and open in browser"
	@echo "  make check-vjblog-split-native - Verify VJBlog split-TU native compilation"
	@echo "  make check-vjblog-jwt-local - Run local JWT migration/security checks"
	@echo "  make check-vjblog-ga-local MODULE=<id> - Run one local VJBlog GA module"
	@echo "  make clean-vjblog-local - Remove VJBlog/client generated caches"
	@echo "  make benchmark - Run all benchmarks"
	@echo "  make wasm-check - Check wasm runtimes (wasmtime/wasmer)"
	@echo "  make wasm-clone - Clone wasm runtime source repos"
	@echo "  make wasm-run FILE=... [RUNTIME=wasmtime|wasmer] - Build and run a wasm program"
	@echo "  make bench-ci  - Run benchmarks in CI mode"
	@echo "  make clean     - Remove build artifacts"
	@echo "  make help      - Show this help message"
	@echo ""
	@echo "Benchmark Targets:"
	@echo "  make bench-cli        - Run representative CLI benchmarks"
	@echo "  make bench-module     - Run representative module-heavy benchmarks"
	@echo "  make bench-json       - Run representative JSON-heavy stdlib benchmarks"
	@echo "  make bench-json-stdlib-heavy - Run the named JSON stdlib-heavy benchmark lane"
	@echo "  make bench-vj-native-tier [BENCH_ITERATIONS=3] - Compare interpreter/native-tier execution"
	@echo "  make bench-lexer      - Run lexer benchmarks"
	@echo "  make bench-baseline   - Save current results as baseline"
	@echo "  make bench-compare    - Compare against baseline"
	@echo "  make bench-regression - Check for performance regression"
	@echo ""
	@echo "Examples:"
	@echo "  make debug && make test"
	@echo "  make release"
	@echo "  make release-all"
	@echo "  make coverage"
	@echo "  make benchmark"

check-website-deployment-contract:
	@python3 scripts/checks/general/check_website_deployment_contract.py
check-workflow-connector-effect-bridge:
	@python3 scripts/lib/maintenance/with_vj_build_lock.py -- $(ZIG) build test-workflow-effect-gateway test-workflow-connector-effect-bridge
check-workflow-connector-public-sdk:
	@python3 scripts/lib/maintenance/with_vj_build_lock.py -- $(ZIG) build test-workflow-connector-public-sdk test-workflow-connector-sdk
check-release-llvm-backend-contract:
	python3 scripts/checks/release/check_release_llvm_backend_contract.py
.PHONY: check-workflow-data-stream-multihost
check-workflow-data-stream-multihost:
	ZIG_GLOBAL_CACHE_DIR=$${ZIG_GLOBAL_CACHE_DIR:-/private/tmp/vj-zig-global-cache} VJ_NATIVE_PIPELINE_JOBS=$${VJ_NATIVE_PIPELINE_JOBS:-4} $(VJ_BUILD) test-workflow-data-stream-multihost
