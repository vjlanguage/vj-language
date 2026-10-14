# VJ Stage Five — Minimum Package Ecosystem

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-040.1`, `VJLANG-LT-040.2`, `VJLANG-LT-040.3`,
`VJLANG-LT-040.4`, `VJLANG-LT-040.5`  
**Status:** Minimum package ecosystem frozen for Stage Five foundation.
Public remote registry/auth remains explicit future scope (`040.4`).

## 040.1 Package identity, versions, manifests, lock files
(`VJLANG-LT-040.1`)

| Artifact | Ownership |
|---|---|
| Package identity | `(name, semantic version)` |
| Manifest | `vj.json` — direct deps / scripts / metadata |
| Lock file | `vj.lock` — resolved identity/version/source/dependency graph |
| Install tree | `vj_packages/<name>` |

Authority: `docs/plan/vj-language-module-package-ffi-contract-2026-07-29.md` and
`docs/features/package-manager.md`. `vjpm` remains a source/dev-install tool;
it is not a public release-bundle binary (`038`/`039`).

The source module resolver keeps `vj_packages/` as the VJPM-owned install tree
and also recognizes `node_modules/` relative to the discovered project root.
For a bare package specifier, it now reads the package's `vj.json` or
`package.json` entry field (`vjMain` first, then `main`) and resolves a safe
`.vj` source entry. The resolver supports scoped package names, package
subpaths, and nearest-ancestor `node_modules` lookup from the importing source
file, so a package's own dependency tree is independent of the application's
current working directory. The file-backed publish validation lane copies the
package source closure (including sibling VJ modules and runtime assets) while
excluding installed/generated trees; it does not claim a public npm registry.
This is the filesystem and entry-point seam for the later npm-style transition;
`exports`, namespace mapping, lockfile ownership, and public registry/publication
remain future contract work.

## 040.2 Checksums, cache, offline install, failure recovery
(`VJLANG-LT-040.2`)

| Concern | Contract |
|---|---|
| Checksums | Lock entries record source digests/identity for reinstall fidelity |
| Cache | `vjpm cache clean` clears project cache; cache is not a second source of truth vs `vj.lock` |
| Offline / local | Staged local packages and `VJPM_REGISTRY=file://...` are the supported offline lanes |
| Failure recovery | Missing registry fails closed (no placeholder packages); frozen install rejects manifest drift |

## 040.3 Local/file sources and dependency closure
(`VJLANG-LT-040.3`)

Verified by `zig build -Dre2=false test-package` (package + CLI suites), including:

- transitive dependency recording in `vj.lock`
- file-registry install/publish round-trip
- staged local package without registry
- frozen install drift rejection

## 040.4 Public registry and authentication — future scope
(`VJLANG-LT-040.4`)

| Item | Status |
|---|---|
| Public remote registry | Future ecosystem work; not required for Stage Five minimum |
| Authenticated registries | Rejected by Stage 9 `vjpm` (`non_file` registry fails closed) |
| npm-style transition path | Explicitly later; public onboarding stays on release `bin/vj` |

## 040.5 Package VM/native and clean-environment fixtures
(`VJLANG-LT-040.5`)

| Fixture | Evidence |
|---|---|
| Native package suite | `zig build -Dre2=false test-package` (the package suite does not own the optional RE2 backend) |
| Clean-env package smoke | `scripts/checks/stages/check_vj_stage_five_package_clean_env.sh` — temp project + `env -i` `vjpm` file-registry install |

Language VM/native product fixtures remain Stage Four; package ecosystem proof
is the `vjpm`/lockfile lane above.

## Forbidden

1. Claiming a public hosted registry from this gate.
2. Shipping `vjpm` inside portable release stages.
3. Creating placeholder packages when install fails.

## Verification

```text
make check-vj-stage-five-package-ecosystem
```
