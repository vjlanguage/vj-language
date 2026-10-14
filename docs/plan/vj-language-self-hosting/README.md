# VJ Self-Hosting Subplans

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

This directory is the executable breakdown of the parent plan:
[`vj-language-self-hosting-plan-2026-08-14.md`](../vj-language-self-hosting-plan-2026-08-14.md).
The parent plan defines direction and milestones; these files define how each
task starts, is verified, evidenced, and closed.

## Operating rules

1. Follow the parent plan's execution waves and dependency graph. Execute
   `VJ-BOOT-001` through `VJ-BOOT-033` only when their prerequisites are closed;
   task IDs are stable identifiers and do not override prerequisites. Do not
   skip a dependency without evidence.
2. Each subplan may modify only its declared owner files, tests, scripts, and
   documentation. Record cross-boundary findings without expanding scope.
3. A completion status must include reproducible commands, observations, and
   evidence-file paths.
4. An expected result is not evidence. `PASS` must come from a command run in
   the current workspace or from an auditable generated artifact.
5. Failures, environment blockers, and unverified platforms must be recorded
   separately; one platform cannot substitute for another.
6. Self-hosting tasks do not change the current C++ production owner unless the
   task explicitly includes ownership migration and rollback verification.
7. This directory is a proposed stream. It becomes an active implementation
   queue only after the parent plan's self-hosting promotion gate is accepted.

## Subplan index

The table's `Milestone` column uses only `M0` through `M5`. Execution order is
defined separately by the following wave map and by the parent dependency
graph:

```text
W0: 001, 027, 030-policy, 032-policy
W1: 002, 003, 006, 007
W2: 004, 005, 028, 032-implementation
W3: 008-014, 029, 030-enforcement
W4: 015-018, 033
W5: 019-020, 023-025, 031
W6: 021-022, 026
```

| ID | Subplan | Milestone | Prerequisite |
| --- | --- | --- | --- |
| `VJ-BOOT-001` | [scope-ownership](001-scope-ownership.md) | M0 | foundation baseline |
| `VJ-BOOT-002` | [stage0-artifact](002-stage0-artifact.md) | M0 | 001 |
| `VJ-BOOT-003` | [reproducibility-evidence](003-reproducibility-evidence.md) | M0 | 001 |
| `VJ-BOOT-004` | [toolchain-dogfooding](004-toolchain-dogfooding.md) | M0 | 001, 003 |
| `VJ-BOOT-005` | [workflow-release](005-workflow-release.md) | M0 | workflow G0-G2, 004 |
| `VJ-BOOT-006` | [compiler-c-abi](006-compiler-c-abi.md) | M0 | public C ABI baseline |
| `VJ-BOOT-007` | [frontend-artifacts](007-frontend-artifacts.md) | M1 | 003, 006 |
| `VJ-BOOT-008` | [shadow-lexer](008-shadow-lexer.md) | M1 | 007 |
| `VJ-BOOT-009` | [shadow-parser-ast](009-shadow-parser-ast.md) | M1 | 008 |
| `VJ-BOOT-010` | [shadow-formatter-lsp](010-shadow-formatter-lsp.md) | M1 | 009 |
| `VJ-BOOT-011` | [bootstrap-subset](011-bootstrap-subset.md) | M2 | 001, 007, 030-policy |
| `VJ-BOOT-012` | [bootstrap-stdlib](012-bootstrap-stdlib.md) | M2 | 006, 011 |
| `VJ-BOOT-013` | [compile-shadow-frontend](013-compile-shadow-frontend.md) | M2 | 009, 011, 012 |
| `VJ-BOOT-014` | [vj-bootstrap](014-vj-bootstrap.md) | M2 | 002, 013, 028 |
| `VJ-BOOT-015` | [stage1](015-stage1.md) | M3 | 014, 032-implementation |
| `VJ-BOOT-016` | [stage2](016-stage2.md) | M3 | 015 |
| `VJ-BOOT-017` | [differential-gates](017-differential-gates.md) | M3 | 008-016 |
| `VJ-BOOT-018` | [stage3-clean-rebuild](018-stage3-clean-rebuild.md) | M3 | 016, 017 |
| `VJ-BOOT-019` | [tool-ownership-migration](019-tool-ownership-migration.md) | M4 | 018 |
| `VJ-BOOT-020` | [frontend-ownership-migration](020-frontend-ownership-migration.md) | M4 | 017-019 |
| `VJ-BOOT-021` | [semantic-migration-review](021-semantic-migration-review.md) | M5 | 020 |
| `VJ-BOOT-022` | [ir-migration-review](022-ir-migration-review.md) | M5 | 020, workflow closure |
| `VJ-BOOT-023` | [release-profile](023-release-profile.md) | M4 | 018-020 |
| `VJ-BOOT-024` | [supply-chain-trust](024-supply-chain-trust.md) | M4 | 002, 003, 023 |
| `VJ-BOOT-025` | [developer-workflow](025-developer-workflow.md) | M4 | 023, 024 |
| `VJ-BOOT-026` | [boundary-review](026-boundary-review.md) | M5 | 019-025, 027-033 |
| `VJ-BOOT-027` | [stage-component-matrix](027-stage-component-matrix.md) | M0 | 001 |
| `VJ-BOOT-028` | [bootstrap-driver](028-bootstrap-driver.md) | M0 | 002, 003, 006, 027, 032-policy |
| `VJ-BOOT-029` | [deterministic-bootstrap-libraries](029-deterministic-bootstrap-libraries.md) | M2 | 011, 012 |
| `VJ-BOOT-030` | [bootstrap-language-version](030-bootstrap-language-version.md) | M2 | policy: 001; implementation: 011, 012 |
| `VJ-BOOT-031` | [diverse-bootstrap-verification](031-diverse-bootstrap-verification.md) | M4 | 017, 018, 023 |
| `VJ-BOOT-032` | [stage-command-semantics](032-stage-command-semantics.md) | M0 | policy: 001, 027; implementation: 028 |
| `VJ-BOOT-033` | [compiler-performance-budget](033-compiler-performance-budget.md) | M3 | 015, 016, 017 |

## Common evidence chain

| Layer | Evidence | Typical artifacts |
| --- | --- | --- |
| E0 | owner and input freeze | owner table, dependency revision, scope |
| E1 | implementation evidence | source, scripts, configuration, generated output |
| E2 | focused verification | focused tests, positive/negative cases, command output |
| E3 | parity/reproducibility | VM/native, stage, platform, or clean-environment comparison |
| E4 | integration | aggregate gate, release/workflow, downstream consumer |
| E5 | closure | updated plan, evidence index, rollback conclusion, commit |

## Common completion table

| Condition | Question to answer | Initial state |
| --- | --- | --- |
| Scope | Is the work limited to this subplan? | `planned` |
| Implementation | Do the owner sources/scripts exist? | `planned` |
| Positive | Does the normal path pass? | `planned` |
| Negative | Do errors, missing inputs, and version mismatches fail closed? | `planned` |
| Parity | Does VM/native or stage comparison pass? | `planned` |
| Clean environment | Does it work outside developer-local paths? | `planned` |
| Documentation | Are commands, observations, and limits recorded? | `planned` |
| Closure | Is there an independent commit and evidence index? | `planned` |

All subplans are currently `planned`; creating these files does not mean that
any task has been implemented or completed.

## Evidence directory for execution

When implementation starts, machine-readable evidence should be stored under:

```text
docs/plan/vj-language-self-hosting/evidence/VJ-BOOT-001/
docs/plan/vj-language-self-hosting/evidence/VJ-BOOT-002/
...
```

Each evidence directory should contain at least `commands.md`,
`observations.md`, `artifacts.json`, and `status.md`. Platform-specific output
should use `macos-arm64/`, `linux-x86_64/`, and `linux-arm64/` subdirectories.
Only planning files are created now; no unrun evidence is fabricated.
