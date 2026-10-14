# VJ First Release GA Readiness Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-21

This document records the first-release audit against the North Star priority
order. It is an evidence log, not a GA declaration. The release identity
remains `v0.2.0-beta.3` until every public-release gate is closed.

## North Star execution boundary

The active phase is the Portable VJ Language Platform. Grammar, Workflow
Platform, Canvas, and distributed control-plane work must not be used to
redefine or bypass the portable-release gates.

The current local candidate scope is:

- Linux x86_64
- Linux aarch64
- macOS aarch64

macOS x86_64 remains deferred until native Intel Mac or the approved manual
GitHub Actions runner evidence is available. It is neither validated nor
removed from the future four-target production contract.

## Evidence completed on 2026-07-21

### VJ language and compiler contract

- `zig build test-vj-language-contract` passed.
- Native pipeline: `267/267` passed.
- IR builder translation: `25/25` passed.
- Native code generation: `25/25` passed.
- Module system: `60/60` passed.
- Parser bridge comparison: `38` suites, `74` checks passed, `0` failed.
- Documentation example inventory was regenerated and the documentation
  example contract passed.

### VJ Express

- `zig build test-express-stress` passed.
- The stress suite completed 600+ simulated requests.
- The nested-router stress loop passed.
- Stage 11 camelCase audit passed for `stdlib/express`:
  `files_total=23`, `funcs_total=852`, `new_violations=0`.

### VJ Blog

- `make check-vjblog-release-artifacts` passed.
- The real single-instance integration entrypoint passed:
  `vjblog/tests/integration/singleInstanceHost.vj`.
- The latest real run reported `VM execution complete (300544.45ms)` and
  `Total runtime: 481073.48ms`, with no failed checks.
- Stage 11 camelCase audit passed for `vjblog`:
  `files_total=183`, `funcs_total=1800`, `new_violations=0`.

### Release stress gate

- `zig build test-release-stress-suite` passed.
- The repeated stress matrix completed `2350/2350` executions.
- The aggregate result was `60 total, 61 passed, 0 failed`.
- The real Express stress and nested-router entrypoints also completed
  successfully in the same gate.

### Official website

- `npm --prefix website run build` passed.
- `npm --prefix website run lint` passed.
- `make check-website-deployment-contract` passed.
- Root-path and `/vj/` project- Pages builds both passed; the Vite asset base,
  React Router basename, and generated asset URLs matched the selected base
  path.
- The public copy consistently identifies the current line as a prerelease
  and does not claim stable or GA status.
- Repository links and the current VS Code extension version were aligned to
  the maintained repository and package metadata.
- The repository now contains the manual
  `.github/workflows/website-deploy-manual.yml` deployment contract, with
  base-path-aware routing and a 404 fallback. An authenticated attempt to
  enable GitHub Pages returned HTTP 422 because `vjlanguage/vj` is private and
  its current plan does not support Pages. No deployment record, deployed URL,
  or official domain exists, so local build success and the workflow file are
  not online publication evidence.

### VS Code extension

- `npm --prefix vscode-vj run compile:all` passed.
- `npm --prefix vscode-vj run test` passed.
- Grammar contract mapping passed: `43/43` audit tasks, `0` plugin evidence
  gaps.
- The package command produced `vj-language-0.2.27.vsix` with `28 files` and
  `227.3 KB`.
- The package README was re-audited against the grammar contract: retired
  `fn`, `pub fn`, `elif`, and reserved-expression examples were removed from
  the local publishing source. `npm run test && npm run package` passed, and
  the packaged README contains none of those retired examples.
- The packaged server contains runtime files only; development tests,
  `vj_packages`, and packaging scripts are excluded.
- Public completion, hover, signature help, and examples no longer advertise
  unsupported `typeof`, `instanceof`, `new`, or `delete` capabilities.

### Candidate release package

- Explicit `VJ_RELEASE_CHANNEL=candidate` packaging completed from the existing
  target-native stages.
- The candidate output contains exactly three archives:
  `linux-x86_64`, `linux-aarch64`, and `macos-aarch64`.
- `SHA256SUMS` was generated at
  `dist/v0.2.0-beta.3/candidate/SHA256SUMS`.
- Each archive passed the release-stage content contract and generated an SPDX
  SBOM.
- The failed no-argument invocation was correctly rejected by the strict
  four-target production path because this host has no target-compatible
  cross LLVM for the deferred targets. It did not produce a partial production
  package.

### Post-merge manual release run (2026-07-21)

- PR #25 was merged into `main` at commit
  `bdf5cac6ead79f1d5cf15d85f67249a266330ff5`.
- The merged `native-llvm-release-manual.yml` was manually dispatched from
  `main` as run `29821477920`. The workflow reached the registered
  `prepare-release-matrix` job, but GitHub did not start the job because the
  account reported failed recent payments or an exceeded spending limit.
- The run annotation is the authoritative external cause. No target build or
  package step ran, so this failure is not evidence against the corrected
  matrix, compiler, staging, or candidate archive.
- The release workflow is now present on `main` and remains
  `workflow_dispatch` only. Re-run the same candidate dispatch after the
  billing/spending restriction is cleared.

### Release stdlib boundary correction (2026-07-21)

- Candidate archive inspection found `stdlib/std/fnTestLib.vj` in all three
  target archives. This is a repository test helper imported by
  `tests/misc/testCrossModuleFn.vj`, not a public standard-library module.
- The direct cause was directory-level staging: `release_public_stdlib=(std
  express)` copied every file under both source directories, so test helpers
  could silently enter a formal archive.
- The root fix is a file-level `release_public_stdlib_files` allowlist in
  `scripts/build/release/stage_manifest.sh`. `scripts/build/release/stage_artifacts.sh`
  now copies only declared files, and
  `scripts/checks/release/check_release_stage_content_contract.sh` rejects undeclared staged
  files. `express/testing.vj` remains because it is an explicit public Express
  testing API; `std/fnTestLib.vj` is excluded.
- The three stages were regenerated using Linux amd64 and arm64 Docker Compose
  build environments plus the native macOS host. All three stage content
  contracts passed, `fnTestLib.vj` was absent from every stage, and the three
  archives, SPDX SBOMs, and `SHA256SUMS` were regenerated.
- New archive verification passed for Linux x86_64 and Linux aarch64 Ubuntu
  22.04 clean-host smoke and macOS aarch64 clean-PATH smoke.

### Release identity matrix audit (2026-07-21)

- Core VJ release identity remains `v0.2.0-beta.3`, from `VERSION` and the
  portable bundle contract.
- The VS Code extension is an independently versioned package at `0.2.27`,
  with publisher `vj-lang` and extension id `vj-language`. It must not be
  described as the core VJ version unless the release owner deliberately
  changes the versioning contract.
- The website package version `0.0.0` is a build-tool package version, not a
  public product release identity. Public website copy correctly follows the
  core prerelease identity instead.
- `stdlib/express` and `vjblog` follow the core VJ release line and do not
  advertise independent public GA identities.
- This matrix is consistent with the maturity contradiction gate. The open
  issue is publication and owner approval of the final mapping, not a hidden
  code-level version mismatch.

### Repeat external and local release audit (2026-07-21)

- The local website recheck passed `npm run lint` and `npm run build`. The
  production build is valid; Vite emitted only a non-blocking chunk-size
  warning for the main JavaScript chunk.
- The local VS Code extension recheck passed server compilation, parser/LSP
  tests, the `43/43` grammar-contract mapping, dependency audit, and VSIX
  packaging. The generated `vj-language-0.2.27.vsix` contains `28` files and
  is `227.28 KB`.
- The canonical Marketplace URL is
  `https://marketplace.visualstudio.com/items?itemName=vj-lang.vj-language`.
  Its live version is still `0.2.19`; the local candidate is `0.2.27`, so
  public extension publication remains open.
- The repository remains private, has no homepage, and the Pages API returns
  `404`. No official deployed website URL or deployment record exists yet.
- `gh run view 29795746024` shows the latest manual release run failed in
  `prepare-release-matrix` before any target job started. The run has no
  downloadable failed-step log. Remote `main` still exposes only
  `native-llvm-release.yml` and `ci.yml`; the corrected manual workflow is not
  yet converged on the remote default branch. This is external workflow
  registration/source convergence evidence, not evidence of a local compiler
  or package failure.
- The local full parallel release gate completed with `status=OK`, including
  native pipeline `267/267` and the `600/600` quick batch after shared build
  output serialization was added.

### Marketplace publication attempt

- The local `0.2.27` VSIX was rebuilt and passed the package file-list audit.
- `npm run publish` reached the real `vsce publish` step but was rejected by
  Azure DevOps with `TF400813`: the configured Marketplace Personal Access
  Token is not authorized for the publisher resource.
- Therefore the Marketplace listing is not synchronized with the corrected
  local README and must remain an open publication gate.

Current live Marketplace and hosting audit (2026-07-21):

- The public listing at
  `https://marketplace.visualstudio.com/items?itemName=vj-lang.vj-language`
  reports extension version `0.2.19`.
- The locally rebuilt candidate is `0.2.27`, so the published extension is
  behind the candidate and cannot serve as GA plugin evidence.
- `gh api repos/vjlanguage/vj/pages` returns HTTP 404, the repository remains
  private, and its GitHub `homepageUrl` is empty. No public website URL or
  HTTPS deployment smoke evidence is currently established.

### Manual release workflow registration

> Current live-state correction (2026-07-21): the feature-branch manual
> workflow is `workflow_dispatch`-only, but GitHub `main` still contains the
> older `native-llvm-release.yml` and does not yet contain
> `native-llvm-release-manual.yml`. The corrected workflow is therefore not
> published on `main` yet.

- The old `native-llvm-release.yml` workflow registration was manually
  disabled in GitHub after push-triggered runs continued to appear despite the
  source file declaring only `workflow_dispatch`.
- The workflow was moved to
  `.github/workflows/native-llvm-release-manual.yml`; all repository references
  and contract checks now use that path.
- Manual candidate dispatch `29795746024` was accepted and reached
  `prepare-release-matrix`, proving that the invalid job-level `matrix.target`
  expression was removed correctly.
- The run then failed before runner allocation with GitHub's account
  payment/spending-limit error. This is external runner evidence, not a source
  or matrix-contract failure.

Current live-state correction from the 2026-07-21 GitHub API audit:

- The feature-branch `native-llvm-release-manual.yml` contains only
  `workflow_dispatch`, and the local workflow contract is green.
- GitHub `main` still stores the workflow under the older
  `native-llvm-release.yml` path, but the file content is already
  `workflow_dispatch`-only. The renamed `native-llvm-release-manual.yml` path
  is not yet present on `main`; the old workflow registration remains disabled
  in GitHub's workflow registry.
- Dispatch `29795746024` reached `prepare-release-matrix` and failed before
  target-runner allocation because of the account spending-limit condition. It
  is not target-native release evidence.
- The next CI prerequisite is to converge the workflow path/registration on
  `main`, then dispatch the manual-only workflow from `main` after runner
  billing limits permit allocation. The current evidence does not prove a
  target-native run, regardless of the trigger declaration.

### Shared native-build output serialization correction (2026-07-21)

- The first parallel audit invocation failed with exit code `2` inside
  `test_native_pipeline` at
  `native_pipeline_runs_unknown_callee_any_array_closure_escape_contract`.
  The linker reported unaligned Mach-O archive members and an unreadable
  `libvj_stdlib_native.o`.
- The same fixture passed when run alone, proving that the language/native
  lowering path was not the direct fault. The direct cause was concurrent
  release checks rewriting shared `$VJ_ARTIFACT_ROOT/lib` archives and objects while the
  native pipeline was linking them.
- Root cause was missing ownership serialization for the canonical build
  output directory. `scripts/lib/maintenance/with_vj_build_lock.py` now holds a repository-keyed
  `fcntl` lock around shared Zig build commands, and `Makefile` exposes that
  owner through `VJ_BUILD` for candidate tests, auxiliary tools, and the
  candidate release matrix.
- The lock-preserving concurrent rerun observed the native pipeline at
  `267/267` passed. The auxiliary-tool, candidate-test-gate, declared-gates,
  and GA release-matrix contract checkers also returned `status=OK`.

### Second audit pass and release-contract repairs (2026-07-21)

- The candidate release matrix was re-audited against the North Star scope.
  `build.zig` now excludes only deferred `macos-x86_64` from the active
  three-target candidate wrapper while preserving the four-target production
  wrapper. `make check-release-candidate-build-matrix`,
  `make check-release-candidate-matrix-binaries`, and
  `make check-release-ga-release-build-matrix` passed.
- The macOS linker-stage root cause was fixed: the staging script no longer
  requires nonexistent `liblld*.dylib` files and instead validates the staged
  LLD executable with `otool -L` and its non-system dependency closure.
- Candidate packaging was rerun from the staged target-native inputs. It
  emitted exactly the three candidate archives and SPDX SBOMs. The companion
  `shasum -a 256 -c dist/v0.2.0-beta.3/candidate/SHA256SUMS` completed with all
  three archives `OK`.
- The evidence archive was repaired with concrete artifact, checksum,
  release-note, compatibility-review, and validation-log references.
  `make check-release-candidate-evidence-archive-contents` and
  `make check-release-ga-realistic-app-evidence-archive` passed.
- GA onboarding and realistic-application checkers were synchronized with the
  already-closed authoritative launch-gate children. Their focused checks
  passed. After correcting the obsolete historical-progress expectation in
  `scripts/checks/release/check_release_ga_archive_evidence.py`, the complete
  `make check-release-ga-archive-evidence` aggregate passed with `final_exit=0`.
- The language/runtime audit also closed a real root cause: interface runtime
  identity now uses a deterministic canonical-name hash rather than an
  allocation address, with a focused stability regression. The W15 harness
  keeps fixture-only cases explicitly quarantined instead of treating them as
  release evidence. The current release checker family was synchronized from
  literal `zig` commands to the configured `$(ZIG)` owner across 39 scripts.

## Remaining quantified GA work

1. `1` release identity blocker: the public version is still
   `v0.2.0-beta.3`, not a GA version.
2. `1` target acceptance blocker: macOS x86_64 native evidence is deferred.
3. `1` publication blocker: the Marketplace package must be published with a
   publisher-authorized PAT and verified against the local `0.2.27` VSIX;
   local packaging is not publication evidence.
4. `1` external release-evidence blocker: the manual GitHub Actions release
   workflow must be run when runner/billing availability permits. It remains
   optional for local development but required for the official CI evidence
   record.
5. `1` future target blocker: macOS x86_64 native acceptance remains deferred
   for the four-target production contract.
6. `1` website publication blocker: the current private-repository plan cannot
   enable GitHub Pages (`HTTP 422`). Choose an eligible public/paid Pages plan
   or an external static host/domain, then verify the deployed build against
   the same release commit.

## Current conclusion

The language, Express, VJ Blog, website, VS Code extension, and current
three-target candidate package have passed the available local first-release
checks. The project is not yet GA because the release identity, Marketplace
publication, official workflow evidence, and deferred macOS x86_64 evidence
are still open. No plan or public page may claim a completed GA release until
those gates have current evidence.

## Next exact task

Close the next open public surfaces in order: obtain publisher-authorized
Marketplace credentials and publish/verify the VS Code package, then choose and
verify official website hosting against the same release commit. Do not start
grammar or workflow implementation before the portable release task is closed
or explicitly blocked by the deferred external evidence.
## Final audit pass evidence (2026-07-21)

This pass re-ran the North Star release checks after fixing the remaining local contract failures. The aggregate result is now green:

- `python3 scripts/checks/language/check_vj_doc_examples.py --write` refreshed the documentation-example inventory after the public-doc updates: 684 fenced blocks, 668 executable candidates, 40/40 contract candidates, and 10/10 grammar candidates.
- `zig build test-vj-language-contract` passed with the native pipeline at 267/267 and function-type syntax at 19/19.
- `make check-release-ga-maturity-contradictions` passed.
- `make check-release-artifact-contract check-release-shipped-artifact-smoke check-release-vjfmt-tool-contract` passed.
- `make check-release-ga-archive-evidence` passed with `final_exit=0`, including the candidate archive, dependency/install checks, negative/security contracts, realistic application archive lane, checksum/SBOM evidence, and stable evidence-archive contents.

Root causes fixed in this pass:

- Normal `$VJ_ARTIFACT_ROOT/bin` CLI tools had only cache-relative dynamic-library search paths; `build.zig` now gives the main CLI auxiliary tools the same relocatable `@loader_path/../lib` or `$ORIGIN/../lib` contract used by staged layouts.
- The public maturity checker required the canonical current-milestone wording that README lacked; README and FAQ now use the same prerelease/Stage 9 identity contract.
- The `vjfmt` release checker did not recognize the real explicit `install_vjfmt_artifact` dependency used by `build.zig`; the checker now validates that actual install path without widening the public bundle.
- The documentation-example inventory was stale after documentation changes; it is regenerated through the supported `--write` path and verified by both contract compilation lanes.
- The standalone `bench-express` target had an incomplete source closure: its VM teardown referenced Workflow IR and its VM runtime referenced the network proxy loader without compiling those owning sources. `build.zig` now includes both sources in that target.
- The benchmark run step previously executed the cache-resident binary while the network backend was installed under the formal `$VJ_ARTIFACT_ROOT/lib/vj` layout. `build.zig` now runs the installed `$VJ_ARTIFACT_ROOT/bin/bench_express` and depends on the installed network backend, so the benchmark exercises the same package-relative module contract as the release CLI.
- The exact canonical Express run passed with `run_small_prod_app_cycle` at `892998350.40 ns` vs `2736545666.60 ns` (`-67.37%`), `run_nested_router_error_cycle` at `864280966.60 ns` vs `2698126816.80 ns` (`-67.97%`), and the non-blocking profile watchpoint at `2993413441.60 ns` vs `6142949391.80 ns` (`-51.27%`). The obsolete `+8.14%` local observation is no longer release evidence.
