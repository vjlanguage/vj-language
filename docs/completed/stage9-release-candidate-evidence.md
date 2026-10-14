# Stage 9 Release Candidate Evidence Archive

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status**: Current candidate evidence refreshed; GA promotion remains blocked by external/platform gates

This document is the stable archive path for the exact candidate evidence bundle that must be reviewed before a Stage 9 candidate `<release-identity>` is tagged or promoted.

## Current Candidate Identity

- Release identity: `v1.0.0-beta.1`
- Candidate stage: `Beta`
- Candidate source lane: `feature/cpp20-migration-master`
- Candidate commit: `892f2b6f0`
- Release decision owner: `hongyun hu`

Every archived entry below must refer to that same current candidate identity. If the candidate release identity, stage, source lane, or reviewed commit changes, refresh the archive in the same change instead of reusing stale prerelease evidence.

## Required Bundle Contents

- Release identity and source-lane record
- Candidate test/build gate record
- Candidate compatibility and artifact-verification record
- Candidate archived artifacts, notes, and validation logs

## Exact Archived File/Log/Artifact Set

- Candidate identity record: `Release identity`, `Candidate stage`, `Candidate source lane`, and `Candidate commit` above must all be filled for the same current candidate.
- Required gate-command record: `zig build test`, `zig build test-w15-backend`, `zig build test -Dasan=true -Dubsan=true`, `make release-validate`, and any current `Additional stage-specific commands` entry used by this candidate.
- Artifact/checksum references: `Artifact filenames` plus `Checksum companion` below.
- Release-notes or migration-note references: `Release notes / migration-note references` below.
- Validation-log or approver-review-note references: `Validation logs / approver review notes` below, plus any candidate-specific log path such as the realistic application flow log when that lane is required by the same candidate.

## Current Candidate Snapshot

### Release identity and source-lane record

- Canonical owner: `docs/project/RELEASE.md#canonical-candidate-evidence-bundle-archive`
- Recorded release identity: `v1.0.0-beta.1`
- Recorded candidate stage/source lane: `Beta` on `feature/cpp20-migration-master`
- Recorded candidate commit: `892f2b6f0`
- Recorded release decision owner: `hongyun hu`

### Candidate test/build gate record

- `zig build test`
- `zig build test-w15-backend`
- `zig build test -Dasan=true -Dubsan=true`
- Additional stage-specific commands: `make check-release-candidate-test-build-gates` completed with `exit_code=0` on 2026-08-24 for candidate commit `892f2b6f0`.
- Candidate gate summary: the tracked VJ source corpus completed with `4039 passed, 32 expected rejected, 4071 total`; the native pipeline completed `270/270`; the sanitizer and C++20 wrapper lanes completed without failures; the checker returned `status=OK`.
- Stage 9 realistic application flow validation steps:
  1. `mkdir -p /tmp/vj-stage9-candidate-evidence`
  2. `zig build bench-express -- -f json -o /tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json --baseline benchmarks/benchmark_express_cpp20.json`
- Stage 9 realistic application flow observed result:
  - Chosen flow: `express/run_small_prod_app_cycle`
  - Observed output log: `/tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json`
  - Observed status: `improved`
  - Observed mean vs baseline: `892998350.40 ns` vs `2736545666.60 ns` (`-67.37%`)
  - Current lane context: `express/run_nested_router_error_cycle` is `improved` at `864280966.60 ns` vs `2698126816.80 ns` (`-67.97%`); perf-lab watchpoint `express/run_router_profile_matrix` is `improved` at `2993413441.60 ns` vs `6142949391.80 ns` (`-51.27%`)

### Candidate compatibility and artifact-verification record

- `make release-validate` completed with `exit_code=0` on 2026-08-24 for candidate commit `892f2b6f0`.
- The run rebuilt the native `release-macos-aarch64` artifact, exercised the real vjblog HTTP application flow with `132 passed, 0 failed`, then validated the staged bundle `--version`, Hello World, and basic module-import smoke flows from clean temporary HOME/work directories.
- Compatibility review notes: `docs/plan/vj-first-release-ga-readiness-audit-2026-07-21.md` sections `North Star execution boundary`, `Official website`, `VS Code extension`, `Candidate release package`, and `Remaining quantified GA work`.

### Candidate archived artifacts, notes, and validation logs

- Artifact filenames:
- `dist/v1.0.0-beta.1/candidate/vj-v1.0.0-beta.1-linux-x86_64.tar.gz`
- `dist/v1.0.0-beta.1/candidate/vj-v1.0.0-beta.1-linux-aarch64.tar.gz`
- `dist/v1.0.0-beta.1/candidate/vj-v1.0.0-beta.1-macos-aarch64.tar.gz`
- Checksum companion: `dist/v1.0.0-beta.1/candidate/SHA256SUMS`; `shasum -a 256 -c SHA256SUMS` is required after the three current archives are staged.
- Release notes / migration-note references: `CHANGELOG.md#v1.0.0-beta.1` and `docs/project/RELEASE.md#release-identity-consistency`.
- Validation logs / approver review notes: `docs/plan/vj-first-release-ga-readiness-audit-2026-07-21.md` and `/tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json`.
- Current native release-validation summary: `docs/completed/stage9-release-validate-2026-08-24.md`.
- Realistic application flow validation log: `/tmp/vj-stage9-candidate-evidence/express-realistic-app-flow.json`

## VS Code VJ grammar-contract synchronization (2026-07-15)

- The VS Code VJ extension now follows the audited canonical import contract: module imports and named imports remain supported; wildcard, default, side-effect, module-alias, and `use` compatibility forms are not presented as valid editor syntax.
- `vscode-vj/server/src/parser.ts` now diagnoses reserved expression keywords `typeof`, `instanceof`, `new`, and `delete` instead of lowering them as executable expressions.
- Core VJ and the VS Code server consume the shared fixture `tests/grammar/vscodeVjCanonical.vj`, covering canonical imports, arrays, object/JSON literals, struct literals, and generic calls.
- Focused verification passed: `python3 scripts/checks/language/check_vj_editor_grammar_contract.py`.
- Core shared-fixture verification passed through `$VJ_ARTIFACT_ROOT/bin/vj run tests/grammar/vscodeVjCanonical.vj` and `python3 scripts/checks/language/check_vj_language_contract_ci.py`.
- Plugin build passed: `npm run compile:all`.
- Plugin grammar contract passed: `npm run test:grammar-contract`; this validates TextMate grammar JSON, snippets, shared fixture markers, and real `vjfmt` formatting.
- Plugin server regression passed: `node server/dist/test/test.js`, including parser, diagnostics, symbols, shared grammar fixture, and reserved-keyword negative cases.

## VS Code VJ grammar audit cross-matrix (2026-07-15)

- Matrix manifest: `tests/grammar/vscode_vj_grammar_matrix.json` defines 17 audited feature families across parser, diagnostics, symbols, formatter, and snippets surfaces.
- Shared matrix fixture: `tests/parser/fixtures/task042FormatterRoundtrip.vj` is consumed by the core VJ AST dumper and the VS Code server parser; it covers imports/modules, generic enum and struct payloads, interfaces/impls, aliases/exports, macros, comptime forms, match patterns, tuple/array/object/JSON/struct literals, lambdas/interpolation, destructuring, control flow, exceptions/defer, primitive/dynamic types, and member/index/scope access.
- Parser gap fixed: VS Code parsing now owns macro declarations/calls, comptime statements/expressions, tuple literals, object-payload enum variants, generic impl suffixes, and destructuring declarations instead of recovering with errors.
- Symbol gap fixed: `MacroDeclaration` is now indexed as a navigable function-class symbol with macro type/signature metadata.
- Matrix verification passed: `npm run compile:server && npm run test:grammar-contract`.
- Full plugin regression passed: `npm test`.
- Core contract verification passed: `python3 scripts/checks/language/check_vj_language_contract_ci.py`; canonical fixture executed in the VM and the comprehensive matrix fixture passed the core AST contract.
- Editor grammar gate passed: `python3 scripts/checks/language/check_vj_editor_grammar_contract.py`.

## VS Code VJ grammar audit matrix completion (2026-07-15)

- The matrix manifest now maps the authoritative `VJLANG-GRAMMAR-001..043` sequence in order; runtime-only and CI-only tasks are explicitly classified instead of being falsely counted as editor features.
- Shared fixture coverage expanded to 19 feature rows, including canonical type composition, fixed/reference/union types, mixed arrays, declaration extensions, `new`/`delete`, and operator methods.
- VS Code parser now owns canonical reference/union/fixed-array parsing, rejects postfix/prefix legacy array types, rejects cross-line `throw`, and parses contextual declaration names plus operator declarations.
- Core formatter now preserves dotted bare module imports (`import std.collections`) instead of emitting the rejected quoted side-effect form.
- Formatter verification now formats the complete shared matrix fixture and reparses it in the VS Code parser with normalized AST equality.
- Snippet verification rejects private helpers, bare `mut`, `use`, and legacy lambda arrows, and requires canonical declaration/import/control-flow coverage.
- Final verification passed: `npm test`, `python3 scripts/checks/language/check_vj_language_contract_ci.py`, and `python3 scripts/checks/language/check_vj_editor_grammar_contract.py`.
- Matrix result: `43/43 audit tasks mapped, 19 feature rows, 0 plugin evidence gaps remain`.
