# Build Command Boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Last Updated: 2026-06-19

## Purpose

This note clarifies the difference between:

- Zig build system commands
- Make wrapper commands
- repository-owned shell or Python scripts
- read-only inspection commands

This matters because some instructions say "do not run build scripts", but the repository contains several different command layers.

## Command Classes

### 1. Build system commands

These are direct build-system entrypoints, not repository shell scripts:

- `zig build`
- `zig build test`
- `zig build run`
- `zig build test-w15-backend`
- `zig build test-w15-backend-long`
- `zig build test-w15-backend-stress`

Source of truth:

- `build.zig`

Interpretation:

- These are not files under `scripts/` or `tools/`.
- They are still build or test execution commands and should be treated as "build-triggering commands".

### 2. Make wrapper commands

These are convenience wrappers defined in:

- `Makefile`

Examples:

- `make build`
- `make test`
- `make release`
- `make benchmark`

Interpretation:

- These are not the primary build implementation.
- They delegate to `zig build` or repository scripts.
- They should be treated the same as the underlying command they invoke.

Examples:

- `make build` -> `zig build`
- `make test` -> `zig build test`
- `make benchmark` -> `./tools/benchmark/run_benchmark.sh -a`

### 3. Repository-owned executable scripts

These are actual project scripts under `scripts/` or `tools/`.

Examples:

- `scripts/quality/lint.sh`
- `scripts/quality/legacy_health_check.sh`
- `scripts/build/tooling/vendor_phase92.sh`
- `scripts/tests/test_examples.sh`
- `tools/generate_docs.sh`
- `tools/benchmark/run_benchmark.sh`
- `tools/coverage/run_coverage.sh`
- `tools/profiler/run_profiler.sh`

Interpretation:

- These are the clearest match for the phrase "project scripts" or "repo scripts".
- Many of them directly invoke `zig build`, `zig build test`, or other heavy project operations.

### 4. Read-only inspection commands

These do not execute the project build or test system.

Examples:

- `rg`, `sed`, `ls`, `find`, `git diff`, `git status`
- reading `build.zig`, `Makefile`, `scripts/*.sh`, `tools/*.sh`

Interpretation:

- These are safe inspection commands.
- They do not count as build or test execution.

## Practical Rule

When deciding whether a command violates "do not run build scripts", use this rule:

- Forbidden by default:
  - any `zig build ...`
  - any `make ...` target that delegates to build, test, benchmark, coverage, docs, or release flows
  - any repository script under `scripts/` or `tools/` that triggers build, test, benchmark, coverage, install, or vendor bootstrap
- Allowed by default:
  - read-only inspection of source files, docs, build definitions, and shell scripts

## Known Examples In This Repository

### Build-triggering commands

- `zig build`
- `zig build test`
- `zig build test-w15-backend`
- `make build`
- `make test`
- `make benchmark`
- `./scripts/quality/lint.sh`
- `./scripts/quality/legacy_health_check.sh`
- `./tools/benchmark/run_benchmark.sh`
- `./tools/coverage/run_coverage.sh`

### Inspection-only commands

- `rg -n "test-w15-backend" build.zig`
- `sed -n '1,220p' Makefile`
- `sed -n '1,220p' scripts/quality/lint.sh`
- `git diff`
- `git status`

## Express Testing Note

Express testing in this repository does not currently depend on a dedicated top-level shell script.

The main execution paths are:

- `zig build test`
- `zig build test-w15-backend`
- `zig build test-w15-backend-long`
- `zig build test-w15-backend-stress`

The batch runner implementation lives in:

- `tests/integration/test_w15_backend_run_batch.cpp`

So for Express specifically:

- the test logic exists in repository source
- the execution entrypoint is still the Zig build system
- there is no special `a dedicated Express shell runner` style top-level runner at the moment
