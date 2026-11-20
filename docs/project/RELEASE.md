# Release Process

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the release process for the VJ Language project, including versioning, building, testing, and publishing releases.

## Table of Contents

- [Overview](#overview)
- [Release Types](#release-types)
- [Version Numbering](#version-numbering)
- [Release Schedule](#release-schedule)
- [Pre-Release Checklist](#pre-release-checklist)
- [Release Procedure](#release-procedure)
- [Post-Release](#post-release)
- [Hotfix Process](#hotfix-process)
- [Automation](#automation)

---

## Overview

### Principles

1. **Predictable**: Regular release cadence
2. **Quality**: Every release is well-tested
3. **Documented**: Clear changelog and notes
4. **Automated**: Minimal manual intervention
5. **Reproducible**: Builds can be recreated

## Canonical Release-Readiness Owner

For Stage 9, the canonical release-readiness document path is `docs/project/RELEASE.md`.

Use this document as the single current top-level owner for public release-readiness truth; narrower docs may define queue details or subsystem-specific gates, but they should route current release-status readers back here instead of competing with it.

README, FAQ, stage overviews, release-governance docs, and other contributor-facing status surfaces should either quote the relevant owner sections below or point back to this document path.

Run `make check-release-readiness-owner` after editing this section, `docs/README.md`, or `docs/stages/stage9-product-release-todo.md` so the canonical Stage 9 release-readiness path stays explicit.

## Current Distribution Contract (2026-07-18)

This section supersedes older current-looking platform, tool-bundle, and
automatic-trigger wording elsewhere in this historical release record.

- The native-release workflow is manual-only (`workflow_dispatch`) with two
  channels: the current local candidate builds `macos-aarch64`, `linux-x86_64`,
  and `linux-aarch64`; production additionally requires `macos-x86_64`.
  Windows is outside the current published-release scope.
- A candidate archive is not automatically a portable public release. It must
  first pass dependency closure, relocation, clean-host execution, signing,
  checksum, and SBOM gates.
- Developer instructions that install Zig, LLVM, Homebrew, APT packages, or
  build tools apply only to source checkouts. A promoted archive must work on a
  clean supported host without those prerequisites.
- The formal portable-release stage carries only the `vj` product entrypoint.
  `vjc`, `vjbuild`, `vjfmt`, and `vjdoc` remain explicit source/developer
  install-lane tools, while `vjpm` remains source/developer-only and all are
  deliberately absent from the public bundle. The current local candidate
  remains gated on its three native targets and dependency-closure
  verification; `NATIVE-PLATFORM-002`, `RLS-001`, and `RLS-007` are deferred
  until August 2026 before four-target production publication.
- The selected LLVM delivery model is a bundled target-matched shared library
  closure in `lib/`: release executables resolve it through a relative loader
  path, and every non-system dependency of that closure is copied and rewritten
  into the same directory before signing. A release must reject Homebrew, APT,
  CI-runner, source-checkout, and other build-machine paths in that graph.
- The forward release architecture and its task status live in
  [`docs/plan/vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md).
Do not use historical matrix tables below as evidence that a target or tool
is currently published.

## VJ Introspection Compatibility Contract (schema v13)

The introspection metadata contract is release-gated by
`docs/plan/vj-language-introspection-contract-2026-08-05.md`.

- `minimal`, `standard`, and `full` are explicit artifact profiles. Consumers
  must tolerate profile-erased optional data and must never fabricate it.
- Runtime registration accepts the declared schema only and fails closed on
  malformed or newer metadata; IDs are never silently reinterpreted.
- The canonical fixture budgets are 8 KiB metadata for minimal, 128 KiB for
  standard, 192 KiB for full, 10 seconds per profile build, and 2 seconds for
  metadata inspection.
- VM and native artifacts use the same serialized metadata parser and must pass
  `tests/misc/testReflectFullMetadata.vj`, `tests/misc/testNamedOverloads.vj`,
  and the product fixture matrix.
- Release readiness runs:
  `python3 scripts/checks/language/check_vj_language_introspection_contract.py`,
  `python3 scripts/checks/language/check_vj_introspection_security.py`,
  `python3 scripts/checks/language/check_vj_introspection_budget.py`,
  `python3 scripts/checks/language/check_vj_introspection_release.py`, and
  `python3 scripts/checks/language/check_vj_introspection_lsp_manifest.py`.

No release may claim reflection maturity while any of these gates or the
requirement-by-requirement acceptance matrix is stale.

### Legacy Stage 9 matrix rule

Many later sections preserve pre-2026-07-18 Stage 9 proof history, including
five-target matrices, `release-windows-x86_64`, `vj.exe`, ZIP examples, raw
`zig-out/` smoke paths, and automatic-release examples. Those sections are
**frozen historical evidence**, not executable current release instructions.
They must not be copied into workflows, release commands, supported-platform
claims, or new checklists. The current operation manual is
[`docs/guides/native-llvm-release.md`](../guides/native-llvm-release.md), and
the current delivery gates remain in the portable-release architecture plan.

## Release-Readiness Summary Contract

Use this section as the single owner for the Stage 9 product child `define which status dimensions it must summarize: blockers, current maturity, supported surfaces, pending gates, latest evidence`.

Use this section as the single owner for the Stage 9 GA child `the release-readiness owner keeps the fixed five-dimension summary contract: current blockers, current maturity, supported surfaces, pending gates, latest evidence`.

This canonical owner must always summarize the current Stage 9 release status through these five dimensions only:

- `Current blockers`: the launch-blocking work that still prevents RC/GA truthfulness
- `Current maturity`: the truthful public maturity/release state for the current line
- `Supported surfaces`: the public product surfaces that are currently within the supported contract
- `Pending gates`: the still-open checklists that must close before the public line can advance
- `Latest evidence`: the most recent focused verification or archived evidence that proves the current status

Treat the sections below as the fixed owner lanes for those dimensions:

| Status dimension | Canonical owner lane in this document | Current routing contract |
| --- | --- | --- |
| Current blockers | [Current Public Release State](#current-public-release-state) plus the launch-blocking queue docs referenced there | Summarize only the active Stage 9 blockers that still prevent truthful RC/GA claims; route queue detail to `docs/stages/stage9-ga-launch-gate.md` and `docs/stages/stage9-product-release-todo.md` |
| Current maturity | [Current Public Release State](#current-public-release-state), [Current Public Maturity Model](#current-public-maturity-model), and [Canonical Release-Maturity Terms](#canonical-release-maturity-terms) | Keep public maturity wording on the current Alpha / early Beta prerelease line until those owner sections change together with the real gate status |
| Supported surfaces | [Release Artifact Layout](#release-artifact-layout), [CLI Version Identity](#cli-version-identity), [Release Identity Consistency](#release-identity-consistency), and the Express API tier contract owned by `docs/stages/stage9c-express-commercial-readiness.md` | Summarize only the currently supported release-line artifact, CLI, and framework surfaces; route detailed Express tier ownership back to the Stage 9C owner |
| Pending gates | [Changelog Unreleased Boundary](#changelog-unreleased-boundary) plus the still-open release queues it points to | Route open gate detail to `docs/stages/stage9-ga-launch-gate.md`, `docs/stages/stage9-product-release-todo.md`, and `docs/stages/stage9c-express-commercial-readiness.md` instead of duplicating checklist truth here |
| Latest evidence | [Current Release Notes Truth Surface](#current-release-notes-truth-surface) plus the latest archived/current proof docs it references | Name the latest focused verification or archived release evidence that supports the current status, and route deeper proof history to the owning Stage 9 queue or archive doc instead of writing a second evidence log here |

Run `make check-release-readiness-summary` after editing this contract, the owner sections it cites, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, or `docs/CONTRIBUTING.md` so the five-dimension release-readiness summary boundary stays executable.

## Adjacent Release-Readiness Doc Status

Use this section to keep nearby release/governance docs from drifting back into parallel top-level status owners.

| Document | Status | Contract |
| --- | --- | --- |
| `docs/project/RELEASE.md` | Canonical current owner | This is the only top-level current release-readiness owner for Stage 9 status, maturity, supported surfaces, pending gates, and latest evidence. |
| `docs/project/VERSIONING.md` | Reference-only | Keep SemVer/prerelease mechanics and version-policy explanation here, but route current Stage 9 release status, release identity, maturity, and gate truth back to this document. |
| `docs/project/CHANGELOG.md` | Archive/reference only | Keep this file as an archive pointer only; the active changelog/release-notes lane stays on the repository-root `CHANGELOG.md`. |

Run `make check-release-readiness-doc-status` after editing this section, `docs/project/VERSIONING.md`, `docs/project/CHANGELOG.md`, or `docs/stages/stage9-product-release-todo.md` so adjacent release docs stay in their canonical/current versus reference/archive lanes.

## Public Release Truth-Source Status

Use this section to classify the high-traffic public docs that mention maturity or release status, so they stop competing with the Stage 9 release owner.

| Document | Status | Contract |
| --- | --- | --- |
| `README.md` | Current summary/entrypoint | Keep this file as the top-level public repo summary, but quote current maturity/release wording from this document and route deeper status questions back here. |
| `docs/README.md` | Current docs index | Keep this file as the documentation landing index, but surface `docs/project/RELEASE.md` as the canonical Stage 9 release-readiness owner instead of acting like a parallel status owner. |
| `docs/guides/FAQ.md` | Current explainer/reference | Keep FAQ answers user-facing, but route release status, version identity, supported platforms, and maturity wording back to this document. |
| `docs/stages/README.md` | Historical/current roadmap index | Keep this file as the stage-history and roadmap overview, but treat stage completion as implementation breadth/history and route public release-readiness truth back to this document. |
| `docs/project/RELEASE.md` | Canonical current owner | This remains the only top-level current owner for Stage 9 release-readiness truth across maturity, release status, supported surfaces, pending gates, and latest evidence. |

Run `make check-release-doc-truth-source-status` after editing this section, `README.md`, `docs/README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, or `docs/stages/stage9-product-release-todo.md` so public truth-source status stays executable.

## Archive/Reference Public Doc Status

Use this section to mark still-linked archive/reference docs clearly, so readers do not mistake them for current Stage 9 release owners.

| Document | Status | Contract |
| --- | --- | --- |
| `docs/guides/README.md` | Archive/reference only | This is a historical placeholder guide index, not the maintained documentation landing page; use `docs/README.md` for the current docs index and route release-readiness truth back to this document. |
| `docs/express/KNOWN_ISSUES.md` | Archive/reference only | This is a historical Express bug audit log, not the current supported API or blocker owner; use `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, and `docs/stages/stage9c-express-commercial-readiness.md` for current framework contract and open blockers. |

Run `make check-release-archive-reference-doc-status` after editing this section, `docs/guides/README.md`, `docs/express/KNOWN_ISSUES.md`, `docs/README.md`, or `docs/stages/stage9-product-release-todo.md` so archive/reference doc status stays explicit.

## Canonical Release Truth-Source Proof

Treat `make check-release-source-of-truth` as the aggregate Stage 9 proof that one obvious release-readiness source of truth is both named and maintained.

Treat this section as the canonical owner for the Stage 9 GA child `overlapping release-adjacent docs stay reference/archive only instead of competing as current owners`.

This aggregate lane must keep the canonical current-owner path, the current public release-state wording, the fixed release-readiness summary contract, the adjacent-doc status boundary, the public truth-source status registry, and the archive/reference status registry green together before the GA launch gate may treat release-truth ownership as closed.

Run `make check-release-source-of-truth` after editing `docs/project/RELEASE.md`, `README.md`, `docs/README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/project/VERSIONING.md`, `docs/project/CHANGELOG.md`, or the Stage 9 release-truth queue docs so the whole truth-source lane stays executable instead of depending on scattered per-doc checks.

### Release Artifacts

Each release includes:
- Compiler binaries for all platforms
- Standard library source
- Documentation
- Release notes
- Checksums

### Release Artifact Layout

Release artifacts are published as an unpacked bundle whose root is the release identity.
The bundle layout is the same across supported platforms so users and release scripts can rely on one contract.

Every published `<release-identity>/` bundle root must expose the same public paths: `bin/`, `lib/`, `stdlib/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.
The shipped `vj` executable lives only under `bin/`; it must not be duplicated at the bundle root, hidden under an extra target-named subdirectory, or wrapped in a second nested archive root.
The bundled `docs/` directory is the only public documentation subtree inside each target-specific archive. Retained acquisition evidence under `docs/plan/evidence/` is excluded from the bundle; it is repository evidence, not a shipped release payload.
`SHA256SUMS` is a release-publication companion file that lives beside the published `vj-<version>-<target>.<ext>` assets, not inside every target-specific bundle root.
The required shipped executable is `vj` on Unix-like targets and `vj.exe` on Windows targets.
`vjpm` is not a release artifact and must remain absent from `bin/`.

| Path | Bundle contract |
| --- | --- |
| `bin/vj` (or `bin/vj.exe`) | Required shipped executable path inside the target-specific bundle |
| `lib/` | Required native-build runtime assets; dependency-closure and loader-path proof remains mandatory before publication |
| `stdlib/std/`, `stdlib/express/` | Required public standard-library surface; fixture and experimental root modules are forbidden |
| `docs/` | Required bundled documentation subtree; do not create parallel target-specific doc roots elsewhere in the archive |
| `CHANGELOG.md` | Required release-line changelog copy at the bundle root |
| `VERSION` | Required exact release version string at the bundle root |
| `VERSION-NOTES.md` | Required release-specific notes at the bundle root, including supported targets and explicit exclusions |
| `SHA256SUMS` | Publish beside the archived release assets as a release-level companion; do not duplicate it inside every target-specific bundle root |

If a file is not part of this public bundle contract, it should stay out of the release root.

For the current `v1.0.0-beta.1` candidate lane, the declared publish targets
are `linux-x86_64`, `linux-aarch64`, and `macos-aarch64`. Each candidate target
requires successful native stage evidence and is listed in its three-entry
`SHA256SUMS` manifest before it is advertised as downloadable. Production adds
`macos-x86_64` only after physical Intel or manual `macos-15-intel` evidence is
available. Windows is outside the published release matrix.

Release packaging requires Zig `0.16.x` only on build machines; downloaded
formal archives must not require Zig or a repository checkout.

---

## Release Types

### Major Release (X.0.0)

**Frequency**: Annual (or as needed)
**Contains**:
- Breaking changes to language or API
- Major new features
- Significant internal redesigns

**Process**:
1. Feature freeze 4 weeks before release
2. Beta release for community testing
3. Release candidate (RC) 2 weeks before
4. Final release

### Minor Release (0.X.0)

**Frequency**: Monthly
**Contains**:
- New features (backward compatible)
- Performance improvements
- Non-breaking enhancements

**Process**:
1. Feature freeze 1 week before
2. Release candidate optional
3. Final release

### Patch Release (0.0.X)

**Frequency**: As needed
**Contains**:
- Bug fixes
- Security patches
- Documentation fixes

**Process**:
1. Fix validated on main
2. Cherry-pick to release branch
3. Release immediately (for security)

### Pre-Releases

| Type | Format | Purpose |
|------|--------|---------|
| Alpha | v0.1.0-alpha.1 | Early testing |
| Beta | v0.1.0-beta.1 | Feature complete, needs polish |
| RC | v0.1.0-rc.1 | Final testing before release |

---

## Version Numbering

### Semantic Versioning

```
MAJOR.MINOR.PATCH[-PRERELEASE][+BUILD]

Examples:
  0.1.0        - First development release
  0.2.0-alpha  - Alpha of second minor
  0.2.0-beta.1 - First beta of 0.2.0
  0.2.0-rc.1   - Release candidate
  0.2.0        - Stable release
  0.2.1        - Patch release
  1.0.0        - First stable major release
```

### Version Rules

| When to bump | Condition |
|--------------|-----------|
| MAJOR | Breaking changes to public API |
| MINOR | New features, backward compatible |
| PATCH | Bug fixes only |

### Version in Code

Version is defined in:
- `include/vj/version.hpp`
- `build.zig`
- `package.json` (if applicable)

```c
// include/vj/version.hpp
#define VJ_VERSION_MAJOR 1
#define VJ_VERSION_MINOR 0
#define VJ_VERSION_PATCH 0
#define VJ_VERSION_PRERELEASE "beta.1"  // Empty for stable

#define VJ_VERSION_STRING "1.0.0-beta.1"
```

## CLI Version Identity

The canonical Stage 9 CLI release identity lives in `include/vj/version.hpp`.

The first line of `$VJ_ARTIFACT_ROOT/bin/vj --version` must match `VJ_CLI_VERSION_LINE`; `VERSION`, `VJ_VERSION_STRING`, and `VJ_RELEASE_TAG` must identify the same release, and a tag at `HEAD` must match it.

`src/main.cpp` reads the CLI identity from that header.

Run `make check-release-cli-version-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, or release-identity wording so the built CLI output stays tied to one C++ owner.

## Auxiliary Tool Version Identity

The current Stage 9 release identity for shipped and maintainer-built binaries stays on the same canonical owner: `include/vj/version.hpp`.

For the current release family, `$VJ_ARTIFACT_ROOT/bin/vjc --version`, `$VJ_ARTIFACT_ROOT/bin/vjbuild --version`, `$VJ_ARTIFACT_ROOT/bin/vjfmt --version`, `$VJ_ARTIFACT_ROOT/bin/vjpm --version`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc --version` must each print the same `v1.0.0-beta.1` release tag on their first line instead of carrying tool-local hardcoded version numbers.

`vjc`, `vjbuild`, `vjfmt`, and `vjdoc` are stable tools in the portable release
bundle as well as maintainer-built binaries; `vjpm` remains source/developer
only. All five `--version` identities remain part of the release-truth surface
so candidate docs, unpacked-bundle operation, and source/dev-install flows do
not advertise a different release family than the main `vj` binary.

Run `make check-release-aux-tool-version-identity` after editing `include/vj/version.hpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, or release-identity wording so the maintainer-built auxiliary binaries stay synchronized with the current Stage 9 release identity.

## Release Identity Consistency

The current Stage 9 release identity is `v1.0.0-beta.1`.

Treat `include/vj/version.hpp` as the canonical owner for the exact current release tag string, version string, and CLI version line.

`CHANGELOG.md` must carry the matching current release heading `## [v1.0.0-beta.1] - 2026-08-23` instead of leaving that identity only under `Unreleased`.

`VERSION` must contain exactly `v1.0.0-beta.1`, and `VERSION-NOTES.md` must name that same release identity at the top of the file.

Published artifact naming must reuse that same release tag through the canonical `vj-<version>-<target>` identity, so `v1.0.0-beta.1` maps to staged or uploaded assets like `vj-v1.0.0-beta.1-macos-aarch64.tar.gz`.

Run `make check-release-identity` after editing `include/vj/version.hpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, or release-identity wording so tag/changelog/artifact naming stay on one owner contract.

## Canonical Build Output And Checked-In Release Identity Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `build outputs and checked-in release identity mirrors stay on the same current `v1.0.0-beta.1` line` under `Decide the actual version series and make docs/build outputs consistent`.

The canonical closure proof for that child is `make check-release-build-output-identity`.

That aggregate lane must rerun `make check-release-cli-version-identity`, `make check-release-aux-tool-version-identity`, and `make check-release-identity` together so the built `vj` CLI lane, the built auxiliary-tool lane, and the checked-in release-identity mirror lane all stay on one current `v1.0.0-beta.1` line instead of drifting across separate proofs.

Run `make check-release-build-output-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, or contributor-facing release-identity wording so this GA build-output/mirror lane stays executable.

Treat `CLI Version Identity`, `Auxiliary Tool Version Identity`, and `Release Identity Consistency` as the focused downstream owners for the three child lanes. This aggregate lane closes only the exact Stage 9 GA child about keeping built outputs and checked-in release-identity mirrors on the same current line.

## Canonical Version Source Set

Use this block as the single release-governance owner for where the current Stage 9 version values come from.

- `include/vj/version.hpp` is the canonical compiled source for the current release family: `VJ_VERSION_MAJOR`, `VJ_VERSION_MINOR`, `VJ_VERSION_PATCH`, `VJ_VERSION_PRERELEASE`, `VJ_VERSION_STRING`, `VJ_RELEASE_TAG`, and `VJ_CLI_VERSION_LINE`.
- `VERSION` is the audited checked-in mirror for the exact current release tag string that release bundles and release-prep commands surface at the repository root.
- `CHANGELOG.md` and `VERSION-NOTES.md` are the audited checked-in mirrors for the same current release identity on the active release-notes lane.
- `docs/project/RELEASE.md` and `docs/project/VERSIONING.md` may explain policy, rules, and examples, but they are not independent current-version owners and must not hardcode a competing checked-in release identity.
- If the current release identity changes, update the canonical source and every audited mirror in the same change instead of introducing a second hardcoded current-version source in `build.zig`, `src/main.cpp`, `src/repl/repl.cpp`, docs, or release scripts.

Run `make check-release-version-sources` after editing `include/vj/version.hpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, or contributor-facing claims about where the current Stage 9 version values come from.

## Canonical Version Sync Flow

Use this block as the single release-governance owner for how the current Stage 9 release identity propagates from the canonical source into binaries, docs, tags, and published artifacts.

1. Update `include/vj/version.hpp` first: `VJ_VERSION_STRING`, `VJ_RELEASE_TAG`, and `VJ_CLI_VERSION_LINE` are the source values that every downstream surface must follow.
2. Re-sync the compiled binary surfaces in the same change: `src/main.cpp` and `src/repl/repl.cpp` must keep consuming `vj/version.hpp`, and `$VJ_ARTIFACT_ROOT/bin/vj --version` must emit the same first-line identity as `VJ_CLI_VERSION_LINE`.
3. Re-sync the audited checked-in mirrors in the same change: `VERSION` must equal `VJ_RELEASE_TAG`, `CHANGELOG.md` must carry the matching current release heading, and `VERSION-NOTES.md` must name that same release identity at the top of the file.
4. Re-sync the tag and publication surfaces in the same change: the release branch name, annotated git tag, GitHub release target, and published `vj-<version>-<target>` archive names must all reuse that same `<release-identity>` string instead of inventing a parallel manual tag.
5. Do not update changelog, release notes, branch/tag examples, archive names, or checksum-publication examples from an ad-hoc string that bypasses `include/vj/version.hpp`; if the source identity changes, every downstream mirror and publication surface above must move together in that same change.

Run `make check-release-version-sync` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, or release-procedure wording about branch/tag/archive naming so the Stage 9 version-sync chain stays executable.

## Canonical Version Source Truth Proof

Use this section as the single release-governance owner for the Stage 9 product parent `Ensure version values are updated from one canonical source or one audited set of sources`.

The canonical closure proof for that parent is `make check-release-version-source-truth`.

That aggregate lane must rerun `make check-release-version-sources` and `make check-release-version-sync` together so the canonical source-set rule and the downstream sync chain stay green on the same current release identity instead of being treated as two unrelated governance notes.

Treat `Canonical Version Source Set` and `Canonical Version Sync Flow` as the focused downstream owners for the child lanes. This aggregate lane closes only the exact Stage 9 product parent about current version-source ownership and propagation.

Run `make check-release-version-source-truth` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `VERSION`, `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/RELEASE.md`, release-procedure branch/tag/archive wording, or contributor-facing claims about current version-source ownership and sync.

## Canonical Version Consistency Checks

Use this block as the single release-governance owner for which version-consistency checks must be automated before a candidate build, branch, tag, or release draft is treated as ready.

Use this section as the single owner for the Stage 9 product parent `Add automation or scripts to validate version consistency before tagging`.

Use this section as the single owner for the Stage 9 product child `version strings and release docs stay in sync`.

- `make check-release-public-doc-maturity`: proves README, FAQ, stage docs, Express docs, and changelog keep the same current release identity and maturity line as the canonical Stage 9 owner docs.
- `make check-release-cli-version-identity`: proves the built `vj --version` first line still matches `VJ_CLI_VERSION_LINE` from `include/vj/version.hpp`.
- `make check-release-aux-tool-version-identity`: proves the built auxiliary-tool binaries (`vjc`, `vjbuild`, `vjfmt`, `vjpm`, `vjdoc`) all print the same current `VJ_RELEASE_TAG` from `include/vj/version.hpp` on their first `--version` line.
- `make check-release-identity`: proves the current release tag, changelog heading, `VERSION`, `VERSION-NOTES.md`, and published `vj-<version>-<target>` artifact naming all stay on the same release identity.
- `make check-release-version-sources`: proves `include/vj/version.hpp` remains the canonical compiled source while `VERSION`, `CHANGELOG.md`, and `VERSION-NOTES.md` remain audited mirrors instead of competing owners.
- `make check-release-version-sync`: proves the current release identity still propagates from `include/vj/version.hpp` through the built CLI, audited mirrors, and branch/tag/archive naming rules.

Run `make check-release-version-consistency` as the canonical pre-tag docs/version/changelog consistency lane for the current Stage 9 release identity.

The canonical closure proof for that child is `make check-release-version-consistency`.

Public release-governance docs should either quote this exact automated check set directly or link back to this section as the canonical owner for Stage 9 version-consistency automation.

Run `make check-release-version-consistency-policy` after editing this section or contributor-facing wording about which version-consistency checks are mandatory before tagging so the required automated check set stays explicit.

## Canonical Enforceable Version Policy Proof

Use this section as the single owner for the Stage 9 product parent `version policy is enforceable, not aspirational`.

The canonical closure proof for that parent is `make check-release-enforceable-version-policy`.

That aggregate lane must rerun `make check-release-version-consistency` and `make check-release-pre-tag-evidence-sync` together so the current release identity, audited version mirrors, public maturity/version wording, maintainer pre-tag evidence requirements, candidate evidence archive, and final GA review handoff all stay executable on one maintained Stage 9 version-policy lane.

Treat `Canonical Version Consistency Checks` and `Canonical Maintainer Pre-Tag Evidence Synchronization` as the focused child owners for the compiled/mirrored release-identity lane and the maintainer proof-and-handoff lane. This aggregate lane closes only the product parent itself; it does not replace those more focused owners.

Run `make check-release-enforceable-version-policy` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, Stage 9 queue wording for version policy, or contributor-facing wording about how release-version policy is enforced before tagging.

## Current Public Release State

The truthful current public release state is: VJ is not yet public GA; the active public line is the Stage 9 prerelease `v1.0.0-beta.1` on the Alpha / early Beta track.

Public docs must not describe the current line as `1.0.0`, "production-ready", or as a finished GA/stable release while the Stage 9 launch-blocking work remains open.

FAQ, README, stage overviews, Express docs, release notes, and other contributor-facing maturity surfaces must either quote this release-state wording directly or route readers back to this section as the canonical owner.

Run `make check-release-current-state` after editing this section, `docs/guides/FAQ.md`, or other contributor-facing maturity wording so the public release-state claim stays tied to one canonical owner.

## Scoped Stage 9 GA Tracker

Use this section as the live Stage 9 replacement for the retired `WEEK19_ISSUE_TRIAGE.md` P0/P1 wording when the current candidate checklist asks for `Confirm zero open P0/P1 issues in the scoped release tracker`.

For the current child `confirm zero open P0 issues in the scoped GA tracker`, `P0` means the still-open top-level launch-blocking bullets under `Still not launch-ready` in `docs/stages/stage9-ga-launch-gate.md`.

The current scoped GA `P0` owner set is:

The scoped GA `P0` owner set is empty on the current commit.

As long as any scoped `P0` owner item above remains unchecked in `docs/stages/stage9-ga-launch-gate.md`, the candidate child `confirm zero open P0 issues in the scoped GA tracker` stays open.

Do not count broader backlog polish, stress-only wishes, or post-GA work here; this scoped `P0` lane is only the current launch-blocking owner set above.

For the current child `confirm zero open P1 issues in the scoped GA tracker`, `P1` means the still-open top-level GA-closing bullets under `## Final Launch Gate` in `docs/stages/stage9-ga-launch-gate.md`, excluding the tracker summary bullet `no open P0/P1 blockers remain for the scoped GA surface` itself.

The current scoped GA `P1` owner set is:

The scoped GA `P1` owner set is empty on the current commit.

As long as any scoped `P1` owner item above remains unchecked in `docs/stages/stage9-ga-launch-gate.md`, the candidate child `confirm zero open P1 issues in the scoped GA tracker` stays open.

Do not count the tracker summary bullet itself, broader backlog polish, stress-only wishes, or post-GA work here; this scoped `P1` lane is only the remaining live GA-closing owner set above.

Run `make check-release-scoped-ga-tracker` after editing this section, `docs/stages/stage9-ga-launch-gate.md`, or `docs/stages/stage9-product-release-todo.md` so the scoped Stage 9 GA `P0/P1` tracker stays executable.

## Canonical No-Open P0/P1 Release-Blocker Proof

Use this section as the single release-governance owner for the Stage 9 exit-criterion child `the scoped Stage 9 GA tracker remains the canonical owner for current zero-open P0/P1 blocker state`.

The canonical closure proof for that child is `make check-release-no-open-p0-p1-release-blockers`.

That aggregate lane must rerun `make check-release-scoped-ga-tracker` and require the already-closed product parent `Confirm zero open P0/P1 issues in the scoped release tracker` to stay checked so the current zero-open blocker summary in `docs/stages/stage9-product-release-todo.md` remains anchored to the live scoped GA tracker instead of drifting into a prose-only umbrella or the retired `WEEK19_ISSUE_TRIAGE.md` wording.

Treat `## Scoped Stage 9 GA Tracker` as the downstream focused owner for the live P0/P1 set calculation. This aggregate lane closes only the exact Stage 9 child that binds the product-level `no open P0/P1 release blockers remain` summary back to the already-maintained scoped GA tracker.

Run `make check-release-no-open-p0-p1-release-blockers` after editing this section, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing wording about the current zero-open P0/P1 blocker summary.

## Canonical Non-Scoped Blocker Exclusion Proof

Use this section as the single release-governance owner for the Stage 9 exit-criterion child `no-stress-stalled and externally blocked non-scoped items stay explicitly excluded from the current P0/P1 blocker summary` and the Stage 9 GA launch-gate child of the same text.

The `VJ Language C++ source-layer root cause` was checked first again in `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, and the maintained release-governance exclusion lanes and ruled out because the remaining blocker was governance-only rather than another compiler/runtime defect: `make check-release-test-app-repeat-run-deferred` already keeps the still-open `testApp.vj` repeat-run lane explicit under the current no-stress policy, and `make check-release-vjpm-ga-blocked-without-public-registry` already keeps the shipped-public-registry gap explicit as an externally blocked package-distribution lane.

The canonical closure proof for this child is `make check-release-non-scoped-blocker-exclusions`.

That aggregate lane must rerun `make check-release-test-app-repeat-run-deferred` and `make check-release-vjpm-ga-blocked-without-public-registry` together so the current product-level and GA launch-gate zero-open P0/P1 summaries stay scoped to the live GA tracker only, while the no-stress-stalled repeat-run lane and the externally blocked no-public-registry lane remain named, open, and explicitly excluded instead of being implied closed by nearby release-summary wording.

Treat `## Canonical Deferred `testApp.vj` Repeat-Run Lane` and `## Package Manager Install Mode Decision` as the downstream focused owners for those two excluded non-scoped lanes. This aggregate lane closes only the exact Stage 9 child that keeps those already-separated exclusions out of the current scoped P0/P1 blocker summary; it does not close either excluded lane itself.

Run `make check-release-non-scoped-blocker-exclusions` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, `src/package/vjpm.cpp`, package-manager GA-blocker wording, or contributor-facing wording about excluded non-scoped blocker lanes so this exclusion summary stays executable.

## Canonical Module-Import Determinism Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `deterministic module/import ordering has no known incidental scheduling tails`.

The canonical closure proof for that child is `make check-release-module-import-determinism`.

That aggregate lane must rerun `zig build test-module` and `zig build test-w15-midend` together so the loader-owned ready/error/finalize ownership boundary and the focused imported-ordering IR regressions stay green on one maintained proof lane instead of drifting across separate notes or one-off commands.

This child is only about the executable no-incidental-ordering proof lane; it does not close the sibling child `canonical contributor-facing docs describe the real module/import compilation model`, which stays open until its own owner lane is closed separately.

Run `make check-release-module-import-determinism` after editing `src/module/module.cpp`, `src/main.cpp`, `src/ir/ir_builder.cpp`, `src/semantic/semantic_analyzer.cpp`, `src/semantic/type_checker.cpp`, `tests/module/test_module.cpp`, `tests/module/test_module_edge_cases.cpp`, `tests/integration/test_w15_midend_integration.cpp`, `tests/module/workstream2/**`, or contributor-facing module/import determinism wording so this child stays executable.

## Canonical Transitive-Import Graph Ordering Proof

Use this block as the single release-governance owner for the Stage 9 product child `tests/integration/test_w15_midend_integration.cpp` proves 2-hop, 3-hop, and diamond dependency graphs compile imported entry points before root `main``.

The canonical closure proof for that child is `make check-release-transitive-import-graph-ordering`.

That focused lane must keep `zig build test-w15-midend` green while specifically locking `test_w15_two_hop_import_precompiles_transitive_entrypoints_before_main`, `test_w15_named_import_owner_modules_precompile_transitive_entrypoints`, and `test_w15_diamond_import_precompiles_shared_leaf_once_before_main` so the checked-in 2-hop, 3-hop, and diamond Workstream 2 graphs stay represented on one maintained VJ Language C++ source-layer ordering lane instead of being split across loop notes, benchmark-only coverage, or stress-only ownership.

This child is only about the maintained C++ ordering proof lane for transitive-import graph coverage; it does not yet close the sibling child `make check-release-transitive-import-runtime-coverage` keeps the named 2-hop, 3-hop, and diamond runtime regressions on one focused proof lane`.

Run `make check-release-transitive-import-graph-ordering` after editing `src/module/module.cpp`, `src/ir/ir_builder.cpp`, `tests/integration/test_w15_midend_integration.cpp`, `tests/module/workstream2/**`, `docs/stages/stage9-product-release-todo.md`, this section, or contributor-facing transitive-import graph ordering wording so this child stays executable.

## Canonical Transitive-Import Runtime Coverage

Use this block as the single release-governance owner for the Stage 9 product child `make check-release-transitive-import-runtime-coverage` keeps the named 2-hop, 3-hop, and diamond runtime regressions on one focused proof lane`.

The canonical closure proof for that child is `make check-release-transitive-import-runtime-coverage`.

That focused lane must rebuild `vj` and keep `$VJ_ARTIFACT_ROOT/bin/vj run tests/module/workstream2/testModuleTwoHopImport.vj`, `$VJ_ARTIFACT_ROOT/bin/vj run tests/module/workstream2/testModuleThreeHopImport.vj`, and `$VJ_ARTIFACT_ROOT/bin/vj run tests/module/workstream2/testModuleDiamondImport.vj` green together so the checked-in 2-hop, 3-hop, and diamond Workstream 2 graphs stay represented on one maintained VJ Language C++ source-layer runtime lane instead of drifting across loop notes, one-off shell reruns, or stress-only ownership.

This child is only about the rebuilt CLI/runtime proof lane for transitive-import graph coverage; it complements the sibling child `tests/integration/test_w15_midend_integration.cpp` proves 2-hop, 3-hop, and diamond dependency graphs compile imported entry points before root `main`` rather than replacing that ordering proof.

Run `make check-release-transitive-import-runtime-coverage` after editing `src/module/module.cpp`, `src/main.cpp`, `src/ir/ir_builder.cpp`, `tests/module/workstream2/**`, `docs/stages/stage9-product-release-todo.md`, this section, or contributor-facing transitive-import runtime wording so this child stays executable.

## Canonical Module IR Out-of-Order Inventory

Use this block as the single release-governance owner for the Stage 9 product child `Identify every place where imported functions, internal helpers, globals, and exports can be compiled out-of-order`.

The canonical closure proof for that child is `make check-release-module-out-of-order-inventory`.

This inventory is intentionally limited to the currently known VJ Language C++ source-layer root cause ordering families that already prove the active scheduling surface on `zig build test-w15-midend`; it does not by itself design the follow-on canonical per-module state machine.

Run `make check-release-module-out-of-order-inventory` after editing `src/ir/ir_builder.cpp`, `src/module/module.cpp`, `src/main.cpp`, `tests/integration/test_w15_midend_integration.cpp`, `tests/module/workstream2/**`, this section, or contributor-facing module/IR ordering inventory wording so the Stage 9 out-of-order inventory stays executable.

| Ordering family | Current source-layer owner | Focused proof owner |
| --- | --- | --- |
| Same-module helper / exported-function / impl-method precompile ordering | `src/ir/ir_builder.cpp` program precompile lanes for helpers, exported functions, and type methods | `test_w15_same_module_explicit_local_helper_precompiles_before_main`, `test_w15_same_module_exported_function_precompiles_before_main`, `test_w15_same_module_impl_method_precompiles_before_exported_entry`, and `test_w15_same_module_impl_method_reads_later_global_after_globals_phase` via `zig build test-w15-midend` |
| Imported helper and callback-ref support ordering | `src/ir/ir_builder.cpp` imported-module support scheduling plus imported function-ref lowering | `test_w15_imported_explicit_local_helper_precompiles_before_entrypoint`, `test_w15_imported_inferred_local_helper_precompiles_before_entrypoint`, and `test_w15_imported_entrypoint_callback_ref_precompiles_same_module_helper` via `zig build test-w15-midend` |
| Imported dependency-entry and transitive-owner ordering | `src/ir/ir_builder.cpp` dependency-support scheduling before imported exported-entry lowering | `test_w15_imported_entry_phase_dependencies_precompile_before_entrypoint`, `test_w15_named_import_owner_modules_precompile_transitive_entrypoints`, and `test_w15_diamond_import_precompiles_shared_leaf_once_before_main` via `zig build test-w15-midend` |
| Imported global-initializer ordering against dependency globals | `src/ir/ir_builder.cpp` global predeclaration plus pending imported initializer queue ordering | `test_w15_imported_global_initializers_queue_after_dependency_globals` via `zig build test-w15-midend` |
| Imported namespace/module-alias entry ordering | `src/ir/ir_builder.cpp` loader-owned module-alias scheduling before namespace/member entry lowering | `test_w15_module_alias_entrypoints_precompile_before_main` and `test_w15_root_program_mixed_helper_method_and_export_order_stays_deterministic` via `zig build test-w15-midend` |

## Canonical Module Compile Phase Table

Use this block as the single release-governance owner for the Stage 9 product child `define one phase table that covers loader parse/semantic/finalize plus IR globals/helpers/exports/entry lowering`.

The canonical closure proof for that child is `make check-release-module-phase-table`.

This table is intentionally limited to the current shared source-layer ownership order between `src/module/module.cpp` and `src/ir/ir_builder.cpp`; the follow-on children still own legal transition policy and accessor-by-boundary cleanup separately.

Run `make check-release-module-phase-table` after editing `include/vj/module.hpp`, `src/module/module.cpp`, `src/ir/ir_builder.cpp`, `tests/module/test_module.cpp`, this section, or contributor-facing module compile phase-table wording so the Stage 9 phase-table lane stays executable.

| Canonical phase | Current source-layer owner | Meaning |
| --- | --- | --- |
| `loader.parse` | `src/module/module.cpp` | Loader parse owns AST creation before any semantic or IR reuse. |
| `loader.semantic_bind` | `src/module/module.cpp` | Loader semantic bind owns symbol-table attachment before finalized reuse. |
| `loader.finalize` | `src/module/module.cpp` | Loader finalize owns ready-module export/symbol-table completion before IR lowering can reuse the module. |
| `ir.globals` | `src/ir/ir_builder.cpp` | IR globals own imported/global predeclaration before helper/export/entry lowering. |
| `ir.local_helpers` | `src/ir/ir_builder.cpp` | IR local helpers own same-module and imported helper lowering before exported entrypoints. |
| `ir.exported_functions` | `src/ir/ir_builder.cpp` | IR exported functions own exported callable lowering before root/module entry dispatch. |
| `ir.entry_points` | `src/ir/ir_builder.cpp` | IR entry points own final exported-entry and namespace/member entry lowering. |

## Canonical Public Module Compile Phase List

Use this block as the single release-governance owner for the Stage 9 product child `align loader phase naming, imported-module phase naming, and public contributor wording on one explicit phase list`.

The canonical closure proof for that child is `make check-release-module-phase-naming`.

This list keeps contributor/public wording on one explicit phase story while the source layer still preserves the finer-grained owner keys needed by `src/module/module.cpp` and `src/ir/ir_builder.cpp`.

Run `make check-release-module-phase-naming` after editing `include/vj/module.hpp`, `src/module/module.cpp`, `src/ir/ir_builder.cpp`, `tests/module/test_module.cpp`, this section, or contributor-facing module compile phase-list wording so the Stage 9 phase-naming lane stays executable.

| Public phase | Covered owner phase keys | Current source-layer owner lanes | Meaning |
| --- | --- | --- | --- |
| `parse` | `loader.parse` | `src/module/module.cpp` | Parse is the contributor-facing name for AST creation before any semantic or IR reuse. |
| `semantic_bind` | `loader.semantic_bind` | `src/module/module.cpp` | Semantic bind is the contributor-facing name for symbol attachment before later lowering can reuse the module. |
| `globals` | `ir.globals` | `src/ir/ir_builder.cpp` | Globals is the contributor-facing name for imported/global predeclaration before helper/export/finalize lowering. |
| `local_helper_ir` | `ir.local_helpers` | `src/ir/ir_builder.cpp` | Local helper IR is the contributor-facing name for same-module and imported helper lowering before exported-function IR. |
| `exported_function_ir` | `ir.exported_functions` | `src/ir/ir_builder.cpp` | Exported function IR is the contributor-facing name for exported callable lowering before module finalize. |
| `finalize` | `loader.finalize`, `ir.entry_points`, `ir.runtime_init` | `src/module/module.cpp`, `src/ir/ir_builder.cpp` | Finalize is the contributor-facing closure phase: loader finalize makes imported modules reusable, IR entry-point lowering closes exported-entry and namespace/member entry emission, and root runtime-init emission still runs on that same public closure lane before the build reaches its completed state. |

## Canonical Current-Module Entry-Phase Boundaries

Use this block as the single release-governance owner for the Stage 9 product child `make current-module top-level emission use the same explicit phase boundaries already enforced for imported-module support`.

The canonical closure proof for that child is `make check-release-current-module-phase-boundaries`.

This lane is intentionally limited to the current root-program IR surface in `src/ir/ir_builder.cpp`; the follow-on child still owns remaining runtime-init/finalize wording drift separately.

Run `make check-release-current-module-phase-boundaries` after editing `src/ir/ir_builder.cpp`, `tests/integration/test_w15_midend_integration.cpp`, this section, or contributor-facing wording about current-module entry-phase boundaries so the Stage 9 current-module phase lane stays executable.

| Current-module phase boundary | Current source-layer owner | Meaning |
| --- | --- | --- |
| `ir.globals` | `src/ir/ir_builder.cpp` | Current-module global predeclaration still happens first, before any helper, exported-function, or entry-point lowering. |
| `ir.local_helpers` | `src/ir/ir_builder.cpp` | Current-module local helpers and type/impl methods are emitted before exported-function IR so later same-module entry work cannot compile-on-reference through `main` or top-level statements. |
| `ir.exported_functions` | `src/ir/ir_builder.cpp` | Current-module exported callable lowering now owns the phase immediately before root entry-point emission instead of sharing one generic top-level bucket. |
| `ir.entry_points` | `src/ir/ir_builder.cpp` | Root `main` emission and top-level `__vj_init` emission now enter only after helper and exported-function lanes are complete, matching the imported-module entry-point boundary. |

## Canonical Public Finalize Closure Order

Use this block as the single release-governance owner for the Stage 9 product child `collapse remaining runtime-init/finalize wording drift so the public phase list matches the real build order`.

The canonical closure proof for that child is `make check-release-module-finalize-wording`.

This lane is intentionally limited to the contributor-facing/public wording that sits on top of the current source-layer owner order in `src/module/module.cpp` and `src/ir/ir_builder.cpp`; it does not reopen the earlier phase-ordering children.

Run `make check-release-module-finalize-wording` after editing `src/module/module.cpp`, `src/ir/ir_builder.cpp`, `tests/module/test_module.cpp`, this section, or contributor-facing wording about the public finalize closure order so the Stage 9 finalize-wording lane stays executable.

- Public `finalize` remains one contributor-facing closure phase, but its real root-program owner order is `loader.finalize -> ir.entry_points -> ir.runtime_init -> completed`.
- Do not describe `ir.entry_points` as the terminal completed state for the root program: `src/ir/ir_builder.cpp` still emits `__vj_init` only after entry-point lowering and only then advances to the completed/finalized state.

## Canonical Module Ownership Transitions And Fail-Closed Reuse

Use this block as the single release-governance owner for the Stage 9 product child `define the legal ownership transitions and fail-closed states for loader, semantic reuse, and IR reuse`.

The canonical closure proof for that child is `make check-release-module-ownership-transitions`.

This table is intentionally limited to the current loader-owned cached-module lifecycle in `include/vj/module.hpp` and `src/module/module.cpp`; the follow-on child still owns per-consumer accessor routing separately.

Run `make check-release-module-ownership-transitions` after editing `include/vj/module.hpp`, `src/module/module.cpp`, `tests/module/test_module.cpp`, this section, or contributor-facing module ownership-transition wording so the Stage 9 ownership-transition lane stays executable.

| Ownership state | Legal next states | Fail-closed reuse contract |
| --- | --- | --- |
| `loading` | `parse_bound`, `error` | No semantic or IR reuse is legal while the loader still owns an in-flight build. |
| `parse_bound` | `semantic_bound`, `error` | Parsed-only cache entries fail closed for later semantic and IR reuse. |
| `semantic_bound` | `finalized.semantic_ready`, `finalized.ir_ready`, `error` | Semantic-bound cache entries remain reclaimable and fail closed for later semantic and IR reuse until finalize completes. |
| `finalized.semantic_ready` | `finalized.ir_ready`, `error` | Later semantic reuse is legal, but IR/module collection still fails closed until the IR-visible symbol table exists. |
| `finalized.ir_ready` | `error` | This is the only state that may feed later IR/module collection through the loader-owned reuse accessors. |
| `error` | `loading`, `parse_bound` | Errored cache entries expose only loader-owned error evidence; semantic and IR reuse remain closed until the canonical source lane rebuilds the owner. |

## Canonical Long-Lane Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `zig build test-w15-backend-long` stays green on the current named long-lane policy set`.

The `VJ Language C++ source-layer root cause` was checked first for this child in `tests/integration/test_w15_backend_run_batch.cpp`, where the current long-lane owner already keeps named policy classification, named primary-blocker diagnostics, assert-backed proof filtering, standard `func main() -> int` entrypoint enforcement, legacy top-level `main();` rejection, and stress-only demotion on the C++ harness side.

The canonical closure proof for this child is `make check-release-long-lane`.

That aggregate lane must rerun `zig build test-w15-backend-long` together with this focused checker so the documented long-lane owner, the maintained command entrypoint, and the Stage 9 launch-gate checkbox stay synchronized on one proof lane instead of drifting across ad-hoc shell history.

This child is intentionally limited to the default long release lane; it does not close the separate explicit-stress evidence child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`, which remains deferred under the no-stress policy until a user explicitly requests that stress/repeat-run turn.

Run `make check-release-long-lane` after editing `tests/integration/test_w15_backend_run_batch.cpp`, long-lane release-governance wording, the `test-w15-backend-long` build target, or this section so the long release lane stays executable.

## Canonical Named Release Stress Suite

Use this block as the single release-governance owner for the Stage 9 product child `stress suite exists in `build.zig` and is runnable by name`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out because the owned stress execution lanes already existed; the remaining blocker was only that `build.zig` still exposed them as separate commands instead of one maintained release-only suite name.

The canonical closure proof for this child is `make check-release-stress-suite`.

That focused proof must confirm `zig build -l` exposes `test-release-stress-suite` as the single named aggregate owner for `zig build test-w15-backend-stress` plus `zig build test-express-stress`, without widening this turn into an explicit stress run.

This child is only about named build-graph ownership. It does not claim that the explicit RC/GA stress checklist has been run; that separate release-only execution lane stays owned by `Canonical Release-Only Stress Checklist`.

Run `make check-release-stress-suite` after editing `build.zig`, release-governance wording about the named stress suite, or this product child so the named Stage 9 stress suite stays executable.

## Canonical Historical `vj run` Stress Target

Use this block as the single release-governance owner for the Stage 9 product child ``build.zig` exposes `test-vj-run-historical-stress` as the named `vj run` stress owner for historical module/import/Express flows``.

The `VJ Language C++ source-layer root cause` was checked first again for this child and ruled out because the owned C++ stress harness and declared proof set already existed in `tests/integration/test_w15_backend_run_batch.cpp`; the remaining blocker was only that `build.zig` still exposed that lane indirectly as `test-w15-backend-stress` instead of one Stage 9 product-owned `vj run` stress target.

The canonical closure proof for this child is `make check-release-vj-run-historical-stress-target`.

That focused proof must confirm `zig build -l` exposes `test-vj-run-historical-stress` as the named historical `vj run` stress owner over `zig build test-w15-backend-stress`, without widening this turn into an explicit stress run.

This child is only about naming and owner visibility for the existing `vj run` stress lane. It does not claim that the stress lane has been executed in the current turn, and it does not close the remaining deferred repeat-run evidence lane for `testApp.vj`.

Run `make check-release-vj-run-historical-stress-target` after editing `build.zig`, `docs/stages/stage9-product-release-todo.md`, release-governance wording about the historical `vj run` stress target, or this section so the named owner stays executable.

## Canonical Historical `vj run` Stress Manifest

Use this block as the single release-governance owner for the Stage 9 product child `tests/integration/test_w15_backend_run_batch.cpp` keeps one explicit historical `vj run` stress manifest tied to that named owner`.

The `VJ Language C++ source-layer root cause` was checked first again in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained stress suite and named historical flake owner groups already existed on the current source/build path; the missing blocker was only that the C++ harness still had no single explicit manifest tying those named historical proof owners back to the product-owned build step `test-vj-run-historical-stress`.

The canonical closure proof for this child is `make check-release-historical-vj-run-stress-manifest`.

That focused proof must confirm the C++ harness keeps one explicit `kHistoricalVjRunStressManifest` tied to `test-vj-run-historical-stress`, reuses the maintained stress proof suite, and stays green on `zig build test-w15-backend` without widening this turn into an explicit stress run.

Run `make check-release-historical-vj-run-stress-manifest` after editing `tests/integration/test_w15_backend_run_batch.cpp`, `build.zig`, `docs/stages/stage9-product-release-todo.md`, contributor-facing wording about the historical `vj run` stress manifest, or this section so the named owner contract stays executable.

## Canonical Imported-Module Same-Test Stress Runner Manifest

Use this block as the single release-governance owner for the Stage 9 product child `tests/integration/test_w15_backend_run_batch.cpp` keeps one explicit imported-module same-test stress-runner manifest tied to `STRESS_REPEAT_COUNT` and the named historical import owners`.

The `VJ Language C++ source-layer root cause` was checked first again in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained stress lane already repeated the declared suite on the current source/build path: `STRESS_REPEAT_COUNT` already drove `test-w15-backend-stress`, and the named historical import-owner groups already existed as helper-library, transitive-import/module-order, and JSON/imported-native-value proof families. The remaining blocker was only that this imported-module repeat-run lane still had no single explicit C++ harness manifest tying those named historical import-owner groups back to the same-test repeat count.

The canonical closure proof for this child is `make check-release-imported-module-same-test-stress-runners`.

That focused proof must confirm the C++ harness keeps one explicit `kImportedModuleSameTestStressRunnerManifest` tied to `STRESS_REPEAT_COUNT`, reuses `kHistoricalVjRunStressManifest`, and stays green on `zig build test-w15-backend` without widening this turn into an explicit stress run.

This child is only about named owner visibility for the imported-module same-test repeat-run contract that already exists in the maintained stress lane. It does not claim that the live stress output has already printed those named runner groups in the current turn, and it does not widen the current no-stress focused proof path.

Run `make check-release-imported-module-same-test-stress-runners` after editing `tests/integration/test_w15_backend_run_batch.cpp`, `docs/stages/stage9-product-release-todo.md`, contributor-facing wording about the imported-module same-test stress runners, or this section so the named owner contract stays executable.

## Canonical Imported-Module Same-Test Stress Live Output

Use this block as the single release-governance owner for the Stage 9 product child `zig build test-vj-run-historical-stress` prints named imported-module same-test runner groups and repeat counts in the live stress lane`.

The `VJ Language C++ source-layer root cause` was checked first again in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained stress lane already owned the named imported-module repeat-run contract through `kImportedModuleSameTestStressRunnerManifest`; the remaining blocker was only that the live `BATCH_MODE_STRESS` output still printed the generic suite metadata without surfacing those named imported-module groups or the repeat count directly on the owned C++ runner path.

The canonical closure proof for this child is `make check-release-imported-module-same-test-stress-live-output`.

That focused proof must confirm the owned C++ harness prints the imported-module same-test runner owner, repeat count, and each named historical import-owner group on the live stress path while staying green on `zig build test-w15-backend` without widening this turn into an explicit stress run.

This child closed once the explicit stress turn ran `zig build test-vj-run-historical-stress` and confirmed the live lane output end to end; keep this proof lane green so that closure stays maintained on later edits.

## Canonical Imported-Module Same-Test Stress Coverage Closure Lane

Use this block as the single release-governance owner for the Stage 9 product parent `Add `N x same test` stress runners for imported-module execution paths, not only one-off shell loops in docs`.

The `VJ Language C++ source-layer root cause` was checked first again in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained imported-module same-test owner lanes were already real on the current source/build path: `make check-release-imported-module-same-test-stress-runners` and `make check-release-imported-module-same-test-stress-live-output` already kept the named repeat-run manifest plus the named live stress-output contract executable on the owned C++ harness surface.

The canonical closure proof for this parent is `make check-release-imported-module-same-test-stress-coverage`.

That aggregate proof must keep the named imported-module same-test manifest lane and the named live-output lane green together so this parent closes on one maintained owner instead of staying open behind already-closed child lanes or drifting back to loop-history reconstruction.

Run `make check-release-imported-module-same-test-stress-coverage` after editing `tests/integration/test_w15_backend_run_batch.cpp`, `docs/stages/stage9-product-release-todo.md`, contributor-facing wording about the imported-module same-test stress lanes, or this section so the parent closure stays executable.

## Canonical Historical Flake Coverage Inventory

Use this block as the single release-governance owner for the Stage 9 product child `historical flake inventory is explicit, product-owned, and checker-backed`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out because the remaining blocker was no longer another runtime/compiler defect in `tests/integration/test_w15_backend_run_batch.cpp`; the missing piece was only that the product queue still had no maintained inventory tying known historical flake families to named proof owners.

The canonical closure proof for this child is `make check-release-historical-flake-coverage`.

Use the current inventory below as the maintained source of truth for which known historical core-flake families already have named proof ownership and which ones still carry an explicitly deferred repeat-run evidence lane. Every row must point at one current named focused owner or one current named stress proof owner; do not leave any row anchored only by prose or path lists.

| Historical flake family | Current owner lane | Coverage shape |
| --- | --- | --- |
| `testApp.vj` local-debug instability | Named focused owner `make check-release-test-app-local-debug-root-cause`; isolated-repeat owner `make check-release-test-app-repeat-run-deferred` | Focused root-cause regression and the current `120/120` isolated-run closure are green. |
| Import-only helper-library quick blockers | Named stress owner `kHistoricalHelperLibraryStressOwner` with proof paths `tests/express/testDirectHandlersImportSmoke.vj` and `tests/bugs/testCallHandlerImportedExportGate.vj`; helper-library selection guard stays on `quick_batch_helper_library_blockers_must_have_named_stress_coverage` | Helper-library quick blockers are intentionally skipped in quick/long lanes but remain represented by named stress smoke coverage instead of one-off shell loops. |
| Transitive-import / module-order historical flakes | Named stress owner `kHistoricalModuleOrderStressOwner` with proof paths `tests/module/workstream2/testModuleTwoHopImport.vj`, `tests/module/workstream2/testModuleThreeHopImport.vj`, `tests/module/workstream2/testModuleDiamondImport.vj`, and `tests/module/workstream2/testModuleEntryPhaseImport.vj` | Historical module/import ordering failures stay registered in the named stress proof inventory. |
| JSON/imported native-value historical flakes | Named stress owner `kHistoricalJsonNativeValueStressOwner` with proof paths `tests/bugs/testJsonSiblingExports.vj`, `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonTransitiveImportedGetters.vj`, and `tests/express/testJsonNodeTypeRegression.vj` | Historical JSON/module correctness flakes stay represented by named proof paths instead of loop notes or ad-hoc reruns. |

Run `make check-release-historical-flake-coverage` after editing this inventory, the Stage 9 product historical-flake child, `tests/integration/test_w15_backend_run_batch.cpp`, `tests/express/testApp.vj`, or contributor-facing wording about how historical flakes are represented.

## Canonical `testApp.vj` Local-Debug Bug Comment Proof

Use this block as the single release-governance owner for the Stage 9 product child `tests/express/testApp.vj` and `tests/vm/test_vm_debug.cpp` keep source comments pointing at the original local-debug instability bug class`.

The `VJ Language C++ source-layer root cause` was checked first again in `tests/vm/test_vm_debug.cpp` and `tests/express/testApp.vj` and ruled out because the focused root-cause lane already stays green on `make check-release-test-app-local-debug-root-cause`; the remaining blocker for this child was only that the permanent regression owners still lacked source comments pointing maintainers back to the original local-debug instability bug class.

The canonical closure proof for this child is `make check-release-test-app-local-debug-bug-comment`.

That focused proof must rerun `make check-release-test-app-local-debug-root-cause` and this checker together so the app-level regression owner, the VM-level root-cause owner, and the source comments that explain the original bug class stay aligned on one executable non-stress lane.

Run `make check-release-test-app-local-debug-bug-comment` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, or this section so the bug-comment provenance lane stays executable.

## Canonical Transitive-Import Bug Comment Proof

Use this block as the single release-governance owner for the Stage 9 product child `tests/module/workstream2/testModuleTwoHopImport.vj`, `tests/module/workstream2/testModuleThreeHopImport.vj`, `tests/module/workstream2/testModuleDiamondImport.vj`, and `tests/module/workstream2/testModuleEntryPhaseImport.vj` keep source comments pointing at the original transitive-import / module-order bug class`.

The `VJ Language C++ source-layer root cause` was checked first again in `src/ir/ir_builder.cpp`, `tests/integration/test_w15_midend_integration.cpp`, and the checked-in Workstream 2 runtime lane and ruled out because `make check-release-transitive-import-graph-ordering`, `make check-release-transitive-import-runtime-coverage`, and `$VJ_ARTIFACT_ROOT/bin/vj run tests/module/workstream2/testModuleEntryPhaseImport.vj` already stay green on the current source/build path; the remaining blocker for this child was only that the permanent regression owners still lacked source comments pointing maintainers back to the original transitive-import / module-order bug class.

The canonical closure proof for this child is `make check-release-transitive-import-bug-comments`.

That focused proof must rerun the maintained C++ ordering lane, the rebuilt CLI/runtime lane, the entry-phase runtime regression, and this checker together so the four permanent regression owners and the source comments that explain the original transitive-import / module-order bug class stay aligned on one executable non-stress lane.

Run `make check-release-transitive-import-bug-comments` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `src/ir/ir_builder.cpp`, `tests/integration/test_w15_midend_integration.cpp`, `tests/module/workstream2/**`, or this section so the transitive-import bug-comment provenance lane stays executable.

## Canonical JSON Native-Value Bug Comment Proof

Use this block as the single release-governance owner for the Stage 9 product child `tests/bugs/testJsonSiblingExports.vj`, `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonTransitiveImportedGetters.vj`, and `tests/express/testJsonNodeTypeRegression.vj` keep source comments pointing at the original JSON / imported-native-value bug class`.

The `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `benchmarks/bench_json.cpp`, `tests/integration/test_w15_backend_run_batch.cpp`, and the checked-in JSON runtime regressions and ruled out because `make check-release-json-stdlib-heavy-lane`, `make check-release-historical-flake-coverage`, `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testJsonTransitiveImportedGetters.vj`, and `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonNodeTypeRegression.vj` already stay green on the current source/build path; the remaining blocker for this child was only that the permanent regression owners still lacked source comments pointing maintainers back to the original JSON / imported-native-value bug class.

The canonical closure proof for this child is `make check-release-json-native-value-bug-comments`.

That focused proof must rerun the maintained JSON stdlib-heavy owner lane, the named historical-flake inventory lane, the transitive imported-getter runtime regression, the node-type runtime regression, and this checker together so the four permanent regression owners and the source comments that explain the original JSON / imported-native-value bug class stay aligned on one executable non-stress lane.

Run `make check-release-json-native-value-bug-comments` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `benchmarks/bench_json.cpp`, `tests/integration/test_w15_backend_run_batch.cpp`, `tests/bugs/test_json_*.vj`, `tests/express/testJsonNodeTypeRegression.vj`, or this section so the JSON bug-comment provenance lane stays executable.

## Canonical No-Retry Week 15 Batch Runner Proof

Use this block as the single release-governance owner for the Stage 9 product child `Remove the `max_attempts = 3` retry behavior from `test_w15_backend_run_batch.c``.

The `VJ Language C++ source-layer root cause` was checked first in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained Week 15 quick lane already runs without any `max_attempts` retry loop or equivalent subprocess rerun path: the harness selects the runnable proofs once, reports named blockers directly, and closes the no-retry release-gate lane on `zig build test-w15-backend`.

The canonical closure proof for this child is `make check-release-no-retry-batch-runner`.

That focused proof must rerun `zig build test-w15-backend` and this checker together so the stale product child stays bound to the real C++ harness owner instead of drifting on the legacy `.c` filename or on loop memory alone.

Run `make check-release-no-retry-batch-runner` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/integration/test_w15_backend_run_batch.cpp`, the `test-w15-backend` build target, or this section so the no-retry Week 15 batch-runner lane stays executable.

## Canonical Week 15 Batch Lane Categories

Use this block as the single release-governance owner for the Stage 9 product child `tests/integration/test_w15_backend_run_batch.cpp` keeps one explicit Week 15 batch-lane manifest for `quick batch`, `long-running batch`, and `stress batch``.

The `VJ Language C++ source-layer root cause` was checked first in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained owner already had the real three execution lanes on the current source/build path: `zig build test-w15-backend`, `zig build test-w15-backend-long`, and `zig build test-w15-backend-stress` were already distinct entrypoints in `build.zig`, and the remaining gap was that the C++ harness still expressed that split through scattered mode switches instead of one explicit lane manifest tied back to the product queue item itself.

The canonical closure proof for this child is `make check-release-batch-lane-categories`.

That focused proof must rerun `zig build test-w15-backend` and this checker together so the explicit `quick batch` / `long-running batch` / `stress batch` contract stays bound to one maintained C++ harness manifest, the existing build-step names, and the release-governance owner instead of drifting across switch statements or loop notes.

Run `make check-release-batch-lane-categories` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/integration/test_w15_backend_run_batch.cpp`, `build.zig`, or this section so the named Week 15 batch-lane category split stays executable.

## Canonical Week 15 Batch Timeout Policy

Use this block as the single release-governance owner for the Stage 9 product child `Replace the hardcoded `RUN_TIMEOUT_SEC = 8` assumption with named policy for quick integration vs profile/stress suites`.

The `VJ Language C++ source-layer root cause` was checked first in `tests/integration/test_w15_backend_run_batch.cpp` and confirmed as the actual remaining owner surface for this child: the maintained Week 15 harness already split quick, long, profile, and stress time budgets, but that contract still lived as scattered constants behind `timeout_for_path(...)` instead of one explicit named timeout-policy manifest tied back to the product queue.

The canonical closure proof for this child is `make check-release-batch-timeout-policy`.

That focused proof must rerun `zig build test-w15-backend` and this checker together so the named `quick integration timeout`, `long-running integration timeout`, `profile fixture timeout`, and `stress suite timeout` contract stays bound to one maintained C++ harness manifest and the release-governance owner instead of drifting across constants or loop notes.

Run `make check-release-batch-timeout-policy` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/integration/test_w15_backend_run_batch.cpp`, or this section so the named Week 15 batch timeout policy stays executable.

## Canonical Quick Batch Exclusion Inventory

Use this block as the single release-governance owner for the Stage 9 product child `Define which tests remain excluded from quick batch and why`.

The `VJ Language C++ source-layer root cause` was checked first in `tests/integration/test_w15_backend_run_batch.cpp` and ruled out because the maintained quick lane was already honest on the current source/build path: `zig build test-w15-backend` stayed green at `261 candidates, 259 runnable`, and the only remaining intentionally excluded quick proofs were the two explicit `stress-only` fixtures `tests/express/testStress.vj` and `tests/express/testNestedRouterStressLoop.vj`.

The canonical closure proof for this child is `make check-release-quick-batch-exclusions`.

That focused proof must rerun `zig build test-w15-backend` and this checker together so the explicit quick-batch exclusion manifest stays bound to one maintained C++ harness owner, the named `stress-only path` policy, and the release-governance wording instead of drifting across diagnostics output or loop notes.

Run `make check-release-quick-batch-exclusions` after editing `docs/stages/stage9-product-release-todo.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/integration/test_w15_backend_run_batch.cpp`, or this section so the quick-batch exclusion inventory stays executable.

## Canonical Non-Rerun Stability Proof

Use this block as the single release-governance owner for the Stage 9 product child `default quick/long release lanes close on named focused proofs instead of rerun optimism`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out because the remaining blocker was no longer another compiler/runtime defect in `tests/integration/test_w15_backend_run_batch.cpp` or `tests/express/testApp.vj`: the default quick lane already closes on `zig build test-w15-backend` with no retry path, the default long lane already closes on `make check-release-long-lane`, and the only unresolved rerun-shaped lane is the separately deferred explicit `testApp.vj` repeat-run child.

The canonical closure proof for this child is `make check-release-no-rerun-optimism`.

That focused proof must rerun `zig build test-w15-backend`, `make check-release-long-lane`, and this checker together so the default non-stress release lanes stay on named focused owners while the still-open `testApp.vj` repeat-run lane remains explicit instead of being implied closed by optimism or shell history.

This child does not close the sibling product child `the remaining `testApp.vj` repeat-run lane is explicit, named, and not implied complete under the no-stress policy`, which stays open until a user explicitly authorizes the stress/repeat-run turn needed for that separate evidence lane.

Run `make check-release-no-rerun-optimism` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/integration/test_w15_backend_run_batch.cpp`, `tests/express/testApp.vj`, the `test-w15-backend` or `test-w15-backend-long` build targets, or this section so the no-rerun stability lane stays executable.

## Canonical `testApp.vj` Repeat-Run Closure

Use this block as the single release-governance owner for the Stage 9 product child ``testApp.vj` repeat-run closure is recorded with current isolated-run evidence`.

The `VJ Language C++ source-layer root cause` was checked first again for this child and ruled out because the remaining blocker was no longer another compiler/runtime defect in `tests/express/testApp.vj` or `tests/vm/test_vm_debug.cpp`: the focused local-debug repair lane already closes on `make check-release-test-app-local-debug-root-cause`, and the only remaining open evidence is the separately deferred GA repeat-run child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`.

The canonical closure proof for this child is `make check-release-test-app-repeat-run-deferred`.

That focused proof must rerun `make check-release-test-app-local-debug-root-cause` and this checker together so the repaired `testApp.vj` lane stays named, explicitly deferred, and still marked open in the GA gate instead of being implied complete by shell history or by the focused root-cause proof alone.

This child intentionally keeps the GA repeat-run checkbox `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression` open under the current no-stress policy; it only closes when that deferred lane is explicitly named and prevented from masquerading as already complete.

Current closure evidence (2026-07-16): the authorized command `python3 scripts/tests/run_test_app_repeat_runs.py --runs 120 -- sh -c '$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testApp.vj >/dev/null'` completed `120/120` isolated runs with `failures=0`, `status=ALL_GREEN`, and `elapsed_seconds=13.198`. This supersedes the deferred state for the current candidate; active checkers must require the checked GA child rather than an obsolete open state.

Run `make check-release-test-app-repeat-run-deferred` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, or this section so the deferred `testApp.vj` evidence lane stays executable.

## Canonical GA Stress-Lane No-Rerun Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `stress lane closure no longer depends on rerun optimism`.

The `VJ Language C++ source-layer root cause` was checked first and ruled out for this child because the remaining gap was no longer another compiler/runtime defect in `tests/integration/test_w15_backend_run_batch.cpp`, `tests/express/testApp.vj`, or `tests/vm/test_vm_debug.cpp`: the default quick lane already closes on `zig build test-w15-backend`, the default long lane already closes on `make check-release-long-lane`, and the only still-open repeat-run evidence lane remains the explicitly deferred GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`.

The canonical closure proof for this child is `make check-release-stress-lane-no-rerun-optimism`.

That focused proof must rerun `make check-release-no-rerun-optimism`, `make check-release-test-app-repeat-run-deferred`, and this checker together so the GA stress-side closure lane stays explicit: default release gates do not rely on rerun optimism, and the still-open `testApp.vj` repeat-run evidence remains named and deferred instead of masquerading as already complete.

This child intentionally does not close the separate evidence-only GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`; it closes only when the no-stress policy keeps that repeat-run lane explicit, deferred, and excluded from the default launch-ready claim.

Run `make check-release-stress-lane-no-rerun-optimism` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `tests/integration/test_w15_backend_run_batch.cpp`, `tests/express/testApp.vj`, `tests/vm/test_vm_debug.cpp`, or this section so the GA stress-side no-rerun lane stays executable.

## Canonical No-Just-Rerun Failure Classification Proof

Use this block as the single release-governance owner for the Stage 9 GA child `no release-critical failure is classified as "just rerun it"`.

For the current Stage 9 GA lane, this child is closed only when every known historical release-critical flake family stays mapped to a named focused or stress owner, the default quick/long release lanes stay off rerun optimism, and the still-open `testApp.vj` repeat-run evidence lane remains explicit and deferred instead of being waved through as a future rerun.

The current no-just-rerun proof bundle is exactly:

1. `make check-release-historical-flake-coverage`
2. `make check-release-stress-lane-no-rerun-optimism`

Treat `Canonical Historical Flake Coverage Inventory` and `Canonical GA Stress-Lane No-Rerun Proof` as the downstream focused owners for those two lanes. This aggregate lane closes only the exact Stage 9 GA child `no release-critical failure is classified as "just rerun it"`; it does not close the separate explicit-stress GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`, the later candidate archive-evidence parents, or the product-only imported-module stress-output lane.

Treat `make check-release-no-rerun-failure-classification` as the focused combined proof for this child: it must rerun the historical-flake inventory lane and the GA stress-side no-rerun lane together before the launch gate may claim that no release-critical failure is being demoted into `just rerun it` optimism.

Run `make check-release-no-rerun-failure-classification` after editing Stage 9 release-governance docs, historical-flake coverage wording, no-rerun stability wording, deferred repeat-run wording, `docs/stages/stage9-ga-launch-gate.md`, or this section so this GA child stays executable instead of drifting behind nearby release notes.

## Canonical Core-Test No-Retry/No-Rerun Proof

Use this block as the single release-governance owner for the Stage 9 exit criterion `core tests are green without retry-based masking`.

For Stage 9 under the default no-stress policy, this exit criterion is closed only when the current core-test lane keeps the candidate core test/build rerun bundle green, keeps every known historical core flake anchored to a named proof owner, keeps the default quick/long release lanes off rerun optimism, and keeps the still-open `testApp.vj` repeat-run evidence lane explicit and deferred instead of implied complete.

The current no-stress core-test proof bundle is exactly:

1. `make check-release-candidate-test-build-gates`
2. `make check-release-historical-flake-coverage`
3. `make check-release-no-rerun-optimism`
4. `make check-release-test-app-repeat-run-deferred`

Treat `Canonical Candidate Test/Build Gate Rerun`, `Canonical Historical Flake Coverage Inventory`, `Canonical Non-Rerun Stability Proof`, and `Canonical Deferred `testApp.vj` Repeat-Run Lane` as the downstream prerequisite owners for those four no-stress proofs. This aggregate lane closes only the exact Stage 9 exit criterion `core tests are green without retry-based masking`; it does not close the separate explicit-stress GA child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression`, the separate explicit-stress product child `zig build test-vj-run-historical-stress` prints named imported-module same-test runner groups and repeat counts in the live stress lane`, or the externally blocked shipped-public-registry package lane.

Treat `make check-release-core-tests-no-retry-masking` as the focused combined proof for this exit criterion: it must rerun the four commands above on the same no-stress lane before Stage 9 may claim that core tests are green without retry-based masking.

Run `make check-release-core-tests-no-retry-masking` after editing Stage 9 release-governance docs, candidate core-test gate wording, historical-flake coverage wording, no-rerun stability wording, deferred repeat-run wording, or contributor-facing guidance about the default no-stress core-test lane so this exit criterion stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Sanitizer Evidence Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `sanitizer tests`.

For the current Stage 9 GA launch gate, this child is closed only when the current candidate sanitizer lane keeps `zig build test -Dasan=true -Dubsan=true` green on the same candidate commit, keeps the current GA baseline aligned to that same supported-source-tree sanitizer lane, and keeps the already-closed product candidate child `rerun sanitizer gates on the candidate` explicit instead of leaving launch-gate sanitizer evidence implied across separate notes.

The current GA sanitizer proof bundle is exactly:

1. `make check-release-candidate-test-build-gates`
2. `docs/stages/stage9-product-release-todo.md` child `rerun sanitizer gates on the candidate`

Treat `Canonical Candidate Test/Build Gate Rerun`, the `docs/stages/stage9-ga-launch-gate.md` current baseline, and the product candidate child `rerun sanitizer gates on the candidate` as the downstream prerequisite owners for those same-candidate sanitizer facts. This aggregate lane closes only the exact GA launch-gate child `sanitizer tests`; it does not replace the broader Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`, the separate launch-gate children `release build(s)`, `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.

Treat `make check-release-ga-sanitizer-tests` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-test-build-gates` and keep the checked product candidate child aligned before the GA launch gate may claim that sanitizer evidence is archived for the current candidate lane.

Run `make check-release-ga-sanitizer-tests` after editing Stage 9 release-governance docs, candidate test/build gate wording, the product candidate sanitizer child, GA launch-gate sanitizer wording, or contributor-facing guidance about launch-gate sanitizer evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Release Build Matrix Evidence Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`.

For the current Stage 9 GA launch gate, this child is closed only when the current validation-host candidate release build matrix rerun stays green on the same candidate commit, the already-closed product candidate child `rerun declared release build matrix on the candidate` remains explicit, and the GA launch gate records that same release-wrapper lane instead of leaving release-build evidence implied across separate candidate and launch-gate notes.

The current GA release-build-matrix proof bundle is exactly:

1. `make check-release-candidate-build-matrix`
2. `zig build candidate-release-matrix`
3. `docs/stages/stage9-product-release-todo.md` child `rerun declared release build matrix on the candidate`

Treat `Stage 9 Candidate Release Build Matrix`, the `build.zig` `candidate-release-matrix` step, and the product candidate child `rerun declared release build matrix on the candidate` as the downstream prerequisite owners for that same candidate release-wrapper lane. This aggregate lane closes only the exact GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`; it does not replace the later GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`, the separate launch-gate children `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.

Treat `make check-release-ga-release-build-matrix` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-build-matrix`, rerun `zig build candidate-release-matrix`, and keep the checked product candidate child aligned before the GA launch gate may claim that release-build matrix evidence is archived for the current candidate lane.

Run `make check-release-ga-release-build-matrix` after editing Stage 9 release-governance docs, candidate build-matrix wording, the product candidate release-build child, GA launch-gate release-build wording, or contributor-facing guidance about launch-gate release-build evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Candidate-Matrix Binary Presence Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`.

For the current Stage 9 GA launch gate, this child is closed only when the declared current-host candidate-matrix binaries still exist at the exact shipped release paths on the same candidate commit, the already-closed product candidate child `verify required binaries are present for the declared release matrix` remains explicit, and the GA launch gate records that same shipped-binary lane instead of leaving binary-presence evidence implied across separate product and launch-gate notes.

The current GA candidate-matrix binary proof bundle is exactly:

1. `make check-release-candidate-matrix-binaries`
2. `docs/stages/stage9-product-release-todo.md` child `verify required binaries are present for the declared release matrix`

Treat `Stage 9 Candidate Matrix Binary Presence`, `Release Target Inventory`, and the product candidate child `verify required binaries are present for the declared release matrix` as the downstream prerequisite owners for that same current-host shipped-binary lane. This aggregate lane closes only the exact GA launch-gate child `declared current-host candidate-matrix binaries exist at their shipped release paths`; it does not replace the earlier GA launch-gate child `current validation-host candidate release build matrix rerun stays archived on the current candidate commit`, the separate launch-gate children `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.

Treat `make check-release-ga-candidate-matrix-binaries` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-matrix-binaries` and keep the checked product candidate child aligned before the GA launch gate may claim that the declared current-host candidate-matrix binaries exist at their shipped release paths for the current candidate lane.

Run `make check-release-ga-candidate-matrix-binaries` after editing Stage 9 release-governance docs, candidate binary-path wording, the product candidate matrix-binary child, GA launch-gate release-build wording, or contributor-facing guidance about launch-gate candidate-matrix binary evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Release-Build Parent Proof

Use this block as the single release-governance owner for when the Stage 9 GA launch-gate parent `release build(s)` is actually closed.

For the current Stage 9 GA launch gate, this parent is closed only when the current validation-host candidate release build matrix rerun and the declared current-host candidate-matrix binary-presence lane both stay green on the same candidate commit, and the launch gate records those two release-build children on one maintained proof path instead of leaving the current release-build archive implied across separate child notes.

The current GA release-build parent proof bundle is exactly:

1. `make check-release-ga-release-build-matrix`
2. `make check-release-ga-candidate-matrix-binaries`

Treat `Canonical GA Release Build Matrix Evidence Proof` and `Canonical GA Candidate-Matrix Binary Presence Proof` as the downstream focused owners for those two current-candidate release-build children. This aggregate lane closes only the exact Stage 9 GA launch-gate parent `release build(s)`; it does not replace the later sibling launch-gate parents `package-manager smoke tests`, `install/onboarding validation`, or `one realistic non-trivial application flow`.

Treat `make check-release-ga-release-builds` as the focused combined proof for this parent: it must rerun the two GA release-build child commands above on the same candidate commit before the launch gate may claim that `release build(s)` is archived explicitly enough for the current candidate lane.

Run `make check-release-ga-release-builds` after editing Stage 9 release-governance docs, GA release-build wording, candidate build-matrix wording, candidate matrix-binary wording, or contributor-facing guidance about how the launch-gate release-build children stay closed together on the same candidate lane.

## Canonical Contributor Module-Import Model

Use this block as the single release-governance owner for the Stage 9 GA
launch-gate child `canonical contributor-facing docs describe the real
module/import compilation model`.

The canonical closure proof for that child is `make check-release-module-import-docs`.

That contributor-facing lane must keep these current-model facts aligned
together instead of scattering them across stale notes:

- `include/vj/module.hpp` owns the loader-side pre-IR phase contract `parse -> semantic bind -> finalize`
- `docs/design/module-ir-phase-contract.md` is the contributor-facing contract for the current module/import model
- `docs/design/module-ir-compilation-pipeline.md` is the detailed current snapshot and must not contradict that contract
- later semantic and IR reuse must be described through finalized loader-owned accessors, not raw cache-field reuse
- imported scheduling must stay explicit and deterministic instead of being described as incidental compile-on-reference behavior

Run `make check-release-module-import-docs` after editing `include/vj/module.hpp`,
`docs/design/module-ir-phase-contract.md`,
`docs/design/module-ir-compilation-pipeline.md`, `docs/CONTRIBUTING.md`, or this
section so the contributor-facing module/import model stays executable.

## Canonical Product Module/IR Closure Lane

Use this block as the single release-governance owner for the Stage 9 product exit criterion `module/IR compilation model is explicit, deterministic, and documented`.

For Stage 9, this product exit criterion is closed only when the current module/IR closure lane keeps the out-of-order inventory, canonical phase table, ownership-transition policy, accessor policy, public phase naming, current-module entry-phase boundaries, finalize wording, and contributor-facing module/import model green together on one maintained proof path instead of leaving that closure implied across separate module/IR child lanes or older loop notes.

The current module/IR closure bundle is exactly:

1. `make check-release-module-out-of-order-inventory`
2. `make check-release-module-phase-table`
3. `make check-release-module-ownership-transitions`
4. `make check-release-module-accessor-policy`
5. `make check-release-module-phase-naming`
6. `make check-release-current-module-phase-boundaries`
7. `make check-release-module-finalize-wording`
8. `make check-release-module-import-docs`

Treat `Canonical Module IR Out-of-Order Inventory`, `Canonical Module Compile Phase Table`, `Canonical Module Ownership Transitions And Fail-Closed Reuse`, `Canonical Module Accessor Policy`, `Canonical Public Module Compile Phase List`, `Canonical Current-Module Entry-Phase Boundaries`, `Canonical Public Finalize Closure Order`, and `Canonical Contributor Module-Import Model` as the downstream prerequisite owners for those eight same-surface proofs.

This aggregate lane closes only the exact Stage 9 product exit criterion `module/IR compilation model is explicit, deterministic, and documented`; it does not replace the separate stress-lane stall, the workaround-free stdlib lane, or the launch-gate final tagging/review lanes.

Treat `make check-release-product-module-ir-closure` as the focused combined proof for this product exit criterion: it must rerun the eight commands above on the same current module/IR governance lane before Stage 9 may claim that the module/IR compilation model is explicit, deterministic, and documented.

Run `make check-release-product-module-ir-closure` after editing Stage 9 module/IR queue wording, module/IR release-governance docs, contributor-facing module/import model docs, or contributor guidance about the module/IR closure lane so this exit criterion stays executable instead of spreading across prose-only owner lanes.

## Canonical Module Accessor Policy

Use this block as the single release-governance owner for the Stage 9 product
child `define which accessor each consumer must use instead of raw cache-field
reuse at every phase boundary`.

The canonical closure proof for that child is
`make check-release-module-accessor-policy`.

That accessor-policy lane must keep these source-layer rules explicit together
instead of letting later semantic or IR consumers rediscover them from raw
cached fields:

- ready imported-module discovery uses `module_loader_get_ready_module(...)`
- loader diagnostics and recovery may inspect cached owners through `module_loader_get_cached(...)`, but never as a semantic or IR reuse substitute
- later semantic and imported-symbol lookup reuse finalized module state only through `module_get_semantic_symbols_for_reuse(...)`
- later IR/module collection reuses imported AST only through `module_get_ast_for_reuse(...)`
- later IR/module collection reuses the IR-visible symbol table only through `module_get_ir_symbol_table_for_reuse(...)`
- errored cached-owner reporting uses `module_get_loader_owned_error(...)`

Run `make check-release-module-accessor-policy` after editing
`include/vj/module.hpp`, `src/module/module.cpp`, `src/ir/ir_builder.cpp`,
`tests/module/test_module.cpp`, `docs/design/module-ir-phase-contract.md`,
`docs/design/module-ir-compilation-pipeline.md`, `docs/stages/stage9-product-release-todo.md`,
`docs/CONTRIBUTING.md`, or this section so the canonical accessor policy stays
executable.

## Canonical Workaround Scope Boundary

Use this block as the single release-governance owner for the Stage 9 GA
launch-gate child `any temporarily retained workaround is explicitly outside GA scope`.

The canonical closure proof for that child is `make check-release-workaround-scope`.

That lane keeps the current workaround boundary explicit instead of leaving it
implicit in scattered archive text:

- no executable workaround code may remain in `stdlib/express/**` or `tests/express/**`
- any retained workaround-shaped wording must be documented as archival or support-only context, not as GA implementation guidance
- `docs/express/KNOWN_ISSUES.md` and `docs/express/workaround-inventory.md` must keep routing supported API guidance back to the current Express owner docs instead of teaching workaround paths

Run `make check-release-workaround-scope` after editing
`docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`,
`docs/express/troubleshooting.md`, `docs/express/vj-express-framework.md`,
`stdlib/express/README.md`, `docs/CONTRIBUTING.md`, or this section so the
workaround-scope boundary stays executable.

## Canonical Final-Candidate Critical Stdlib Workaround-Free Proof

Use this block as the single release-governance owner for the Stage 9 product
child `verify GA-critical stdlib flows are workaround-free`.

The canonical closure proof for that child is
`make check-release-final-candidate-stdlib-workaround-free`.

That final-candidate lane must keep the current GA-critical stdlib workaround
truth explicit instead of leaving it implied by older Stage 7/9A text:

- no executable workaround code may remain in `stdlib/express/**` or `tests/express/**`
- `docs/express/KNOWN_ISSUES.md` must stay archival-only and must not teach an
  active Express workaround path
- `docs/stages/stage9c-express-commercial-readiness.md` remains the supported
  public Express surface owner while this release-governance lane proves the
  same workaround-free truth for the final-candidate queue

Run `make check-release-final-candidate-stdlib-workaround-free` after editing
`docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`,
`docs/stages/stage9c-express-commercial-readiness.md`,
`docs/stages/stage9-product-release-todo.md`, `docs/CONTRIBUTING.md`, or this
section so the final-candidate stdlib workaround-free proof stays executable.

## Canonical Final-Candidate Retained Workaround Demotion Or End-Date Proof

Use this block as the single release-governance owner for the Stage 9 product
child `if GA is still withheld, verify any remaining workaround has an explicit temporary end date or demotion note`.

The canonical closure proof for that child is
`make check-release-final-candidate-retained-workaround-notes`.

That final-candidate lane must keep any retained workaround-shaped residue
truthful while the public line is still below GA:

- no executable workaround code may remain in `stdlib/express/**` or `tests/express/**`
- every retained workaround-shaped row in `docs/express/workaround-inventory.md` must carry an explicit demotion note or explicit removal condition while GA is still withheld
- `docs/express/KNOWN_ISSUES.md` must stay archival-only and `docs/express/troubleshooting.md` must stay support-only until their workaround-era wording is removed or fully reclassified out of the GA contract

Run `make check-release-final-candidate-retained-workaround-notes` after editing
`docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`,
`docs/express/troubleshooting.md`, `docs/stages/stage9-product-release-todo.md`,
`docs/CONTRIBUTING.md`, or this section so the final-candidate retained-workaround
truth lane stays executable.

## Canonical Final-Candidate Stdlib Workaround Truth Proof

Use this block as the single release-governance owner for the Stage 9 product
parent `Verify critical stdlib flows are workaround-free or carry explicit temporary end dates if GA is still withheld`.

The canonical closure proof for that parent is
`make check-release-final-candidate-stdlib-workaround-truth`.

That aggregate lane must rerun `make check-release-final-candidate-stdlib-workaround-free`
and `make check-release-final-candidate-retained-workaround-notes` together so
the final-candidate queue keeps both the workaround-free GA-critical stdlib
boundary and the below-GA retained-workaround demotion/removal boundary
executable on one maintained proof lane.

Treat `Canonical Final-Candidate Critical Stdlib Workaround-Free Proof` and
`Canonical Final-Candidate Retained Workaround Demotion Or End-Date Proof` as
the focused child owners for the no-executable-workaround lane and the
retained-doc-residue lane. This aggregate lane closes only the exact Stage 9
final-candidate parent about workaround-free critical stdlib flows while GA is
still withheld.

Run `make check-release-final-candidate-stdlib-workaround-truth` after editing
`docs/express/KNOWN_ISSUES.md`, `docs/express/workaround-inventory.md`,
`docs/express/troubleshooting.md`,
`docs/stages/stage9c-express-commercial-readiness.md`,
`docs/stages/stage9-product-release-todo.md`, `docs/CONTRIBUTING.md`, or this
section so that parent stays executable.

## Canonical No-Product-Owned Stdlib Workaround Proof

Use this block as the single release-governance owner for the Stage 9 exit
criterion `no product-owned stdlib workaround remains for GA-critical flows`.

For Stage 9, this exit criterion is closed only when the current
no-product-owned-stdlib-workaround lane keeps the GA workaround-scope boundary,
the final-candidate workaround-free owner, and the final-candidate retained-
workaround demotion/end-date owner green together on one maintained proof path
instead of leaving that closure implied across separate launch-gate,
final-candidate, or historical Express notes.

The current no-product-owned-stdlib-workaround bundle is exactly:

1. `make check-release-workaround-scope`
2. `make check-release-final-candidate-stdlib-workaround-free`
3. `make check-release-final-candidate-retained-workaround-notes`

Treat `Canonical Workaround Scope Boundary`, `Canonical Final-Candidate Critical
Stdlib Workaround-Free Proof`, and `Canonical Final-Candidate Retained
Workaround Demotion Or End-Date Proof` as the downstream prerequisite owners for
those three same-surface proofs. This aggregate lane closes only the exact
Stage 9 exit criterion `no product-owned stdlib workaround remains for
GA-critical flows`; it does not replace the separate supported-platform evidence
lane, the module/IR closure lane, or the final GA tagging/review lanes.

Treat `make check-release-no-product-owned-stdlib-workaround` as the focused
combined proof for this exit criterion: it must rerun the three commands above
on the same current release-governance lane before Stage 9 may claim that no
product-owned stdlib workaround remains for GA-critical flows.

Run `make check-release-no-product-owned-stdlib-workaround` after editing Stage
9 workaround-removal docs, final-candidate workaround wording, Express
workaround inventory/known-issues/troubleshooting boundaries, or contributor-
facing guidance about workaround-free GA-critical stdlib flows so this exit
criterion stays executable instead of spreading across prose-only owner lanes.

## Current Public Maturity Model

Stages 1-8 describe implementation breadth and historical completion, not public release certification.

Stage 9 is the active release-readiness and GA-closing stage for the current public line.

Until the launch-blocking work in `docs/stages/stage9-ga-launch-gate.md` and `docs/stages/stage9-product-release-todo.md` is closed, the current public line remains Alpha / early Beta and must not be described as a finished GA/stable release.

README, FAQ, stage docs, and Express docs should either quote this maturity-model wording directly or route readers back to this section as the canonical owner for public maturity-model language.

Run `make check-release-readme-maturity` after editing this section or `README.md` so the README maturity model stays tied to this owner.

## Canonical Public-Doc Maturity Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `maturity wording is consistent across README, FAQ, stage docs, Express docs, and changelog`.

The canonical closure proof for that child is `make check-release-public-doc-maturity`.

That aggregate lane must rerun `make check-release-readme-maturity`, `make check-release-faq-maturity`, `make check-release-stage-express-maturity`, and `make check-release-changelog-notes-maturity` together so README, FAQ, stage docs, Express docs, and changelog all stay on the same current Stage 9 maturity line.

Run `make check-release-public-doc-maturity` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, or this section so the launch-gate public-doc maturity lane stays executable.

Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for the launch-gate maturity-contradiction child itself.

## Canonical GA Maturity-Contradiction Parent Proof

Use this section as the single owner for when the Stage 9 GA launch-gate parent `Remove or fix all maturity contradictions across README, FAQ, and stage docs` is actually closed.

That parent is closed only when both of its exact child proofs stay green together on the same current commit:

1. `make check-release-public-doc-maturity`
2. `make check-release-version-consistency`

Treat `Canonical Public-Doc Maturity Proof` and `Canonical Version Consistency Checks` as the downstream focused owners for those two child lanes. This aggregate lane closes only the exact GA launch-gate parent `Remove or fix all maturity contradictions across README, FAQ, and stage docs`; it does not replace the later release-train, release-readiness-owner, or candidate-procedure parents.

Treat `make check-release-ga-maturity-contradictions` as the focused combined proof for this parent: it must rerun the public-doc maturity lane and the release-identity/version-consistency lane together before the launch gate may claim that the maturity/version contradiction parent is closed.

Run `make check-release-ga-maturity-contradictions` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage9-ga-launch-gate.md`, or this section so the launch-gate maturity/version contradiction parent stays executable instead of depending on separate child checks only.

## Canonical Stage 7 Certification Boundary Proof

Use this section as the single owner for the Stage 9 product child `Explicitly document that Stage 7 component completion reflects implementation breadth, not public release certification`.

The canonical closure proof for that child is `make check-release-stage7-certification-story`.

That aggregate lane must rerun `make check-release-stage7-certification-boundary` and `make check-release-stage7-truth-source-link` together so the Stage 7 roadmap surfaces keep both the non-certification wording and the canonical Stage 9 release-owner link on one maintained maturity boundary.

Run `make check-release-stage7-certification-story` after editing `docs/stages/README.md`, `docs/stages/stage7-todo.md`, `docs/stages/stage7-production-readiness-assessment.md`, `docs/project/RELEASE.md`, or the Stage 9 queue docs so the Stage 7 certification-boundary lane stays executable instead of depending on two disconnected focused checks.

## Canonical Public Release-Maturity Wording Proof

Use this section as the single owner for the Stage 9 product child `Define canonical wording for Alpha, Beta, RC, and GA and use it everywhere`.

The canonical closure proof for that child is `make check-release-public-maturity-wording`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-public-doc-maturity`, and `make check-release-maturity-terms` together so the current public line, the canonical Alpha/Beta/RC/GA definitions, and the public docs that mention release maturity stay on one Stage 9 release-maturity contract.

Run `make check-release-public-maturity-wording` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/VERSIONING.md`, `docs/project/RELEASE.md`, or this section so the product-queue public release-maturity wording lane stays executable.

Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for the product-queue release-maturity wording child itself.

## Canonical Public-Doc Release Story Proof

Use this section as the single owner for the Stage 9 product acceptance child `public docs agree on current version maturity`, the Stage 9 GA launch-gate child `maturity, version, and release-status wording agree across all public-facing docs`, the Stage 9 GA release child `current public-doc release story keeps maturity, version, and release-status wording aligned across public docs`, and the Stage 9 GA exit-evidence child `public-facing docs keep one aligned release-status sentence, one shared maturity model, and one current release identity`.

The canonical closure proof for that child is `make check-release-public-doc-release-story`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-public-doc-maturity`, and `make check-release-version-consistency` together so public-facing docs keep one aligned release-status sentence, one shared maturity model, and one current release identity.

Run `make check-release-public-doc-release-story` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `docs/project/RELEASE.md`, or this section so the launch-gate public-doc release-story lane stays executable.

Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for the product acceptance child, the GA launch-gate summary child, the GA release child, and the GA exit-evidence child itself.

## Canonical README / FAQ / Stage Overview Release-Truth Proof

Use this section as the single owner for the Stage 9 product child `README.md`, `docs/guides/FAQ.md`, and `docs/stages/README.md` share one checker-backed current release-truth lane`.

The canonical closure proof for that child is `make check-release-readme-faq-stage-entrypoints`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-readme-maturity`, `make check-release-faq-maturity`, `make check-release-stage-overview-maturity`, and `make check-release-doc-truth-source-status` together so the top-level README, the public FAQ, and the stage overview all keep one aligned Stage 9 release-status/maturity story and point back to the same canonical owner.

Run `make check-release-readme-faq-stage-entrypoints` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/project/RELEASE.md`, or this section so the README/FAQ/stage-overview release-truth lane stays executable.

Public docs may still point readers at the focused per-surface checks above, but this aggregate lane is the canonical closure proof for that Stage 9 product child itself.

## Canonical README Final-Candidate Maturity Proof

Use this section as the single owner for the Stage 9 product child `verify README reflects the final candidate maturity/state`.

The canonical closure proof for that child is `make check-release-readme-final-candidate-maturity`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-readme-maturity`, `make check-release-public-train-naming`, and `make check-release-doc-truth-source-status` together so the top-level README keeps the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same `Alpha -> Beta -> RC -> GA` train wording, and the same canonical owner links as the maintained final candidate status story.

Run `make check-release-readme-final-candidate-maturity` after editing `README.md`, `docs/project/RELEASE.md`, or this section so the README final-candidate maturity/state lane stays executable.

README.md may still point readers at the focused owner sections above, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.

## Canonical Stage Overview Final-Candidate Maturity Proof

Use this section as the single owner for the Stage 9 product child `verify `docs/stages/README.md` reflects the same final candidate maturity/state`.

The canonical closure proof for that child is `make check-release-stage-readme-final-candidate-maturity`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-stage-overview-maturity`, `make check-release-public-train-naming`, and `make check-release-doc-truth-source-status` together so `docs/stages/README.md` keeps the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same `Alpha -> Beta -> RC -> GA` train wording, and the same canonical owner links as the maintained final candidate status story.

Run `make check-release-stage-readme-final-candidate-maturity` after editing `docs/stages/README.md`, `docs/project/RELEASE.md`, or this section so the stage-overview final-candidate maturity/state lane stays executable.

`docs/stages/README.md` may still point readers at the focused owner sections above, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.

## Canonical Final-Candidate Status Docs Proof

Use this section as the single owner for the Stage 9 product parent `Verify README and `docs/stages/README.md` are consistent with the final candidate status`.

The canonical closure proof for that parent is `make check-release-final-candidate-status-docs`.

That aggregate lane must rerun `make check-release-readme-final-candidate-maturity` and `make check-release-stage-readme-final-candidate-maturity` together so the top-level README and `docs/stages/README.md` keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, the same `Alpha -> Beta -> RC -> GA` train wording, and the same truth-source owner routing as the maintained final candidate status story.

Run `make check-release-final-candidate-status-docs` after editing `README.md`, `docs/stages/README.md`, `docs/project/RELEASE.md`, or this section so the final-candidate status-docs parent stays executable.

Treat `Canonical README Final-Candidate Maturity Proof` and `Canonical Stage Overview Final-Candidate Maturity Proof` as downstream child owners of this parent lane rather than substitute closure on their own.

## Canonical Final-Candidate CLI Driver Documentation Proof

Use this section as the single owner for the Stage 9 product child `verify canonical CLI driver docs point to `src/main.cpp``.

The canonical closure proof for that child is `make check-release-final-candidate-cli-driver-docs`.

That aggregate lane must rerun `make check-release-target-drivers` so the maintained release-driver docs, the shipped `release-*` wrapper graph, and the canonical `src/main.cpp` ownership claim all stay on the same current final-candidate story instead of drifting into auxiliary-tool mains, deleted legacy driver paths, or undocumented alternate release-line entrypoints.

Run `make check-release-final-candidate-cli-driver-docs` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, or release-driver docs so the final-candidate CLI driver lane stays executable.

Release-driver docs may still point readers at the more focused build-matrix and ownership sections below, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.

## Canonical Final-Candidate CLI Exception Documentation Proof

Use this section as the single owner for the Stage 9 product child `verify the release-line CLI exception list is explicit and currently empty`.

The canonical closure proof for that child is `make check-release-final-candidate-cli-exceptions`.

That aggregate lane must rerun `make check-dual-track-ownership` so the maintained release-driver docs, the zero-exception release-line policy, and the canonical `src/main.cpp` ownership claim all stay on the same current final-candidate story instead of drifting into implied alternate release-line entrypoints or undocumented shipped exceptions.

The current release-line CLI exception list is explicitly `none`; any future shipped exception would need to be recorded here intentionally before the child can remain closed.

Run `make check-release-final-candidate-cli-exceptions` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, or release-driver exception wording so the final-candidate CLI exception lane stays executable.

This lane only closes the explicit zero-exception list itself; documented auxiliary tool mains staying outside that list remain a separate Stage 9 child.

## Historical Stage 9 Canonical Non-Release Tool Entrypoint Boundary Proof

**Historical snapshot only.** This preserved Stage 9 driver-ownership proof
does not define the current portable-release payload. The current bundle
contains `vj`, `vjc`, `vjbuild`, `vjfmt`, and `vjdoc`; only `vjpm` and test-only
entrypoints remain outside that payload. Use the release-artifact layout and
the current portable-release plans above for present release decisions.

Use this section as the single owner for the Stage 9 product child `verify documented non-release tool entrypoints are still intentionally outside the release-line exception list`.

The canonical closure proof for that child is `make check-release-final-candidate-non-release-tool-entrypoints`.

That aggregate lane must rerun `make check-release-aux-tools`, `make check-release-install-binary-inventory`, and `make check-release-aux-tools-stage9-disposition` so the documented non-release tool entrypoints, shipped-bundle exclusion, public-install boundary, and Stage 9 source/dev-only classification all stay on the same current final-candidate story instead of drifting into implied release-line exceptions.

Documented non-release tool entrypoints are exactly `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, and `src/tools/test_runner.cpp`; they remain dedicated auxiliary/test entrypoints rather than shipped `vj` / `release-*` driver exceptions.

Run `make check-release-final-candidate-non-release-tool-entrypoints` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `src/tools/test_runner.cpp`, `Makefile`, or contributor-facing wording about non-release tool entrypoints so this final-candidate boundary stays executable.

This lane closes the documented non-release tool entrypoint boundary itself; the explicit zero-exception shipped release-line list above remains the separate closure proof for shipped `vj` / `release-*` behavior.

## Canonical Final-Candidate CLI Driver Truth Proof

Use this section as the single owner for the Stage 9 product parent `Verify canonical driver documentation points to `main.cpp` if that remains the release truth`.

The canonical closure proof for that parent is `make check-release-final-candidate-cli-driver-truth`.

That aggregate lane must rerun `make check-release-final-candidate-cli-driver-docs`, `make check-release-final-candidate-cli-exceptions`, and `make check-release-final-candidate-non-release-tool-entrypoints` together so the final-candidate release-driver story keeps the canonical `src/main.cpp` owner, the explicit zero-exception shipped release-line policy, and the documented auxiliary/test entrypoint boundary on one maintained proof lane instead of drifting into implied alternate release-line paths.

Run `make check-release-final-candidate-cli-driver-truth` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `Makefile`, release-driver docs, release-driver exception wording, or documented non-release tool entrypoints so this final-candidate parent lane stays executable.

Treat `Canonical Final-Candidate CLI Driver Documentation Proof`, `Canonical Final-Candidate CLI Exception Documentation Proof`, and `Canonical Non-Release Tool Entrypoint Boundary Proof` as downstream child owners of this parent lane rather than substitute closure on their own.

## Canonical Stage Queue Release-State Proof

Use this section as the single owner for the Stage 9 product child `stage queue docs that summarize current release status keep the same release-state and maturity boundary as those public entrypoints`.

The canonical closure proof for that child is `make check-release-stage-queue-release-story`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-public-maturity-wording`, and `make check-release-readme-faq-stage-entrypoints` together so the Stage 9 queue docs keep the same current prerelease identity, the same Alpha / early Beta boundary, and the same canonical owner links as the README/FAQ/stage-overview public entrypoints.

Run `make check-release-stage-queue-release-story` after editing `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or this section so the queue-doc release-state lane stays executable.

Stage queue docs may still point readers at the focused public-entrypoint checks above, but this aggregate lane is the canonical closure proof for that exact Stage 9 product child itself.

## Canonical Documentation Maturity Entrypoint Proof

Use this section as the single owner for the Stage 9 product child `public entrypoints, final-candidate status docs, and Stage 9 queue docs share one checker-backed current prerelease maturity story`.

The canonical closure proof for that child is `make check-release-documentation-maturity-entrypoints`.

That aggregate lane must rerun `make check-release-readme-faq-stage-entrypoints`, `make check-release-final-candidate-status-docs`, and `make check-release-stage-queue-release-story` together so the README/FAQ/stage-overview release-truth lane, the final-candidate README/stage-overview lane, and the Stage 9 queue release-state lane keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, and the same truth-source routing on one maintained documentation-maturity lane instead of drifting apart through separate owner notes.

Run `make check-release-documentation-maturity-entrypoints` after editing `README.md`, `docs/guides/FAQ.md`, `docs/stages/README.md`, `docs/stages/stage9-product-release-todo.md`, `docs/stages/stage9-ga-launch-gate.md`, `docs/project/RELEASE.md`, or this section so the current-prerelease documentation-maturity lane stays executable.

This lane closes the shared current-prerelease entrypoint/queue story itself; the broader public maturity-wording lane for framework, changelog, and release-governance docs remains a separate Stage 9 child.

## Canonical Framework Changelog Release-Governance Maturity Proof

Use this section as the single owner for the Stage 9 product child `framework, changelog, and release-governance docs reuse the same Alpha / early Beta maturity wording and current release identity`.

The canonical closure proof for that child is `make check-release-framework-changelog-release-governance-maturity`.

That aggregate lane must rerun `make check-release-stage-express-maturity`, `make check-release-changelog-notes-maturity`, and `make check-release-public-maturity-wording` together so the framework-doc lane, the checked-in changelog/release-notes lane, and the release-governance maturity/identity lane keep the same current prerelease identity, the same Alpha / early Beta maturity boundary, and the same canonical owner wording on one maintained Stage 9 proof lane instead of drifting apart through separate closure notes.

Run `make check-release-framework-changelog-release-governance-maturity` after editing `docs/express/vj-express-framework.md`, `stdlib/express/README.md`, `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `docs/stages/stage9-product-release-todo.md`, or this section so the shared framework/changelog/release-governance maturity lane stays executable.

This lane closes the framework/changelog/release-governance maturity story itself; the broader release-line identity lane for binaries, tags, docs, and notes remains a separate Stage 9 child.

## Canonical Release-Line Identity Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `changelog, binaries, and tag identity all point to the same release line`, the Stage 9 GA release child `current release-line identity keeps version strings, release notes, tag name, artifact names, and changelog entry on one release line`, and the Stage 9 product child `keep one aggregate proof that tag, docs, binaries, and notes stay on one current release identity`.

The canonical closure proof for that child is `make check-release-line-identity`.

That aggregate lane must rerun `make check-release-version-consistency` and `make check-release-candidate-branch-tag-procedure` together so the built CLI/tool binaries, the current `CHANGELOG.md` release heading, the published `vj-<version>-<target>` artifact identity, and the candidate/final tag lane all stay on one current `<release-identity>` instead of drifting into separate release lines.

Run `make check-release-line-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing release-line identity wording so this launch-gate lane stays executable.

Public release-governance docs may still point readers at the focused version and candidate-tag checks above, but this aggregate lane is the canonical closure proof for the launch-gate release-line identity child, the GA release child, and the product-queue aggregate current-release-identity child itself.

## Canonical GA Naming Scope

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `GA-facing language/API naming targets are explicitly scoped`.

The current GA naming scope is intentionally narrow and explicit:

- `docs/standards/vj-style-guide.md` owns the product naming rule itself: GA-facing VJ source stays camelCase-first for files, modules, functions, fields, variables, and public stdlib entrypoints, while `PascalCase` stays the rule for types and `UPPER_CASE` remains reserved for true constants.
- `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is the executable GA naming gate for launch-critical stdlib exports under `stdlib/std` and `stdlib/express`.
- GA docs/examples/tutorials must teach camelCase as the canonical VJ naming style and must not present `snake_case` as the equal-first-class public product style for the current release line.
- New launch-scope `.vj` files or exported declarations added on the GA path must follow the camelCase-first rule immediately instead of relying on a later compatibility alias or naming-cleanup pass.

This child only scopes the GA naming target surfaces. It does not, by itself, close the later launch-gate children `remaining `snake_case`-dominant public surfaces are inventoried and classified` or `rename, quarantine, or demote non-GA naming surfaces before GA claims are made`.

Treat remaining compatibility aliases, experimental/internal helpers, and broader repo-wide naming debt as downstream inventory/classification work unless they are already inside the explicit GA naming scope above.

Run `make check-release-ga-naming-scope` after editing this section, `docs/standards/vj-style-guide.md`, contributor-facing GA naming guidance, or the launch-stdlib camelCase gate contract so the Stage 9 naming scope stays executable.

## Public GA-Facing snake_case Presentation Inventory

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `GA-facing public docs/examples that still default to `snake_case` are inventoried and classified`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker is public presentation drift in docs/examples rather than another compiler/runtime/linter defect.

This inventory is intentionally limited to current GA-facing or public-facing docs/example lanes that still present VJ callable names to readers. It does not yet rename those surfaces; it makes the remaining blocker explicit so the next child can close one public lane at a time.

Run `make check-release-public-snake-case-presentation-inventory` after editing this section, `stdlib/express/README.md`, or the listed public `examples/**` lanes so the current naming-presentation blocker stays executable.

| Scope | Files with snake_case callable names | Total snake_case callable names | Classification | Current contract | Follow-up lane |
| --- | --- | --- | --- | --- | --- |
| `README.md` | 0 | 0 | `current GA entrypoint` | top-level public repo entrypoint already stays camelCase-first for VJ callable examples | keep green while deeper example lanes are renamed |
| `docs/guides/FAQ.md` | 0 | 0 | `current GA explainer` | current FAQ examples already stay camelCase-first for VJ callable examples | keep green while deeper example lanes are renamed |
| `stdlib/express/README.md` | 0 | 0 | `GA onboarding doc` | current supported Express owner doc now keeps its quick-start and first production-style onboarding snippets camelCase-first for VJ helper names | keep green while the remaining public onboarding lanes are renamed |
| `examples/tutorial/**` | 0 | 0 | `GA tutorial lane` | top-level GA tutorial entrypoints now stay camelCase-first for VJ callable examples, so this lane no longer blocks GA naming presentation directly | keep green while the remaining public demo and advanced lanes are renamed or demoted |
| `examples/express/**` | 11 | 39 | `GA Express example lane` | the GA onboarding subset in `examples/express/**` now stays camelCase-first, while the remaining public diagnostic/perf/experimental examples in that directory still present snake_case callable names | rename or demote the remaining non-onboarding express examples before GA claims |
| `examples/demos/**` | 0 | 0 | `public demo lane` | public demos are now camelCase-first at the runnable source surface, but they remain below-GA reference material rather than a default onboarding path | keep the below-GA routing explicit unless a later owner promotes demos |
| `examples/advanced/**` | 17 | 38 | `public advanced/reference lane` | public advanced examples still present snake_case callable names, so they must be renamed or explicitly labeled below-GA before GA claims | rename or demote advanced examples before GA claims |

## Express GA Onboarding CamelCase Lane

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `remaining GA onboarding Express examples in `examples/express/**` stop teaching `snake_case` handler/helper names as the default VJ shape`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child was the public onboarding example presentation itself rather than another compiler/runtime/linter defect.

This lane is intentionally limited to the GA onboarding file list published in `examples/express/README.md`. Perf-lab, diagnostic, and experimental example probes in `examples/express/**` remain tracked by the broader public presentation inventory until a later rename-or-demotion pass reaches them.

Run `make check-release-express-onboarding-camelcase` after editing the listed onboarding examples, `examples/express/README.md`, or this section so the Express GA onboarding naming lane stays executable.

| Onboarding file | Onboarding file | Onboarding file | Onboarding file | Onboarding file | Onboarding file | Onboarding file | Onboarding file | Onboarding file | Onboarding file |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `examples/express/hello.vj` | `examples/express/restApi.vj` | `examples/express/staticServer.vj` | `examples/express/middleware.vj` | `examples/express/routeMiddlewareTutorial.vj` | `examples/express/bodyParserExample.vj` | `examples/express/todoApi.vj` | `examples/express/negativePathExample.vj` | `examples/express/mountedRouterApp.vj` | `examples/express/healthReadiness.vj` |

## GA Tutorial CamelCase Lane

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `top-level GA tutorial entrypoints in `examples/tutorial/**` stop teaching `snake_case` helper names as the default VJ shape`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child was the GA tutorial presentation itself rather than another compiler/runtime/linter defect.

This lane is intentionally limited to the current top-level tutorial entrypoints that still taught snake_case callable names in runnable code. The broader demo/advanced/public presentation lanes remain tracked by the surrounding inventory until later rename-or-demotion passes reach them.

Run `make check-release-tutorial-onboarding-camelcase` after editing the listed tutorial entrypoints, `examples/tutorial/README.md`, or this section so the GA tutorial naming lane stays executable.

| Tutorial file | Tutorial file | Tutorial file | Tutorial file | Tutorial file |
| --- | --- | --- | --- | --- |
| `examples/tutorial/05Functions.vj` | `examples/tutorial/08EnumsDemo.vj` | `examples/tutorial/08EnumsMatch.vj` | `examples/tutorial/08EnumsSimple.vj` | `examples/tutorial/09ErrorHandling.vj` |

## Public GA Onboarding CamelCase Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `top-level GA onboarding docs/examples stop teaching `snake_case` helper names as the default VJ shape`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child was summary-lane closure across the already-renamed onboarding docs/examples rather than another compiler/runtime/linter defect.

This aggregate lane is intentionally limited to the current GA onboarding entrypoints: the first Express onboarding lane in `stdlib/express/README.md`, `examples/express/README.md`, and `examples/express/hello.vj`; the remaining GA onboarding Express example set; and the top-level GA tutorial entrypoints.

That aggregate lane must rerun `make check-release-public-snake-case-presentation-inventory`, `make check-release-express-onboarding-camelcase`, and `make check-release-tutorial-onboarding-camelcase` together so the onboarding summary child closes on one maintained proof instead of three disconnected sub-lanes.

Run `make check-release-public-onboarding-camelcase` after editing `stdlib/express/README.md`, `examples/express/README.md`, `examples/express/hello.vj`, the GA onboarding `examples/express/*.vj` file list, the listed top-level tutorial entrypoints, or this section so the onboarding-summary naming lane stays executable.

## Public Demo Below-GA Lane

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `examples/demos/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child is public demo-lane presentation rather than another compiler/runtime/linter defect.

This lane is intentionally limited to the public demo entrypoints that currently route readers into `examples/demos/**`: `examples/README.md`, `examples/demos/README.md`, and the Express example index in `examples/express/README.md`. Even after the runnable demo lane moved to camelCase-first filenames and local helper names, those entrypoints must still say clearly that demos are below-GA reference material and not the default GA onboarding path.

Run `make check-release-demo-below-ga-lane` after editing `examples/README.md`, `examples/demos/README.md`, `examples/express/README.md`, or this section so the demo-lane demotion stays executable.

The current demo-lane contract is:

- `examples/README.md` may still list demos, but it must describe `examples/demos/**` as a below-GA lane instead of a first-path public onboarding surface.
- `examples/demos/README.md` must open with explicit below-GA wording and route GA onboarding readers back to the tutorial / Express / release-owned entrypoints.
- `examples/express/README.md` must not list `../demos/expressDemo.vj` as a preferred GA onboarding example while it remains on the demo lane.

## Public Advanced Below-GA Lane

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `examples/advanced/**` is explicitly labeled below-GA while remaining snake_case callable names stay outside GA onboarding claims`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child is public advanced-lane presentation rather than another compiler/runtime/linter defect.

This lane is intentionally limited to the public advanced entrypoints that currently route readers into `examples/advanced/**`: `examples/README.md` and `examples/advanced/README.md`. Until a later rename pass closes the advanced naming residue itself, those entrypoints must both say clearly that advanced examples are below-GA reference material and not the default GA onboarding path.

Run `make check-release-advanced-below-ga-lane` after editing `examples/README.md`, `examples/advanced/README.md`, or this section so the advanced-lane demotion stays executable.

The current advanced-lane contract is:

- `examples/README.md` may still list advanced examples, but it must describe `examples/advanced/**` as a below-GA lane instead of a first-path public onboarding surface.
- `examples/advanced/README.md` must open with explicit below-GA wording and route GA onboarding readers back to the tutorial / Express / release-owned entrypoints.
- Public example-running snippets may still demonstrate `examples/advanced/**`, but they must label the lane as below-GA reference material instead of implying current GA onboarding status.

## Public Presentation CamelCase Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `public GA-facing surfaces no longer default to `snake_case` presentation`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the executable naming gate: `python3 scripts/checks/language/check_vj_camelcase.py --scope launch-stdlib --baseline scripts/checks/language/data/vj_camelcase_launch_baseline.txt --fail-on-new-violations` is already green, so the remaining blocker for this child was summary-lane closure across the already-owned public presentation sublanes rather than another compiler/runtime/linter defect.

This aggregate lane is intentionally limited to the current public naming-presentation owners: the public inventory lane, the GA onboarding summary lane, the below-GA demo lane, and the below-GA advanced lane.

That aggregate lane must rerun `make check-release-public-snake-case-presentation-inventory`, `make check-release-public-onboarding-camelcase`, `make check-release-demo-below-ga-lane`, and `make check-release-advanced-below-ga-lane` together so the presentation-summary child closes on one maintained proof instead of four disconnected sub-lanes.

Run `make check-release-public-presentation-camelcase` after editing `stdlib/express/README.md`, the public `examples/tutorial/**`, `examples/express/**`, `examples/demos/**`, or `examples/advanced/**` lanes, or this section so the public presentation naming lane stays executable.

## Remaining Non-GA snake_case VJ Source Inventory

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `remaining `snake_case`-dominant public surfaces are inventoried and classified` after the launch-scope camelCase gate and stdlib compatibility-tail collapse inventory are already green.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out at the detection layer: `scripts/checks/language/check_vj_camelcase.py` already exposes the remaining non-launch `.vj` files that still export `snake_case`, so the blocker here is release-owner inventory/classification drift rather than a missing compiler/runtime/linter scan path.

This inventory is intentionally limited to remaining non-GA `.vj` source files with exported `snake_case` names. Archive/reference docs that preserve historical snippets stay on the next downstream naming child until they receive their own explicit inventory/classification owner.

Public examples/readmes must not point at any path in the inventory table below as if it were a GA example or onboarding module surface.

| Path | snake_case export count | Classification | Current contract | Follow-up lane |
| --- | --- | --- | --- | --- |
| `tests/bugs/funcArrayCrossModuleLib.vj` | 3 | `regression helper module` | test-only imported helper for focused bug coverage; not a product API surface | keep test-only until renamed or removed with the owning regression |
| `tests/bugs/structSizes.vj` | 3 | `regression helper module` | test-only imported helper for focused bug coverage; not a product API surface | keep test-only until renamed or removed with the owning regression |
| `tests/bugs/callHandlerImportedExportHelperLib.vj` | 1 | `regression helper module` | test-only imported helper for focused bug coverage; not a product API surface | keep test-only until renamed or removed with the owning regression |
| `tests/bugs/testCallHandlerPrivateFunctionGate.vj` | 1 | `regression helper module` | test-only imported helper for focused bug coverage; not a product API surface | keep test-only until renamed or removed with the owning regression |
| `tests/express/responseHeadersCrossModuleHelper.vj` | 3 | `regression helper module` | test-only imported helper for Express regression coverage; not a product API surface | keep test-only until renamed or removed with the owning regression |

The downstream child `demo-only, fixture-only, and regression-helper `.vj` snake_case surfaces are quarantined under obviously non-GA paths or labels` stays open until every inventory-listed file below carries an explicit non-GA quarantine banner at the file entrypoint and keeps that banner aligned with its classified non-GA role.

Run `make check-release-remaining-snake-case-inventory` after editing this section, any remaining non-GA `.vj` snake_case export surface listed below, or contributor-facing naming-classification guidance so the downstream inventory/classification lane stays executable.

Run `make check-release-non-ga-snake-case-quarantine` after editing this section, any inventory-listed non-GA `.vj` snake_case surface, or contributor-facing quarantine guidance so the downstream quarantine lane stays executable.

Run `make check-release-public-non-ga-snake-case-paths` after editing the root README, public example/readme surfaces, this inventory, or contributor-facing guidance for the downstream public-example demotion lane.

## Archive/Reference Historical snake_case VJ Snippet Inventory

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `archive/reference docs that intentionally preserve historical snake_case VJ snippets are inventoried and classified`.

The `VJ Language C++ source-layer root cause` was checked first and ruled out at the detection layer for this child: the blocker was not another compiler/runtime/linter gap, but the absence of one explicit release-owned table for archive/reference docs that intentionally preserve historical VJ `snake_case` snippets after the current GA naming scope moved to camelCase-first.

This inventory is intentionally limited to archive/reference docs that contain fenced `vj` snippets with `snake_case` callable identifiers. It is not an exemption for current GA docs/examples/tutorials, which must still stay camelCase-first under `Canonical GA Naming Scope`.

This downstream child stays open until every inventoried archive/reference doc says clearly at its owning entrypoint that the preserved `snake_case` snippets are historical-only reference material rather than current GA naming guidance.

| Path | unique snake_case callable identifiers in `vj` snippets | Classification | Current contract | Follow-up lane |
| --- | --- | --- | --- | --- |
| `docs/completed/bytecode-linker-implementation.md` | 1 | `historical implementation archive` | completed linker write-up keeps one archived pre-GA VJ helper-name snippet; not current language naming guidance | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/implementation/exception-handling-ir-implementation.md` | 1 | `historical implementation archive` | completed exception-handling design note keeps one archived pre-GA VJ helper-name snippet; not current GA API guidance | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/implementation/exception-standard-library.md` | 10 | `historical implementation archive` | completed exception-stdlib design note preserves archived pre-GA helper naming in VJ snippets; not current public stdlib contract | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/lambda-completion-analysis.md` | 1 | `historical implementation archive` | completed lambda analysis keeps one archived pre-GA VJ helper-name snippet; not current language naming guidance | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/phase-g-performance-implementation-plan.md` | 12 | `historical phase plan` | archived performance/TLS plan preserves pre-GA VJ API naming in plan snippets; not current supported net/express naming guidance | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/phase-g1-radix-router-completion-summary.md` | 5 | `historical phase summary` | archived radix-router summary preserves pre-GA router/app helper names in VJ snippets; not current public router contract | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/phase-g1-radix-router-final.md` | 4 | `historical phase summary` | archived radix-router final note preserves pre-GA router/object helper names in VJ snippets; not current GA naming guidance | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/phase-g1-radix-router-implementation.md` | 7 | `historical phase summary` | archived radix-router implementation write-up preserves pre-GA router helper names in VJ snippets; not current public router contract | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/phase-g3-tls-completion-summary.md` | 5 | `historical phase summary` | archived TLS completion summary preserves pre-GA transport/helper names in VJ snippets; not current supported TLS naming guidance | keep archived until the doc is retired or relabeled more explicitly |
| `docs/completed/vm-null-to-nan-bug-investigation.md` | 3 | `historical bug investigation` | archived VM bug investigation preserves pre-GA regression snippets for root-cause context; not current language naming guidance | keep archived until the doc is retired or relabeled more explicitly |

Run `make check-release-archive-snake-case-docs` after editing this section, any listed archive/reference doc, or contributor-facing historical-naming guidance so the downstream archive/reference naming inventory stays executable.

Run `make check-release-archive-snake-case-historical-labels` after editing this section, any listed archive/reference doc, or the Stage 9 naming-lane historical-label guidance so the downstream entrypoint-labeling lane stays executable.

## Stage 7 Proposed GA Gate Inventory

Use this block as the single current carry-forward inventory owner for the Stage 7 proposed GA exit gates that still matter on the Stage 9 release line.

The Stage 7 assessment remains historical context, not a second live release checklist: every proposed Stage 7 GA gate must either point at a current Stage 9 owner section/check lane or be explicitly retired/replaced when the old wording no longer matches the real release workflow.

| Proposed Stage 7 GA gate | Current carry-forward status | Current Stage 9 owner |
| --- | --- | --- |
| `zig build test` + `test-w15-backend` green without subprocess retry | Still active | `docs/stages/stage9-ga-launch-gate.md` launch-blocking stability workstream and its focused no-retry proof lanes |
| ASAN/UBSAN clean on supported platforms | Still active | `docs/stages/stage9-ga-launch-gate.md` current baseline plus candidate evidence rerun item for sanitizer gates |
| No P0/P1 open issues in `docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` | Retired as written; replaced by a Stage 9 scoped tracker gate | `docs/stages/stage9-product-release-todo.md` candidate-release gate `Confirm zero open P0/P1 issues in the scoped release tracker`; `WEEK19_ISSUE_TRIAGE.md` remains historical evidence, not the live owner |
| Express stdlib free of compiler-bug workarounds (or documented temporary with end date) | Still active | `docs/stages/stage9-ga-launch-gate.md` Express/router workaround-removal gate plus `docs/stages/stage9c-express-commercial-readiness.md` for the supported Express surface |
| Single canonical compiler driver documented (`main.cpp` path) | Still active | `docs/stages/stage9-product-release-todo.md` dual-track / canonical-driver workstream plus `make check-dual-track-ownership` |
| README and `docs/stages/README.md` consistent with the current release assessment | Still active, but generalized to the Stage 9 truth-source model | `docs/stages/stage9-product-release-todo.md` public-doc consistency workstream plus `make check-release-readme-maturity` and `make check-release-stage7-truth-source-link` |
| Multi-platform release smoke tests (Week 20 Day 96) | Still active, but generalized beyond the historical Week 20 plan | `docs/stages/stage9-product-release-todo.md` release-distribution/install validation workstream and candidate evidence checklist |

### Still-Active Stage 7 Gate To Stage 9 Owner/Check Map

Use this focused map when a still-active Stage 7 GA gate needs its exact current Stage 9 owner section and proof lane, not just the broader workstream name.

| Still-active Stage 7 GA gate | Canonical Stage 9 owner section | Focused proof lane |
| --- | --- | --- |
| `zig build test` + `test-w15-backend` green without subprocess retry | `docs/stages/stage9-ga-launch-gate.md` -> `Workstream 1: Release-Gate Stability` | `zig build test` and `zig build test-w15-backend` |
| ASAN/UBSAN clean on supported platforms | `docs/stages/stage9-product-release-todo.md` candidate-release gate `rerun sanitizer gates on the candidate`, with the current minimum baseline still recorded in `docs/stages/stage9-ga-launch-gate.md` | `zig build test -Dasan=true -Dubsan=true` |
| Express stdlib free of compiler-bug workarounds (and any retained workaround-shaped text is explicitly outside GA scope) | `docs/stages/stage9-ga-launch-gate.md` -> `GA-critical stdlib flows are workaround-free`, with `docs/stages/stage9c-express-commercial-readiness.md` as the supported public Express surface owner and `Canonical Workaround Scope Boundary` as the release-governance owner | `make check-release-workaround-scope`, `make check-release-express-known-issues`, and `make check-release-stage-express-maturity` |
| Single canonical compiler driver documented (`main.cpp` path) | `docs/stages/stage9-product-release-todo.md` dual-track / canonical-driver workstream, enforced through `docs/CONTRIBUTING.md` -> `Dual-Track Ownership Registry` | `make check-dual-track-ownership` |
| README and `docs/stages/README.md` consistent with the current release assessment | `docs/project/RELEASE.md` -> `Current Public Maturity Model` plus `Public Release Truth-Source Status` | `make check-release-readme-maturity`, `make check-release-stage7-truth-source-link`, and `make check-release-doc-truth-source-status` |
| Multi-platform release smoke tests (Week 20 Day 96) | `docs/project/RELEASE.md` -> `Supported GA Platform Matrix` plus `Canonical Release Validation Entry Point`, with the candidate-release gate `rerun declared release build matrix on the candidate` kept in `docs/stages/stage9-product-release-todo.md` | `make check-release-platform-matrix`, `make check-release-target-verification`, and `make release-validate` |

The retired `No P0/P1 open issues in docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` gate is intentionally excluded from this still-active map because it now routes through the separate scoped-tracker replacement recorded in the inventory table above.

Run `make check-release-stage7-gate-inventory` after editing this section, `docs/stages/stage7-production-readiness-assessment.md`, or `docs/stages/stage9-product-release-todo.md` so the Stage 7 proposed GA gates keep one current Stage 9 carry-forward inventory.

### Retired Or Renamed Stage 7-Only Wording

Use this block when a historical Stage 7 gate phrase still appears nearby but no longer matches the current Stage 9 release workflow as written.

| Historical Stage 7-only wording | Current Stage 9 wording to use instead | Why the old wording is retired/renamed |
| --- | --- | --- |
| `No P0/P1 open issues in docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md` | `Confirm zero open P0/P1 issues in the scoped release tracker` | The live owner is now the scoped Stage 9 GA tracker, while `WEEK19_ISSUE_TRIAGE.md` remains historical evidence only. |
| `README and docs/stages/README.md consistent with the current release assessment` | `Verify README and docs/stages/README.md are consistent with the final candidate status` | The current owner is the canonical Stage 9 release-status/truth-source model, not the older Stage 7 assessment snapshot. |
| `Multi-platform release smoke tests (Week 20 Day 96)` | `rerun declared release build matrix on the candidate` | The live workflow now uses the candidate release matrix and `make release-validate`, not the historical Week 20 milestone label. |

Stage 7 wording that still matches the current workflow may stay as-is in the carry-forward inventory/map above, but wording tied to historical tracker names, assessment snapshots, or milestone labels must be replaced by the current Stage 9 owner phrasing in active release-governance docs.

Run `make check-release-stage7-wording-retirement` after editing this section or `docs/stages/stage9-product-release-todo.md` so historical Stage 7-only release wording stays retired or renamed on the active Stage 9 lane.

## Canonical Stage 7 Gate Carry-Forward Proof

Use this block as the single release-governance owner for the Stage 9 product parent `Carry forward the Stage 7 proposed GA gates into the actual release workflow instead of leaving them only in the assessment doc`.

The canonical closure proof for that parent is `make check-release-stage7-gate-carry-forward`.

That aggregate lane must rerun `make check-release-stage7-gate-inventory`, `make check-release-stage7-gate-mapping`, and `make check-release-stage7-wording-retirement` together so the current carry-forward inventory, the still-active owner/check map, and the retired Stage 7 wording replacements stay green on the same Stage 9 release lane instead of drifting as three unrelated historical notes.

Treat `Stage 7 Proposed GA Gate Inventory`, `Still-Active Stage 7 Gate To Stage 9 Owner/Check Map`, and `Retired Or Renamed Stage 7-Only Wording` as the focused downstream owners for the three child lanes. This aggregate lane closes only the exact Stage 9 product parent about carrying forward the still-relevant Stage 7 GA gates into the live Stage 9 workflow.

Run `make check-release-stage7-gate-carry-forward` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage7-production-readiness-assessment.md`, or `docs/stages/stage9-product-release-todo.md` for this Stage 7 carry-forward lane.

## Canonical Major Subsystem Source-Of-Truth Proof

Use this block when contributors need one maintained lookup for the real owner of a major subsystem instead of inferring it from loop history or nearby wrappers.

| Current Stage 9 owner question | Canonical owner section | Focused proof lane |
| --- | --- | --- |
| Contributors can identify the source of truth for major subsystems | `docs/CONTRIBUTING.md` -> `Major subsystem source-of-truth quick map` plus `Dual-Track Ownership Registry` | `make check-dual-track-ownership` |

## Canonical Release-Critical Dual-Ownership Proof

Use this block when a release-critical execution path needs one maintained canonical owner instead of nearby wrappers, tool entrypoints, compatibility mirrors, or generated outputs that only look equally authoritative.

| Release-critical path | Canonical owner lane | Focused proof lane |
| --- | --- | --- |
| Shipped `vj` / `release-*` execution path | `src/main.cpp` plus `build.zig` `install-vj-release`; auxiliary tool mains stay secondary | `make check-dual-track-ownership` |
| Module/import compilation and scheduling path | `include/vj/module.hpp` plus `src/module/*.cpp`, `src/semantic/*.cpp`, and `src/ir/*.cpp`; wrapper/view headers stay secondary | `make check-dual-track-ownership` |
| Runtime / VM execution path | `src/runtime/*.cpp` plus `src/vm/*.cpp`; wrapper/view headers stay secondary | `make check-dual-track-ownership` |
| Supported public C API / embedder path | documented public ABI headers in `include/vj/*.h` plus the canonical C++ owners under `src/**/*.cpp`; `*_interop.cpp` stays bridge-only | `make check-dual-track-ownership` |
| Stdlib compatibility release path | canonical camelCase exports in `stdlib/std/*.vj` plus built-in namespaces such as `_io_*`; legacy `snake_case` aliases stay temporary compatibility-only tails | `make check-dual-track-ownership` |
| Generated release/docs/package outputs | generators such as `tools/generate_docs.sh`, `scripts/checks/language/check_vj_camelcase.py`, and `src/package/package.cpp`; generated outputs stay secondary | `make check-dual-track-ownership` |

## Canonical Release-Critical Compatibility Tails Before RC

Use this block when a release-critical compatibility-only tail is still present on the supported release line and must be classified explicitly instead of being inferred from nearby wrapper or alias prose.

Any release-critical compatibility-only tail that is not listed here is blocked before RC by default until its canonical owner lane, temporary classification, and RC disposition are written here explicitly.

| Release-critical compatibility tail | Classification | Canonical owner lane | RC disposition | Focused proof lane |
| --- | --- | --- | --- | --- |
| Legacy `snake_case` stdlib compatibility aliases in `stdlib/std/*.vj` | `compatibility-only-temporary` | canonical camelCase exports in `stdlib/std/*.vj` plus built-in namespaces such as `_io_*` | `collapse-before-RC`; no blocked exemption or post-RC carry-forward is currently recorded | `make check-dual-track-ownership` |

## Canonical Mandatory Pre-RC Compatibility Collapses

Use this block when the remaining pre-RC compatibility collapses are already implemented on the owning source layer and Stage 9 only needs one maintained closure lane to prove that the collapse set stays explicit.

| Mandatory pre-RC collapse lane | Current owner contract | Focused proof lane |
| --- | --- | --- |
| `stdlib/std/io.vj` compatibility import shim | Removed; `import std.io` and `import std.io as ...` now resolve directly to the builtin `_io_*` namespace path | `$VJ_ARTIFACT_ROOT/bin/vj run tests/module/testStdIoBuiltinNamespaceImport.vj` |
| Remaining legacy `snake_case` stdlib compatibility tails | Explicit file-level inventory only, zero approved post-RC exemptions, and every listed tail remains on the `collapse-before-RC` lane until removed | `make check-stdlib-snake-case-inventory` |

## Canonical Release-Critical Secondary-Surface Fix-Lane Map

Use this block when a release-critical secondary surface reproduces first but must still point maintainers back to the canonical fix lane before framework, wrapper, bridge, test-glue, or generated-output edits start.

| Release-critical secondary surface | Canonical fix lane to check first | Secondary edit is allowed only when |
| --- | --- | --- |
| `stdlib/express/*.vj`, `tests/express/**`, and imported-module `tests/**/*.vj` proof files | `src/module/*.cpp`, `src/semantic/*.cpp`, `src/ir/*.cpp`, `src/runtime/*.cpp`, and `src/vm/*.cpp` | the `VJ Language C++ source-layer root cause` is ruled out or the framework/test forwarding contract itself is the broken surface |
| auxiliary tool mains such as `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, and `src/tools/test_runner.cpp` | `src/main.cpp` plus its owning build/support code for shipped `vj` / `release-*` behavior | the dedicated tool-only contract is the broken surface rather than the shipped release-line driver |
| `include/vj/**/*.hpp` wrapper/view headers and wrapper smoke tests | the owning `src/semantic/*.cpp`, `src/ir/*.cpp`, `src/runtime/*.cpp`, `src/vm/*.cpp`, or documented public ABI header in `include/vj/*.h` | the wrapper/view contract itself is stale after the canonical owner is fixed |
| `src/**/*_interop.cpp` bridge files | the owning `src/**/*.cpp` implementation plus the published `include/vj/*.h` contract | the C ABI forwarding bridge itself is the broken contract |
| legacy `snake_case` compatibility aliases in `stdlib/std/*.vj` | canonical camelCase exports in `stdlib/std/*.vj` plus built-in namespaces such as `_io_*` | the still-supported alias/import contract would drift without the minimum mirror update |
| generated outputs such as `docs/generated/**`, `scripts/checks/language/data/vj_camelcase_launch_baseline.txt`, and `vj.lock` | the owning generator (`tools/generate_docs.sh`, `scripts/checks/language/check_vj_camelcase.py`, or `src/package/package.cpp`) | regenerated output must be refreshed after the generator or policy owner changes |

## Canonical Product Dual-Track Ownership Closure Lane

Use this block as the single maintained closure owner for the Stage 9 product exit criterion `dual-track ownership is resolved or explicitly governed with a canonical source of truth`.

The canonical closure proof for that exact product exit criterion is `make check-dual-track-ownership`.

That aggregate lane must keep the dual-track inventory lanes, canonical-owner registry/classification/RC-action policy, release-line CLI-driver truth, major-subsystem source-of-truth map, release-critical compatibility-tail boundary, and release-critical secondary-surface fix-first routing green together on the same maintained proof path instead of leaving the product exit criterion implied across separate child notes.

Treat `Dual-Track Ownership Registry`, `Major subsystem source-of-truth quick map`, `Canonical Release-Critical Dual-Ownership Proof`, `Canonical Release-Critical Compatibility Tails Before RC`, and `Canonical Release-Critical Secondary-Surface Fix-Lane Map` as the focused downstream owners for this closure lane.

Run `make check-dual-track-ownership` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `build.zig`, `scripts/checks/general/check_dual_track_ownership_policy.py`, or `docs/stages/stage9-product-release-todo.md` for this product dual-track ownership lane.

## Canonical Release-Maturity Terms

Use this block as the single public wording owner for release-maturity labels:

- `Alpha`: early public prerelease for implementation validation; major gaps can still exist, APIs/docs may still change, and the line is not presented as release-ready or production-ready.
- `Beta`: broader prerelease for real-user testing; the intended product surface is mostly defined, but launch-blocking work and final support commitments can still change before RC/GA.
- `RC`: release candidate prerelease for final launch validation; the line is close to GA, but it is still not GA until the remaining launch-blocking checklist and evidence are explicitly closed.
- `GA`: public general-availability release; the launch-blocking checklist is closed, the release evidence is archived, and the supported contract is the one described by the current release-owner docs.

For the current Stage 9 line, public wording must stay on `Alpha / early Beta` unless the release-owner docs are updated together with the actual gate status and evidence.

Public docs that mention Alpha, Beta, RC, or GA should either quote these term definitions directly or link back to this section as the canonical owner for release-maturity terminology. That includes `docs/project/VERSIONING.md` and other contributor-facing release docs that define prerelease labels.

Run `make check-release-maturity-terms` after editing this section or contributor-facing release-maturity wording so the canonical Alpha/Beta/RC/GA language stays tied to one owner.

## Canonical Release-Train Order

Use this block as the single release-governance owner for the ordered Stage 9 public release train:

1. `Alpha`
2. `Beta`
3. `RC`
4. `GA`

This order is strict for the current public line: promotion moves forward through `Alpha -> Beta -> RC -> GA`, and release-governance docs must not invent alternate top-level train names, skip a named stage, or present a different ordering as current policy.

For the current Stage 9 line, public status still remains `Alpha / early Beta` until the release-owner docs, gate status, and archived evidence all change together.

Public release-governance docs should either quote this ordered train directly or link back to this section as the canonical owner for Stage 9 release-train naming and promotion order.

Run `make check-release-train-order` after editing this section or contributor-facing Stage 9 release-train wording so the canonical Alpha/Beta/RC/GA order stays tied to one owner.

## Active Version Series

Use this block as the single release-governance owner for the current Stage 9 active version series.

Use this block as the single owner for the Stage 9 GA launch-gate child `the active public version series stays explicit as `1.x` across current source/build identity owners` under `Decide the actual version series and make docs/build outputs consistent`.

The canonical closure proof for that child is `make check-release-active-version-series`.

The active public version series is `1.x`, and the checked-in current release identity remains the prerelease `v1.0.0-beta.1`.

For the current release line, follow-up prerelease promotions stay inside the `1.0.0` family (`v1.0.0-beta.N`, `v1.0.0-rc.N`, then `v1.0.0`) unless the release-owner docs, code/build identity files, and gate evidence are all updated together.

Do not silently jump the active public version series to `2.x` or any other line in docs, binaries, release notes, branch naming, or artifact naming while this owner still declares `1.x`.

Public release-governance docs should either quote this active version-series decision directly or link back to this section as the canonical owner for the current Stage 9 release line.

Run `make check-release-active-version-series` after editing this section, `include/vj/version.hpp`, `VERSION`, or contributor-facing version-series wording so the current Stage 9 series stays explicit.

## Canonical Release-Stage Entry Criteria

Use this block as the single release-governance owner for when the current public line may enter each named Stage 9 release stage.

- `Alpha` entry criteria: a canonical release identity exists, the Stage 9 release-readiness owner is published, the launch-blocking queues are visible, and public wording still treats the line as implementation-validation prerelease rather than release-ready product.
- `Beta` entry criteria: the intended public surface and support tiers are documented, the active version series and release-train owners are explicit, and focused regression evidence exists for the currently supported line even though launch-blocking work still remains open.
- `RC` entry criteria: the remaining work is reduced to explicit launch-candidate closure tasks, candidate branch/tag procedure plus evidence-bundle requirements are documented, and no known blocker still depends on hidden workarounds, contradictory maturity wording, or unaudited release identity drift.
- `GA` entry criteria: the Stage 9 launch-blocking queues are closed, the required release evidence is archived and reviewable, and the supported contract is the same one named by the current release-owner docs, artifact policy, and approval checklist.

For the current Stage 9 line, public status must stay `Alpha / early Beta` until the entry criteria for a later stage are explicitly met and the release-owner docs plus evidence move together.

Public release-governance docs should either quote these entry criteria directly or link back to this section as the canonical owner for Stage 9 release-stage entry policy.

Run `make check-release-stage-entry-criteria` after editing this section or contributor-facing Stage 9 promotion-entry wording so Alpha/Beta/RC/GA entry policy stays tied to one owner.

## Canonical Release-Stage Exit Criteria

Use this block as the single release-governance owner for what must be true before the current public line may leave each named Stage 9 release stage.

- `Alpha` exit criteria: the intended public release train, active version series, and entry criteria owners are all explicit, the current public maturity wording is aligned across release-owner docs, and focused regression evidence exists for the line that is being described publicly.
- `Beta` exit criteria: the remaining launch-blocking work is reduced to explicit RC-candidate closure items, the supported surface/support-tier contract is documented without competing truth sources, and no known blocker still depends on undocumented compatibility promises or contradictory release wording.
- `RC` exit criteria: the candidate release bundle, validation commands, and promotion approvals are all documented through canonical owners, the remaining open work is limited to explicit GA signoff, and no unresolved blocker still requires a workaround or hidden operator knowledge.
- `GA` exit criteria: the reviewed release identity, published artifacts, and archived evidence all match the same supported contract, the launch-blocking queues are closed, and the public release-state wording is ready to move from prerelease truth to shipped GA truth in one synchronized update.

For the current Stage 9 line, public status must stay `Alpha / early Beta` until the exit criteria for the current stage and the entry criteria for the next stage are both explicitly satisfied by the same owner docs and evidence.

Public release-governance docs should either quote these exit criteria directly or link back to this section as the canonical owner for Stage 9 release-stage exit policy.

Run `make check-release-stage-exit-criteria` after editing this section or contributor-facing Stage 9 promotion-exit wording so Alpha/Beta/RC/GA exit policy stays tied to one owner.

## Canonical Current Alpha-Stage Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `Alpha` under `Decide the real release train and naming`.

The canonical closure proof for that child is `make check-release-alpha-stage`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-stage-entry-criteria`, and `make check-release-stage-exit-criteria` together so the current public line stays explicitly on the `Alpha / early Beta` prerelease track, the ordered `Alpha -> Beta -> RC -> GA` train stays fixed, and the release-stage policy for leaving `Alpha` remains explicit before later-stage promotion claims are allowed.

Run `make check-release-alpha-stage` after editing `docs/project/RELEASE.md`, `README.md`, `docs/guides/FAQ.md`, `docs/project/VERSIONING.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `Alpha` child stays executable.

Public docs may still point readers at the focused release-state, train-order, and stage-policy checks above, but this aggregate lane is the canonical closure proof for the launch-gate `Alpha` child itself.

## Canonical Current Beta-Stage Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `Beta` under `Decide the real release train and naming`.

The canonical closure proof for that child is `make check-release-beta-stage`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-beta-branch-policy` together so the current public line keeps one explicit `Alpha / early Beta` story, the ordered `Alpha -> Beta -> RC -> GA` train and active `1.x` series stay fixed, the minimum `Alpha -> Beta` and `Beta -> RC` promotion evidence remains explicit, and the first Beta candidate branch lane stays named before later promotion claims are allowed.

Run `make check-release-beta-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `Beta` child stays executable.

Public docs may still point readers at the focused release-state, train-order, version-series, promotion-evidence, and Beta-branch checks above, but this aggregate lane is the canonical closure proof for the launch-gate `Beta` child itself.

## Canonical Current RC-Stage Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `RC` under `Decide the real release train and naming`.

The canonical closure proof for that child is `make check-release-rc-stage`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-rc-branch-policy` together so the current public line keeps one explicit `Alpha / early Beta` story, the ordered `Alpha -> Beta -> RC -> GA` train and active `1.x` series stay fixed, the minimum `Beta -> RC` and `RC -> GA` promotion evidence remains explicit, and the RC candidate branch lane stays named before final GA promotion claims are allowed.

Run `make check-release-rc-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `RC` child stays executable.

Public docs may still point readers at the focused release-state, train-order, version-series, promotion-evidence, and RC-branch checks above, but this aggregate lane is the canonical closure proof for the launch-gate `RC` child itself.

## Canonical Current GA-Stage Proof

Use this section as the single owner for the Stage 9 GA launch-gate child `GA` under `Decide the real release train and naming`.

The canonical closure proof for that child is `make check-release-ga-stage`.

That aggregate lane must rerun `make check-release-current-state`, `make check-release-train-order`, `make check-release-active-version-series`, `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, `make check-release-stage-evidence-bundle`, and `make check-release-ga-branch-tag-policy` together so the current public line keeps one explicit `Alpha / early Beta` story, the ordered `Alpha -> Beta -> RC -> GA` train and active `1.x` series stay fixed, the minimum `RC -> GA` promotion evidence remains explicit, and the final GA candidate branch/tag lane stays named before any stable public GA claim is allowed.

Run `make check-release-ga-stage` after editing `docs/project/RELEASE.md`, `docs/project/VERSIONING.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, `README.md`, `docs/guides/FAQ.md`, `docs/stages/stage9-ga-launch-gate.md`, or contributor-facing Alpha/Beta/RC/GA wording so the launch-gate `GA` child stays executable.

Public docs may still point readers at the focused release-state, train-order, version-series, promotion-evidence, and GA-branch/tag checks above, but this aggregate lane is the canonical closure proof for the launch-gate `GA` child itself.

## Canonical Release-Stage Promotion Evidence Bundle

Use this block as the single release-governance owner for the minimum evidence bundle that must exist before the current public line may promote from one named Stage 9 release stage to the next.

- `Alpha -> Beta` promotion evidence bundle: the current release identity, release-train owner, active version-series owner, and entry/exit criteria owners are all already aligned; the supported public surface/support-tier summary is published; and at least one focused regression command for the currently supported line is named with its current result.
- `Beta -> RC` promotion evidence bundle: the candidate branch/tag procedure is documented; the candidate release identity is fixed; the supported-surface/support-tier contract is stable across the owner docs; and the remaining launch-blocking work is reduced to an explicit RC candidate checklist with named verification commands.
- `RC -> GA` promotion evidence bundle: the candidate bundle/install/smoke validation evidence is attached; `make release-validate` plus the declared docs/version/changelog consistency checks are recorded against the candidate identity; the launch-blocking queues are closed or explicitly signed off; and the approver-facing review checklist names the exact artifacts, notes, and archived evidence being approved.
- `GA -> post-GA hotfix` promotion evidence bundle: the triggering post-GA defect is identified; the hotfix scope, rebuilt release identity, and user-impact note are documented; the required focused regression plus artifact-consistency checks are attached; and the hotfix communication/tagging owner is named before another public release identity is published.

For the current Stage 9 line, public status must stay `Alpha / early Beta` until the evidence bundle for the next promotion step exists in the same owner lanes as the release-stage criteria and release identity.

Public release-governance docs should either quote this evidence-bundle policy directly or link back to this section as the canonical owner for Stage 9 promotion-evidence requirements.

Run `make check-release-stage-evidence-bundle` after editing this section or contributor-facing Stage 9 promotion-evidence wording so the minimum Alpha/Beta/RC/GA promotion bundle stays tied to one owner.

## Canonical Release-Stage Governance Proof

Use this section as the single owner for the Stage 9 product child `Define entry/exit criteria for Alpha, Beta, RC, and GA in one release-governance doc`.

The canonical closure proof for that child is `make check-release-stage-governance`.

That aggregate lane must rerun `make check-release-stage-entry-criteria`, `make check-release-stage-exit-criteria`, and `make check-release-stage-evidence-bundle` together so the current Stage 9 release-governance lane keeps the entry criteria, exit criteria, and minimum promotion evidence bundle for Alpha/Beta/RC/GA on one maintained owner.

Run `make check-release-stage-governance` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, or the Stage 9 queue docs so the release-stage-governance lane stays executable instead of depending on three disconnected focused checks.

## Canonical Candidate Evidence Bundle Archive

Use this block as the single release-governance owner for the exact Stage 9 candidate evidence bundle contents and the versioned archive path that must hold them before a candidate `<release-identity>` may be reviewed or tagged.

For every current candidate `<release-identity>`, keep one canonical candidate evidence archive at `docs/completed/stage9-release-candidate-evidence.md`; update that archive in place for the current candidate instead of scattering release-facing evidence across loop notes, chat summaries, unpublished local files, or ad-hoc shell history.

The candidate evidence archive must bind every archived entry to the same current `<release-identity>`, candidate stage, source branch/tag lane, candidate commit, and explicit release decision owner instead of mixing evidence copied from older prerelease identities.

The minimum candidate evidence bundle contents are:

- release identity and source-lane record: the current `<release-identity>`, the current candidate stage (`Beta`, `RC`, or `GA`), the exact candidate source branch/tag lane, the exact candidate commit being reviewed, and the explicit current release decision owner
- candidate test/build gate record: the current results for `zig build test`, `zig build test-w15-backend`, and `zig build test -Dasan=true -Dubsan=true`, plus any additional stage-specific focused verification commands the current candidate still depends on
- candidate compatibility and artifact-verification record: the current `make release-validate` result for that same candidate identity plus the compatibility-review/checklist notes that prove the supported surface still matches the public contract
- candidate archived artifacts, notes, and validation logs: the exact artifact filenames, checksum companion, release notes or migration-note references, and the archived validation logs or review notes the approver will inspect for that same candidate identity

If the current candidate `<release-identity>`, candidate branch, or candidate commit changes, refresh the archive in the same change; do not keep stale evidence from a prior prerelease string or earlier candidate tip under the current candidate heading.

Treat `Canonical Release-Stage Promotion Evidence Bundle`, `Canonical Candidate Branch And Tag Procedure End-To-End`, `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this archive lane; this section fixes the versioned candidate bundle shape and archive path, not the deeper policy details of those prerequisite lanes.

Run `make check-release-candidate-evidence-bundle` after editing this section, `docs/completed/stage9-release-candidate-evidence.md`, the approval-facing release checklist bullets, or contributor-facing candidate-evidence wording so the Stage 9 candidate evidence bundle contents stay explicit and versioned.

This same owner also closes the exact Stage 9 GA launch-gate child `current candidate evidence archive stays bound to the same candidate identity and commit`: the archive path, recorded release identity, recorded source lane, recorded candidate commit, and release decision owner must all stay explicit on one maintained candidate lane instead of drifting across separate notes or older prerelease snapshots.

## Canonical Candidate Evidence Archive Location Proof

Use this section as the single release-governance owner for the Stage 9 product child `choose the stable archive location for release evidence`.

The canonical closure proof for that child is `make check-release-candidate-evidence-archive-location`.

That aggregate lane must rerun `make check-release-candidate-evidence-bundle` and keep the same stable archive path `docs/completed/stage9-release-candidate-evidence.md` explicit in the owner docs so release-facing evidence stays on one versioned, checked-in candidate archive instead of drifting into loop notes, chat summaries, unpublished local files, ad-hoc shell history, or per-machine scratch paths.

Treat `Canonical Candidate Evidence Bundle Archive` as the downstream focused owner for the exact same-candidate bundle contents and archive template. This aggregate lane closes only the stable archive-location child itself; it does not replace the separate child that records which exact files/logs/artifacts must be archived there.

Run `make check-release-candidate-evidence-archive-location` after editing Stage 9 release-governance wording about the stable candidate evidence archive path, `docs/completed/stage9-release-candidate-evidence.md`, or contributor-facing claims about where release evidence must live for the current candidate.

## Canonical Candidate Evidence Archive Contents Proof

Use this section as the single release-governance owner for the Stage 9 product child `record which files/logs/artifacts must be archived there`.

The canonical closure proof for that child is `make check-release-candidate-evidence-archive-contents`.

For the current candidate `<release-identity>`, the stable archive path `docs/completed/stage9-release-candidate-evidence.md` must record one exact archived file/log/artifact set instead of leaving approvers to infer it from shell history or scattered local outputs.

That exact archived set must stay explicit as: the candidate identity record (`<release-identity>`, `<candidate-stage>`, `<candidate-branch-or-source-lane>`, `<git-commit>`); the required gate command record (`zig build test`, `zig build test-w15-backend`, `zig build test -Dasan=true -Dubsan=true`, `make release-validate`, and any current candidate-specific commands); the exact artifact/checksum references; the exact release-notes or migration-note references; and the exact validation-log or approver-review-note references for that same candidate identity.

Treat `Canonical Candidate Evidence Bundle Archive` as the downstream owner for the same archive template and `Canonical Final Public Tag Evidence Attachment` as the downstream owner for the final tag handoff. This aggregate lane closes only the exact archive-contents child itself; it does not replace the later GA review-step or tag-attachment children.

Run `make check-release-candidate-evidence-archive-contents` after editing this section, `docs/completed/stage9-release-candidate-evidence.md`, or contributor-facing wording about which exact files/logs/artifacts the current candidate archive must contain.

## Canonical Beta Candidate Branch Procedure

Use this block as the single release-governance owner for how a Stage 9 Beta candidate branch is created and named.

When the current public line is preparing a Beta candidate, create exactly one candidate branch from the current integration branch used by `Release Procedure -> Step 1: Create Release Branch` before any Beta tag or release draft is prepared.

For the current workflow, that integration branch is `develop`, so the Beta candidate branch must be created from the current `develop` tip after the candidate release identity and the prerequisite promotion evidence owners are already aligned.

The Beta candidate branch name must be exactly `release/<release-identity>`, and for a Beta candidate `<release-identity>` must already be a Beta prerelease string of the form `v<major>.<minor>.<patch>-beta.<N>`.

Do not create a Beta candidate branch from `main`, from a detached candidate commit, or under an alternate prefix such as `beta/`, `candidate/`, `rc/`, or `release-beta/`; the first candidate-branch lane stays `release/<release-identity>` so later tag/archive/checklist owners reuse the same identity string.

Treat `Canonical Release Identity Consistency`, `Canonical Version Sync Flow`, and `Canonical Release-Stage Promotion Evidence Bundle` as downstream prerequisite owners for this branch-creation lane; this section fixes the Beta candidate branch source and naming rule, not the full candidate validation bundle.

Run `make check-release-beta-branch-policy` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, or contributor-facing Beta candidate branch wording so the Stage 9 Beta branch procedure stays explicit.

## Canonical RC Candidate Branch Procedure

Use this block as the single release-governance owner for how a Stage 9 RC candidate branch is created and named.

When the current public line is preparing an RC candidate, create exactly one candidate branch from the current validated Beta candidate branch before any RC tag, candidate bundle archive, or approver review record is prepared.

For the current workflow, that source branch is the validated Beta branch `release/<previous-beta-release-identity>`, so the RC candidate branch must be created from the current tip of that Beta candidate branch only after the RC release identity and the prerequisite Beta -> RC promotion evidence owners are already aligned.

The RC candidate branch name must be exactly `release/<release-identity>`, and for an RC candidate `<release-identity>` must already be an RC prerelease string of the form `v<major>.<minor>.<patch>-rc.<N>`.

Do not create an RC candidate branch from `develop`, from `main`, from a detached candidate commit, or under an alternate prefix such as `beta/`, `candidate/`, `rc/`, or `release-rc/`; the RC lane must inherit the already-validated Beta candidate branch tip and continue using the same `release/<release-identity>` branch namespace so later tag/archive/approval owners reuse one canonical identity string.

Treat `Canonical Release Identity Consistency`, `Canonical Release-Stage Promotion Evidence Bundle`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this branch-creation lane; this section fixes the RC candidate branch source and naming rule, not the full RC validation bundle.

Run `make check-release-rc-branch-policy` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, or contributor-facing RC candidate branch wording so the Stage 9 RC branch procedure stays explicit.

## Canonical GA Candidate Branch And Tag Procedure

Use this block as the single release-governance owner for how a Stage 9 GA candidate inherits its final branch and tag identity.

When the current public line is preparing a GA candidate, do not cut a new GA-only branch; keep exactly one candidate lane by promoting the current validated RC candidate branch into the final GA candidate source before any public GA tag or GitHub release is created.

For the current workflow, that source branch is the validated RC branch `release/<previous-rc-release-identity>`, so the GA candidate must be approved from the current tip of that RC candidate branch only after the RC -> GA promotion evidence owners and approver-facing review bundle are already aligned.

The final GA tag name must be exactly `<release-identity>`, and for a GA candidate `<release-identity>` must already be a stable release string of the form `v<major>.<minor>.<patch>` with no `-alpha.*`, `-beta.*`, or `-rc.*` suffix.

Do not create a `ga/<release-identity>` branch, do not rename the validated RC branch to a second GA branch, and do not create the final GA tag from `develop`, from an older Beta branch, from a detached candidate commit, or under an alternate tag prefix such as `ga/`, `release-ga/`, or `candidate/`; the GA lane reuses the validated RC branch tip and promotes only the final stable tag identity.

Treat `Canonical Release Identity Consistency`, `Canonical Release-Stage Promotion Evidence Bundle`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this GA promotion lane; this section fixes the final GA candidate branch/tag source and naming rule, not the full public-release validation bundle.

Run `make check-release-ga-branch-tag-policy` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing GA candidate branch/tag wording so the Stage 9 GA promotion procedure stays explicit.

## Canonical Candidate Branch And Tag Procedure End-To-End

Use this block as the single release-governance owner for how a Stage 9 candidate moves from branch selection through the final tag lane without switching to an unowned source branch or detached commit mid-procedure.

- Beta candidate: create `release/<release-identity>` from `develop` as defined by `Canonical Beta Candidate Branch Procedure`, keep the remaining candidate-prep steps on that same branch, and create the prerelease tag/release draft only from that same candidate lane.
- RC candidate: create `release/<release-identity>` from the current validated Beta candidate branch as defined by `Canonical RC Candidate Branch Procedure`, rerun the remaining candidate-prep steps on that same RC branch, and create the RC prerelease tag/release draft only from that same lane.
- GA candidate: keep the current validated RC candidate branch as the only final candidate source lane as defined by `Canonical GA Candidate Branch And Tag Procedure`, rerun the final candidate-prep and approval steps on that same RC branch tip, and create the final stable `<release-identity>` tag only from that exact validated tip.

Treat `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, `Canonical Beta Candidate Branch Procedure`, `Canonical RC Candidate Branch Procedure`, and `Canonical GA Candidate Branch And Tag Procedure` as downstream consumers of this owner: the stage-specific branch source rule and the final tag source rule must stay aligned as one end-to-end candidate lane.

Run `make check-release-candidate-branch-tag-procedure` after editing this section, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing Stage 9 candidate branch/tag wording so the end-to-end lane stays explicit.

## Canonical Candidate Branch/Tag Identity Proof

Use this section as the single release-governance owner for the Stage 9 product child `verify candidate tag/branch naming matches the intended release identity`.

The canonical closure proof for that child is `make check-release-candidate-branch-tag-identity`.

That aggregate lane must rerun `make check-release-beta-branch-policy`, `make check-release-rc-branch-policy`, `make check-release-ga-branch-tag-policy`, and `make check-release-candidate-branch-tag-procedure` together so every stage-owned candidate branch name and final tag lane keeps reusing the same intended `<release-identity>` contract instead of drifting into alternate prefixes, mismatched prerelease forms, or a detached final tag source.

Treat `Canonical Beta Candidate Branch Procedure`, `Canonical RC Candidate Branch Procedure`, `Canonical GA Candidate Branch And Tag Procedure`, and `Canonical Candidate Branch And Tag Procedure End-To-End` as downstream focused owners for the stage-specific source and naming rules. This aggregate lane closes only the branch/tag identity child itself; it does not replace the separate changelog/version/notes identity lane.

Run `make check-release-candidate-branch-tag-identity` after editing `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, Stage 9 release-governance wording about candidate branch/tag names, or contributor-facing claims about which branch/tag names are valid for the current release identity.

## Canonical Candidate Changelog/Version/Release-Notes Identity Proof

Use this section as the single release-governance owner for the Stage 9 product child `verify changelog/version strings/release notes all match that same identity`.

The canonical closure proof for that child is `make check-release-candidate-changelog-version-notes-identity`.

That aggregate lane must rerun `make check-release-version-consistency` and `make check-release-changelog-notes-maturity` together so the current compiled/built version strings, the checked-in `CHANGELOG.md` current release entry, and the checked-in `VERSION-NOTES.md` pair all keep reusing the same current `<release-identity>` instead of drifting into separate candidate lines or ad-hoc release-notes text.

Treat `Canonical Version Consistency Checks` and `Current Release Notes Truth Surface` as downstream focused owners for the compiled/mirrored version lane and the checked-in release-notes lane. This aggregate lane closes only the changelog/version/release-notes identity child itself; it does not replace the separate candidate branch/tag identity lane.

Run `make check-release-candidate-changelog-version-notes-identity` after editing `include/vj/version.hpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, release-procedure wording, or contributor-facing claims about how the current candidate release identity is reflected across changelog/version/release-notes surfaces.

## Canonical Candidate Release Identity Proof

Use this section as the single release-governance owner for the Stage 9 product parent `Verify tag name, changelog entry, version strings, and release notes all point to the same release identity`.

The canonical closure proof for that parent is `make check-release-candidate-release-identity`.

That aggregate lane must rerun `make check-release-candidate-branch-tag-identity`, `make check-release-candidate-changelog-version-notes-identity`, and `make check-release-line-identity` together so candidate branch/tag naming, checked-in changelog/version/release-notes surfaces, built binary identity, and published artifact naming all keep reusing the same current `<release-identity>` instead of drifting into separate candidate stories.

Treat `Canonical Candidate Branch/Tag Identity Proof`, `Canonical Candidate Changelog/Version/Release-Notes Identity Proof`, and `Canonical Release-Line Identity Proof` as downstream focused owners for the child lanes. This aggregate lane closes only the exact Stage 9 product parent about candidate release identity alignment.

Run `make check-release-candidate-release-identity` after editing `include/vj/version.hpp`, `src/main.cpp`, `src/repl/repl.cpp`, `src/tools/vjc.cpp`, `src/tools/vjbuild.cpp`, `src/tools/vjfmt.cpp`, `src/package/vjpm.cpp`, `src/docgen/docgen_main.cpp`, `CHANGELOG.md`, `VERSION`, `VERSION-NOTES.md`, `Release Procedure -> Step 1: Create Release Branch`, `Release Procedure -> Step 6: Create Tag`, Stage 9 release-governance wording about candidate release identity, or contributor-facing claims about how the current release identity is reflected across branches, tags, binaries, changelog, and release notes.

## Canonical Allowed Prerelease Breakage

Use this block as the single release-governance owner for what may still break within the current Stage 9 prerelease stages before GA.

- `Alpha` allowed breakage: language syntax, stdlib, CLI behavior, package-manager flows, install steps, and framework APIs may still change while the line is in implementation-validation mode, but every such change must move the owner docs, examples, and release notes together instead of leaving an old public promise behind.
- `Beta` allowed breakage: explicitly Beta, experimental, internal, or unsupported surfaces may still change, be renamed, or be demoted, but the active release identity, canonical owner docs, declared focused-regression commands, and any surface already presented as supported must not silently break without an explicit migration note or same-change demotion.
- `RC` allowed breakage: only candidate-closing fixes for release-blocking defects may still change behavior, and each such change must carry an approver-visible note, refreshed candidate evidence, and the synchronized owner-doc update that explains exactly what moved before the line can promote again.

GA is outside this prerelease-breakage allowance: once the line is promoted to GA, compatibility is governed by the per-surface promises, release approval policy, and hotfix policy instead of by implicit stage-level breakage tolerance.

For the current Stage 9 line, public status must stay `Alpha / early Beta` until any still-allowed prerelease breakage is explicitly confined to the stage named here and does not leak into supported-GA wording.

Public release-governance docs should either quote this prerelease-breakage policy directly or link back to this section as the canonical owner for Alpha/Beta/RC breakage tolerance.

Run `make check-release-stage-allowed-breakage` after editing this section or contributor-facing Stage 9 prerelease-breakage wording so the allowed Alpha/Beta/RC breakage boundary stays tied to one owner.

## Canonical Pre-GA Stability Surfaces

Use this block as the single release-governance owner for which surfaces must already remain stable before the current public line may claim GA readiness.

- GA-labeled language and stdlib contract surfaces must already be stable before GA: any syntax, semantics, stdlib API, or C API that the owner docs present as `GA` must keep its names, defaults, and compatibility promises stable across the candidate line unless the same change also carries an explicit migration note or demotion.
- GA-labeled tooling and artifact contract surfaces must already be stable before GA: the shipped `vj[.exe]` release identity, archive/layout/install contract, upgrade/uninstall guidance, `VERSION` / `CHANGELOG.md` / `VERSION-NOTES.md` truth surfaces, and any package metadata or lockfile behavior already presented as release-grade must not keep changing under the same nominal candidate line.
- GA-labeled framework and support surfaces must already be stable before GA: any Express, CLI, package-manager, or release-validation surface already presented as supported must keep the same owning docs, focused regression or validation commands, and support-tier meaning long enough that release approval can cite them without caveats, hidden rewrites, or prerelease-only escape hatches.

For the current Stage 9 line, any surface that still expects prerelease churn must stay explicitly `Alpha`, `Beta`, `experimental`, `internal`, or unsupported in the owner docs instead of being implied as already stable enough for GA.

Public release-governance docs should either quote this pre-GA stability policy directly or link back to this section as the canonical owner for which surfaces must already remain stable before GA.

Run `make check-release-stage-stable-surfaces` after editing this section or contributor-facing pre-GA stability wording so the must-already-be-stable surface boundary stays tied to one owner.

## Canonical Prerelease Stability Boundary Proof

Use this section as the single owner for the Stage 9 product child `Define what can still break within prerelease series and what must remain stable`.

The canonical closure proof for that child is `make check-release-stage-prerelease-stability`.

That aggregate lane must rerun `make check-release-stage-allowed-breakage` and
`make check-release-stage-stable-surfaces` together so the current Stage 9 release-governance lane
keeps prerelease-only breakage tolerance and the pre-GA stability boundary on one maintained owner
instead of leaving the parent checkbox open after its focused child lanes already landed.

Treat `Canonical Allowed Prerelease Breakage` and `Canonical Pre-GA Stability Surfaces` as
downstream focused owners for the child lanes. This aggregate lane closes only the exact Stage 9
product parent about what may still change within prerelease series versus what must already stay
stable before GA.

Run `make check-release-stage-prerelease-stability` after editing `docs/project/RELEASE.md`,
`docs/CONTRIBUTING.md`, the Stage 9 queue docs, or contributor-facing prerelease-stability wording
so this aggregate boundary stays executable instead of depending on two disconnected focused checks.

## Canonical Release-Stage Explicitness Proof

Use this section as the single owner for the Stage 9 product child `the Stage 9 queue keeps release-train order, stage-governance criteria, and prerelease stability boundaries on one explicit closure lane`.

The canonical closure proof for that child is `make check-release-stage-explicitness`.

That aggregate lane must rerun `make check-release-train-order`, `make check-release-stage-governance`, and `make check-release-stage-prerelease-stability` together so the current Stage 9 queue keeps the ordered `Alpha -> Beta -> RC -> GA` train, the Alpha/Beta/RC/GA entry-exit-promotion governance lane, and the prerelease breakage-versus-stability boundary on one maintained explicitness proof instead of leaving the acceptance lane implied across separate owner sections.

Treat `Canonical Release-Train Order`, `Canonical Release-Stage Governance Proof`, and `Canonical Prerelease Stability Boundary Proof` as downstream focused owners for this closure lane.

Run `make check-release-stage-explicitness` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, or the Stage 9 queue wording for release-stage explicitness so this acceptance lane stays executable instead of depending on three disconnected governance proofs.

## Current Release Notes Truth Surface

Use this section as the single owner for the Stage 9 product child `current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity`.

Use this section as the single owner for the Stage 9 GA child `current release entry and `VERSION-NOTES.md` stay reusable as the checked-in release-notes pair for the same prerelease identity`.

For the current Stage 9 line, release notes means the checked-in root `CHANGELOG.md` plus `VERSION-NOTES.md`.

Both release-note surfaces must state the same current release identity `v1.0.0-beta.1` and keep the line on prerelease / not public GA wording until the Stage 9 launch-blocking work is closed.

Do not substitute an ad-hoc `RELEASE_NOTES.md`, a stable-only tag example, or detached GitHub-release prose as the public release-notes source for the current Stage 9 prerelease line.

Run `make check-release-changelog-notes-maturity` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, or the release-procedure examples below so changelog and release-notes maturity/version wording stays aligned to this owner section.

## Changelog Unreleased Boundary

Use this section as the single owner for the Stage 9 product child `active Unreleased lane stays separate from archival backfill and secondary changelog mirrors`.

Use this section as the single owner for the Stage 9 GA child `active Unreleased lane stays separate from archival backfill and secondary changelog mirrors`.

At Stage 9, `CHANGELOG.md` must keep `Unreleased` as one coherent active line for the next post-`v1.0.0-beta.1` release work only.

The repository-root `CHANGELOG.md` is the only current changelog owner for that active line; `docs/project/CHANGELOG.md` is archive/reference only and must not carry its own live `Unreleased` lane.

Do not use `Unreleased` as a dumping ground for recovered older milestones, historical backfill, or retrospective imports that predate the current unreleased line.

Recovered older changelog material must live under a clearly historical backfill heading in `CHANGELOG.md`, separate from the active `Unreleased` section, so readers can tell which notes still belong to the current release lane.

If there is no coherent checked-in post-`v1.0.0-beta.1` release line yet, keep `Unreleased` explicitly empty except for that scope note; once that line is assembled, record only its release-facing changes there instead of mixing in unrelated historical entries.

Run `make check-release-changelog-unreleased` after editing `CHANGELOG.md` or this owner section so the active unreleased lane stays separate from archived backfill notes.

## Canonical Changelog Credibility Proof

Use this section as the single owner for the Stage 9 product checkbox `changelog structure is credible for public release consumption`.

The canonical closure proof for that checkbox is `make check-release-changelog-structure-credible`.

That aggregate lane must rerun `make check-release-changelog-notes-maturity` and `make check-release-changelog-unreleased` together so the current checked-in release-notes pair and the active `Unreleased` boundary stay credible on one maintained Stage 9 changelog lane.

Run `make check-release-changelog-structure-credible` after editing `CHANGELOG.md`, `VERSION-NOTES.md`, `docs/project/CHANGELOG.md`, `docs/project/RELEASE.md`, or the Stage 9 queue wording for changelog credibility so this parent closure lane stays executable.

The focused child proofs above remain the owning lanes for release-notes identity and `Unreleased` hygiene, but this aggregate lane is the canonical closure proof for the product-queue changelog-credibility checkbox itself.

## Canonical Release-Prep Changelog Readiness

Use this block as the single release-governance owner for changelog readiness on the Stage 9 release-prep checklist.

Before a candidate build, tag, or GitHub release draft is treated as ready, the repository-root `CHANGELOG.md` must already be ready for the current `<release-identity>`: keep the exact current release heading, keep the active `Unreleased` lane coherent, and make the current release notes body ready to reuse in the release draft without ad-hoc rewrite.

The release-prep checklist must treat changelog readiness as an explicit gate, not as an implied follow-up after binaries are already built or tags are already pushed.

The focused proof for this checklist child is `make check-release-changelog-notes-maturity` plus `make check-release-changelog-unreleased`; both must stay green before this changelog-prep lane counts as ready.

Treat `Release Procedure -> Step 3: Update Changelog` and the GitHub release draft step below as downstream consumers of this owner, not as alternate definitions of when changelog prep is complete.

Run `make check-release-prep-changelog-readiness` after editing this section, `CHANGELOG.md`, `VERSION-NOTES.md`, the release-prep checklist bullets, or contributor-facing release-prep wording so changelog readiness stays an explicit Stage 9 gate.

## Canonical Release-Prep Migration Notes Readiness

Use this block as the single release-governance owner for migration-notes readiness on the Stage 9 release-prep checklist.

Before a candidate build, tag, or GitHub release draft is treated as ready, the repository-root `VERSION-NOTES.md` must already be ready for the current `<release-identity>`: keep the exact current release heading, keep the supported-target and explicit-exclusion summary current, and make the migration/upgrade notes body ready to hand to an upgrader without ad-hoc rewrite.

The release-prep checklist must treat migration-notes readiness as an explicit gate, not as a post-tag follow-up or a detail hidden inside a later support reply.

The focused proof for this checklist child is `make check-release-changelog-notes-maturity` plus `make check-release-upgrade-observation`; both must stay green before this migration-notes-prep lane counts as ready.

Treat `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Rollback And Downgrade Support Decision`, and the GitHub release draft step below as downstream consumers of this owner, not as alternate definitions of when migration-notes prep is complete.

Run `make check-release-prep-migration-notes-readiness` after editing this section, `VERSION-NOTES.md`, the release-prep checklist bullets, or contributor-facing release-prep wording so migration-notes readiness stays an explicit Stage 9 gate.

## Stage 9 Candidate Release Build Matrix

Use this section as the single release-governance owner for the Stage 9 candidate child `rerun declared release build matrix on the candidate`.

Before a candidate build, tag, or GitHub release draft is treated as ready, rerun the current validation-host candidate release build matrix against that exact candidate commit and keep the recorded output attached to the same candidate identity instead of inferring release-matrix proof from `release-all`, unrelated cross-target failures, or earlier host runs.

On the current `Darwin arm64` validation host, the declared candidate release build matrix is exactly:

1. `make check-release-candidate-build-matrix`
2. `zig build candidate-release-matrix`
3. Inside that owner lane, `release-macos-aarch64` is the only current Darwin arm64 candidate target; `release-macos-x86_64` is deferred to the later physical Intel/manual-runner acceptance lane and is not part of the current candidate matrix.
4. `release-linux-x86_64`, `release-linux-aarch64`, and `release-windows-x86_64` stay outside this current-host candidate matrix because `Current Validation-Host Support Tier Classification` marks them `unsupported` on `Darwin arm64` until matching host or external toolchain evidence exists.

Do not silently widen this owner back to `release-all`; that aggregate wrapper remains the full shipped target inventory, while this candidate child only reruns the current validation-host candidate matrix for the active maintainer machine.

The focused proof for this checklist child is `make check-release-candidate-build-matrix`; keep that checker aligned to this owner block, the contributor guidance, the pre-tag command sequence, the release procedure build step, and the `build.zig` `candidate-release-matrix` step whenever the current validation-host candidate matrix changes.

Treat `Release Verification Ownership`, `Current Validation-Host Support Tier Classification`, `Canonical Release Validation Entry Point`, and `Release Host Prerequisites` as downstream consumers of this owner. This section fixes which release-wrapper commands count as the current candidate build-matrix rerun on this host; it does not replace the separate native-host `make release-validate` smoke/runtime lane or the broader public GA target inventory.

Run `make check-release-candidate-build-matrix` after editing this section, the release-procedure build-matrix command block, contributor-facing candidate-matrix wording, or the `build.zig` candidate release-wrapper graph.

## Stage 9 Candidate Matrix Binary Presence

Use this section as the single release-governance owner for the Stage 9 product child `verify required binaries are present for the declared release matrix`.

Before a candidate build, tag, or GitHub release draft is treated as ready, rerun the current validation-host candidate release build matrix against that exact candidate commit and verify that every target inside that declared matrix leaves the shipped `vj` binary at the exact path promised by `Release Target Inventory`.

Do not treat wrapper success, unrelated `$VJ_ARTIFACT_ROOT/bin/` output, or auxiliary-tool builds as substitute proof for this child; the required candidate-matrix binary paths themselves must exist on the same candidate commit.

On the current `Darwin arm64` validation host, this child requires exactly:

1. `make check-release-candidate-matrix-binaries`
2. `zig-out/macos-aarch64/bin/vj` exists as the native-host shipped binary for `release-macos-aarch64`.
3. `release-macos-x86_64` is not required for this current candidate child because macOS x86_64 is deferred to the later physical Intel/manual-runner acceptance lane.
4. `zig-out/linux-x86_64/bin/vj`, `zig-out/linux-aarch64/bin/vj`, and `zig-out/windows-x86_64/bin/vj.exe` are not required for this current-host candidate child because those targets stay outside the declared current validation-host candidate matrix.

The focused proof for this checklist child is `make check-release-candidate-matrix-binaries`; keep that checker aligned to this owner block, the contributor guidance, `Release Target Inventory`, `Stage 9 Candidate Release Build Matrix`, and the actual `zig-out/<target>/vj[.exe]` outputs whenever the declared candidate matrix changes.

Treat `Release Target Inventory`, `Stage 9 Candidate Release Build Matrix`, `Release Artifact Naming And Layout`, and `Current Validation-Host Support Tier Classification` as downstream consumers of this owner. This section fixes which shipped binary paths must exist for the current candidate matrix; it does not replace the broader target inventory, the native-host `make release-validate` smoke lane, or later bundle/docs/checksum closure items.

Run `make check-release-candidate-matrix-binaries` after editing this section, `build.zig` candidate release-wrapper behavior, contributor-facing candidate-matrix wording, or the declared shipped binary paths for the current validation host.

## Stage 9 Candidate Bundle Docs And Release Notes Presence

Use this section as the single release-governance owner for the Stage 9 product child `verify docs/changelog/version notes are bundled or linked as declared`.

Before a candidate build, tag, or GitHub release draft is treated as ready, the current candidate bundle proof must show the declared bundle-root documentation payload itself on the same candidate commit: the bundled `docs/` subtree plus the root `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` files that `Release Artifact Layout` already declares as part of every published `<release-identity>/` bundle.

Do not treat repo-relative browsing, a single copied setup guide, GitHub release-draft notes, or checked-in files that never enter the staged bundle as substitute proof for this child. The candidate staging lane itself must carry the exact docs/changelog/version/version-notes payload that the published bundle contract promises.

On the current validation host, this child requires exactly:

1. `make check-release-candidate-bundle-docs`
2. `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md` exist as the checked-in bundle payload inputs on the same candidate commit.
3. `scripts/build/tooling/release_validate.sh` stages those exact paths into the temporary `<release-identity>/` bundle root before smoke validation runs.
4. The packaging example under `Release Artifact Layout` stages those same paths into `release/${release_id}/` so the documented published-asset flow matches the native-host validation lane.

The focused proof for this checklist child is `make check-release-candidate-bundle-docs`; keep that checker aligned to this owner block, the contributor guidance, `Release Artifact Layout`, `Current Release Notes Truth Surface`, `Canonical Release Validation Entry Point`, and the actual staging lines in `scripts/build/tooling/release_validate.sh` whenever the bundle payload contract changes.

Treat `Release Artifact Layout`, `Current Release Notes Truth Surface`, `Canonical Release Validation Entry Point`, and `Checksums` as downstream consumers of this owner. This section fixes the candidate proof that the declared docs/changelog/version/version-notes payload is actually staged with the bundle; it does not replace the separate binary-presence child, the broader native-host smoke lane, or the checksum-manifest closure item.

Run `make check-release-candidate-bundle-docs` after editing this section, the release packaging examples, `scripts/build/tooling/release_validate.sh`, contributor-facing wording about candidate bundle payload contents, or the declared docs/changelog/version/version-notes bundle contract for the current release line.

## Stage 9 Candidate Checksum And Release-Asset Manifest Alignment

Use this section as the single release-governance owner for the Stage 9 product child `verify checksums and artifact manifest match the shipped files exactly`.

Before a candidate build, tag, or GitHub release draft is treated as ready, the current candidate proof must show that the published checksum companion and the uploaded release-asset manifest still point at the same exact staged archive set on the same candidate commit.

Do not treat a standalone checksum-policy block, guessed upload lists, per-target bundle roots, or local unpacked-bundle spot checks as substitute proof for this child. The same candidate lane must keep the checksum companion and the published asset manifest aligned to the exact shipped archives and nothing else.

On the current release line, this child requires exactly:

1. `make check-release-candidate-checksum-manifest`
2. `release/SHA256SUMS` remains the single checksum companion uploaded with the candidate release assets.
3. The GitHub release upload manifest under `gh release create <release-identity>` lists exactly `release/SHA256SUMS` plus the five canonical `release/vj-<release-identity>-<target>.<ext>` archives and nothing else.
4. The packaging example under `Release Procedure -> Step 7: Publish Release` still creates those same five `release/vj-<release-identity>-<target>.<ext>` archives, so the staged archive set named by `Checksums` and the uploaded-asset manifest stays identical on the same candidate commit.

The focused proof for this checklist child is `make check-release-candidate-checksum-manifest`; keep that checker aligned to this owner block, the contributor guidance, `Checksums`, `Release Archive And Bundle Naming`, the GitHub release upload example, and the packaging example whenever the published candidate asset set changes.

Treat `Checksums`, `Release Archive And Bundle Naming`, `Release Artifact Layout`, and `Release Procedure -> Step 7: Publish Release` as downstream consumers of this owner. This section fixes the candidate proof that the checksum companion and published asset manifest still match the exact shipped archive set; it does not replace the broader archive-naming owner, the checksum-policy owner, or the native-host unpack-and-run smoke lane.

Run `make check-release-candidate-checksum-manifest` after editing this section, checksum upload examples, release packaging examples, contributor-facing wording about candidate release-asset manifests, or the published archive set for the current release line.

## Canonical Candidate Test/Build Gate Rerun

Use this block as the single release-governance owner for which currently declared test/build gates must be rerun against the same candidate commit before Stage 9 tagging or release approval can treat that candidate as ready.

Before a candidate build, tag, or GitHub release draft is treated as ready, rerun the currently declared candidate test/build gate commands against that exact candidate commit and keep the recorded output attached to the same candidate identity instead of relying on earlier baseline snapshots, ad-hoc shell history, or a different prerelease branch tip.

The current declared candidate test/build rerun bundle is:

- core repository test gate: `zig build test`
- no-retry backend release-gate regression lane: `zig build test-w15-backend`
- sanitizer gate on the supported source tree: `zig build test -Dasan=true -Dubsan=true`

Do not silently fold package-manager smoke or the declared release build matrix into this child until those separate candidate-release checklist items define their own exact rerun commands; those downstream lanes remain open work, not implied proof hidden inside this bundle.

The focused proof for this checklist child is `make check-release-candidate-test-build-gates`; keep that checker aligned to this owner block, the contributor guidance, and the release-procedure command block whenever the declared candidate test/build rerun bundle changes.

Treat `docs/stages/stage9-ga-launch-gate.md` current baselines, `Workstream 1: Release-Gate Stability`, and the deeper candidate-release checklist items below as downstream consumers of this owner; this section fixes which already-declared candidate test/build commands must be rerun together, not the separate closure rules for package-manager smoke or release-matrix evidence.

Run `make check-release-candidate-test-build-gates` after editing this section, the release-procedure candidate test/build command block, the Stage 9 candidate checklist bullets, or contributor-facing wording about which candidate test/build gates must be rerun together.

## Canonical Release-Prep Compatibility Review And Artifact Verification

Use this block as the single release-governance owner for compatibility review and artifact verification on the Stage 9 release-prep checklist.

Before a candidate build, tag, or GitHub release draft is treated as ready, maintainers must complete a compatibility review against the current `<release-identity>` and the same candidate artifact must already have a recorded native-host artifact verification run. Compatibility review means the candidate still matches the current Stage 9 supported-surface and pre-GA stability promises instead of slipping in undocumented breakage, hidden tier changes, or release-surface rewrites. Artifact verification means the staged shipped bundle for that same candidate identity has already been rebuilt and smoke-checked through the canonical native-host release-validation lane instead of being trusted from an unchecked raw build output.

The release-prep checklist must treat compatibility review and artifact verification as one explicit gate, not as an approver-side guess after tagging starts or as a post-publish cleanup note.

The focused proof for this checklist child is `make check-release-stage-stable-surfaces` plus `make check-release-validation-sequence`; both must stay green before this compatibility/artifact-prep lane counts as ready, and the checklist itself must require a recorded `make release-validate` run against the current candidate identity before tagging proceeds.

Treat `Canonical Pre-GA Stability Surfaces`, `Canonical Release Validation Entry Point`, and the approval-facing release checklist below as downstream consumers of this owner, not as alternate definitions of when compatibility review or artifact verification is complete.

Run `make check-release-prep-compatibility-artifact-readiness` after editing this section, the release-prep checklist bullets, contributor-facing release-prep wording, compatibility promises, or the native-host release-validation owner so this Stage 9 gate stays explicit.

## Canonical Per-Surface Compatibility Promise Synchronization

Use this section as the single owner for the Stage 9 product child `the Stage 9 queue keeps per-surface compatibility promises synchronized with prerelease stability, release-prep compatibility review, and contributor guidance`.

The canonical closure proof for that child is `make check-release-surface-compatibility-promises`.

That aggregate lane must rerun `make check-release-stage-prerelease-stability` and `make check-release-prep-compatibility-artifact-readiness` together so the current per-surface compatibility promises stay aligned with the prerelease breakage-versus-stability boundary, the release-prep compatibility/artifact gate, and the contributor guidance that routes those edits back through one maintained owner instead of leaving this acceptance lane implied across separate policy sections.

Treat `Compatibility Promises`, `Canonical Prerelease Stability Boundary Proof`, and `Canonical Release-Prep Compatibility Review And Artifact Verification` as downstream focused owners for this closure lane.

Run `make check-release-surface-compatibility-promises` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, the Stage 9 queue wording, the compatibility promises table/rules, prerelease-stability wording, or release-prep compatibility-review wording so this acceptance lane stays executable instead of depending on disconnected owner sections.

## Canonical Pre-Tag Command Sequence

Use this block as the single release-governance owner for the exact command sequence maintainers must be able to run from the docs before creating or pushing a Stage 9 candidate tag.

Before `Release Procedure -> Step 6: Create Tag` is treated as ready, the current candidate lane must already expose one doc-owned pre-tag command sequence that a maintainer can run in order without reconstructing hidden prerequisites from chat, loop notes, or tribal memory.

Run the current pre-tag command sequence in this exact order:

```bash
make check-release-version-consistency
make check-release-prep-changelog-readiness
make check-release-prep-migration-notes-readiness
make check-release-candidate-test-build-gates
zig build test
zig build test-w15-backend
zig build test -Dasan=true -Dubsan=true
make check-release-vjpm-candidate-smoke
make check-release-candidate-build-matrix
zig build candidate-release-matrix
make check-release-prep-compatibility-artifact-readiness
make release-validate
make check-release-tag-approval
```

Treat `Canonical Version Consistency Checks`, `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Candidate Test/Build Gate Rerun`, `Stage 9 Minimum Candidate VJPM Smoke Path`, `Stage 9 Candidate Release Build Matrix`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, `Canonical Release Validation Entry Point`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this sequence. This section owns the runnable pre-tag command order itself, not the deeper closure rules of those child gates.

Treat `Release Procedure -> Step 3: Update Changelog`, `Release Procedure -> Step 5: Test Release Build`, and `Release Procedure -> Step 6: Create Tag` as downstream consumers of this owner so the procedure examples keep one exact pre-tag command lane instead of scattering the order across multiple prose blocks.

Run `make check-release-pre-tag-commands` after editing this section, the release-procedure pre-tag command block, or contributor-facing wording about which commands must be run before a Stage 9 candidate tag is created or pushed.

## Canonical Candidate Declared Gates Proof

Use this block as the single release-governance owner for when the Stage 9 product child `candidate commit has passed all declared gates` is actually closed.

For Stage 9, this child is closed only when the same candidate commit keeps every currently declared candidate gate green on one maintained proof lane instead of leaving that claim implied across separate policy sections, older loop notes, or partial reruns from different candidate tips.

The current declared candidate gate bundle is exactly:

1. `make check-release-candidate-test-build-gates`
2. `make check-release-vjpm-candidate-smoke`
3. `make check-release-candidate-build-matrix`
4. `zig build candidate-release-matrix`
5. `make check-release-prep-compatibility-artifact-readiness`
6. `make release-validate`

Treat `Canonical Candidate Test/Build Gate Rerun`, `Stage 9 Minimum Candidate VJPM Smoke Path`, `Stage 9 Candidate Release Build Matrix`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Release Validation Entry Point` as the downstream prerequisite owners for those individual gates. This aggregate lane closes only the exact Stage 9 child `candidate commit has passed all declared gates`; it does not replace the separate sibling children `release identity is consistent across tag, docs, binaries, and notes` or `GA tag is the final step, not the start of validation`.

Treat `make check-release-candidate-declared-gates` as the focused combined proof for this child: it must rerun the six gate commands above against the same candidate commit before Stage 9 may claim that the candidate gate bundle itself is fully passed.

Run `make check-release-candidate-declared-gates` after editing this section, candidate gate wording, the release-procedure pre-tag command lane, or contributor-facing wording about which declared gates must all pass on the same candidate commit so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical Full Candidate Pre-Tag Checklist Proof

Use this block as the single release-governance owner for when the Stage 9 product parent `Run the full pre-tag checklist on the candidate commit` is actually closed.

For Stage 9, this parent is closed only when the same candidate commit keeps the declared candidate test/build rerun bundle, the native-host release artifact/install/smoke validation lane, and the docs/version/changelog consistency lane green together on one maintained proof path instead of leaving the full pre-tag checklist implied across separate child notes or older loop history.

The current full candidate pre-tag checklist bundle is exactly:

1. `make check-release-candidate-test-build-gates`
2. `make release-validate`
3. `make check-release-version-consistency`
4. `make check-release-prep-changelog-readiness`

Treat `Canonical Candidate Test/Build Gate Rerun`, `Canonical Release Validation Entry Point`, `Canonical Version Consistency Checks`, and `Canonical Release-Prep Changelog Readiness` as the downstream prerequisite owners for those four same-candidate checks. This aggregate lane closes only the exact Stage 9 parent `Run the full pre-tag checklist on the candidate commit`; it does not replace later sibling items such as the scoped release tracker, final-candidate workaround review, or the final GA tag sequencing lanes.

Treat `make check-release-full-pre-tag-checklist` as the focused combined proof for this parent: it must rerun the four checklist commands above against the same candidate commit before Stage 9 may claim that the full pre-tag checklist itself is complete.

Run `make check-release-full-pre-tag-checklist` after editing this section, candidate checklist wording, release-validation wording, docs/version/changelog readiness wording, or contributor-facing wording about which pre-tag checks must stay green together on the same candidate commit.

## Canonical Release-Only Stress Checklist

Use this block as the single release-governance owner for the exact stress-only checklist that must pass before a Stage 9 RC or GA tag may be created.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out: the owned stress lanes already exist as `zig build test-w15-backend-stress` and `zig build test-express-stress`, so the remaining gap was not another compiler/runtime or harness defect but the lack of one product-level owner that tied those existing stress commands, the flake-triage policy, and same-candidate evidence recording together before RC/GA tagging.

Before `Release Procedure -> Step 6: Create Tag` may create either an RC prerelease tag or the final stable `<release-identity>` tag, run this release-only stress checklist on the same candidate commit:

```bash
make check-release-flake-policy
zig build test-release-stress-suite
make check-release-candidate-evidence-bundle
```

Record the exact stress command results on that same candidate identity in `docs/completed/stage9-release-candidate-evidence.md`; do not substitute one-off shell loops, older repeat-run notes, or unstaged local reruns for this release-only checklist.

Treat `docs/stages/stage9c-express-commercial-readiness.md` as the owner for the flake-policy content, treat the `test-w15-backend-stress` and `test-express-stress` build targets as the executable stress lanes, and treat `Canonical Candidate Evidence Bundle Archive` as the same-candidate recording owner. This section owns the RC/GA stress-checklist contract itself.

This checklist is intentionally release-only: it is not part of the default focused-regression loop and should not be claimed as ordinary per-turn proof unless the current turn explicitly authorizes stress or the release process is preparing an RC/GA tag.

Run `make check-release-stress-checklist` after editing this section, the Stage 9 product stress-checklist child, the RC/GA release-procedure stress block, or contributor-facing wording about which stress lanes must pass before tagging.

## Canonical Candidate Procedure Documentation Proof

Use this block as the single release-governance owner for when the Stage 9 GA-gate child `candidate procedure is documented` is actually closed.

For Stage 9, this child is closed only when the repo keeps one documented candidate lane from the stage-owned branch/tag source, through the same-candidate test/build rerun bundle, through the exact pre-tag command sequence required before a candidate tag or release draft is treated as ready.

Treat `Canonical Candidate Branch And Tag Procedure End-To-End`, `Canonical Candidate Test/Build Gate Rerun`, and `Canonical Pre-Tag Command Sequence` as the three downstream owner lanes that must stay aligned for this child.

This aggregate lane does not close the separate sibling children `evidence bundle location and required contents are defined` or `archived evidence is reviewed before final tag approval`; those stay open until their own owners and proofs are green.

Treat `make check-release-candidate-procedure` as the focused combined proof for this child: it must rerun `make check-release-candidate-branch-tag-procedure`, `make check-release-candidate-test-build-gates`, and `make check-release-pre-tag-commands` before Stage 9 may claim that the candidate procedure itself is documented.

Run `make check-release-candidate-procedure` after editing this section, candidate branch/tag wording, candidate test/build gate wording, the pre-tag command lane, or contributor-facing Stage 9 candidate-procedure wording so this child stays executable instead of spreading across separate prose-only owners.

## Canonical Candidate Checklist Documentation Proof

Use this block as the single release-governance owner for when the Stage 9 GA-gate parent `Define the exact command checklist for a candidate commit` is actually closed and for the Stage 9 GA exit-evidence child `candidate release checklist is runnable from docs`.

For Stage 9, this parent is closed only when the same candidate lane keeps the documented candidate procedure, the declared candidate gate bundle, and the full candidate pre-tag checklist green together on one maintained proof path instead of leaving the current candidate checklist implied across separate child notes or neighboring owner sections.

The current candidate-checklist documentation bundle is exactly:

1. `make check-release-candidate-procedure`
2. `make check-release-candidate-declared-gates`
3. `make check-release-full-pre-tag-checklist`

Treat `Canonical Candidate Procedure Documentation Proof`, `Canonical Candidate Declared Gates Proof`, and `Canonical Full Candidate Pre-Tag Checklist Proof` as the downstream prerequisite owners for those three same-candidate checklist lanes. This aggregate lane closes only the exact Stage 9 GA-gate parent `Define the exact command checklist for a candidate commit` plus the exact GA exit-evidence child `candidate release checklist is runnable from docs`; it does not replace the later sibling launch-gate parents `Run and archive evidence for:` or `Define who can approve a public tag and what evidence they must review`.

Treat `make check-release-candidate-checklist-docs` as the focused combined proof for this parent: it must rerun the three checklist commands above against the same candidate commit before Stage 9 may claim that the candidate command checklist itself is fully documented and runnable from the checked-in docs.

Run `make check-release-candidate-checklist-docs` after editing this section, candidate procedure wording, declared gate wording, full pre-tag checklist wording, or contributor-facing wording about which command checklist lanes must stay green together on the same candidate commit.

## Canonical Tag Approval Authority

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate tag approval authority remains explicit and maintainer-owned` and for who may approve creating or pushing a Stage 9 release tag.

At Stage 9, only a project maintainer may approve a candidate `<release-identity>` tag or authorize automation to create/push that tag.

Contributors, CI jobs, release-draft editors, or artifact builders may prepare the candidate, but they do not count as tag approvers unless they are also acting as a project maintainer for that release decision.

Each candidate tag must have one explicit current release approver before tagging starts; if that approver changes, update this section, contributor guidance, and the approval-facing checklist in the same change instead of relying on ad-hoc chat, private memory, or post-push cleanup.

Treat `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Release-Stage Promotion Evidence Bundle` as downstream prerequisite owners for the same approval lane; this section fixes who may approve tags, not the full evidence bundle they must review.

Run `make check-release-tag-approval-authority` after editing this section, the release-prep checklist bullets, or contributor-facing tagging-approval wording so Stage 9 tag authority stays explicit.

## Canonical Tag Approval Review Evidence

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate approver review bundle stays explicit on the same candidate identity` and for the minimum evidence a current release approver must review before approving a Stage 9 candidate `<release-identity>` tag.

Before a project maintainer approves creating or pushing a candidate `<release-identity>` tag, they must review the same candidate identity across these minimum evidence lanes:

- release identity consistency evidence: `make check-release-identity` and `make check-release-version-sync`
- candidate changelog and migration-notes readiness evidence: `make check-release-prep-changelog-readiness` and `make check-release-prep-migration-notes-readiness`
- candidate compatibility and artifact verification evidence: `make check-release-prep-compatibility-artifact-readiness` plus the recorded `make release-validate` run for that same candidate identity
- candidate promotion and approval evidence: `make check-release-stage-evidence-bundle` plus the exact archived artifacts, notes, and validation logs being approved for that candidate

The approver-facing checklist must name these exact evidence lanes for the same candidate identity instead of relying on private memory, chat summaries, or unrecorded local shell output.

## Canonical Final GA Evidence Review Step

Use this block as the single release-governance owner for the last mandatory review step that must happen before a public Stage 9 GA tag is created.

Before `Release Procedure -> Step 6: Create Tag` may create the final stable `<release-identity>` tag, one current project maintainer must perform an explicit final GA evidence review on the current validated RC candidate branch tip instead of treating the GA tag itself as the start of validation.

That final GA evidence review step must lock these three conditions together on the same candidate lane before tagging continues:

- GA branch/tag source confirmation: `make check-release-ga-branch-tag-policy` is green, so the final stable tag still comes from the current validated RC candidate branch tip rather than from a new GA-only branch, detached commit, or older prerelease lane
- candidate archive confirmation: `make check-release-candidate-evidence-bundle` is green, so the current candidate evidence archive still names one stable archive path and one same-candidate identity for the evidence being reviewed
- approver review-bundle confirmation: `make check-release-tag-approval` is green, so the current maintainer authority plus the exact approval-facing review bundle stay explicit on that same candidate lane

Record this final GA evidence review step in the candidate evidence archive or approver notes before tagging continues; do not leave the review handoff only in chat, shell history, or private memory.

Treat `Canonical GA Candidate Branch And Tag Procedure`, `Canonical Candidate Evidence Bundle Archive`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this step. This section owns the final pre-tag review handoff itself, not the deeper content rules of those prerequisite lanes.

Run `make check-release-final-ga-review-step` after editing this section, `Release Procedure -> Step 6: Create Tag`, the approval-facing release checklist bullets, or contributor-facing wording about the last review step before a public GA tag.

This same owner also closes the exact Stage 9 GA launch-gate child `current final GA evidence review handoff stays explicit on the same candidate lane`: the GA branch/tag source lane, candidate evidence archive, and approval review bundle must all stay green together on the same validated RC candidate branch tip before the launch gate may treat the final review handoff as explicit here.

## Canonical Final Public Tag Evidence Attachment

Use this block as the single release-governance owner for the exact evidence references that must be attached before the final public Stage 9 tag action is allowed to proceed.

Before a maintainer creates or pushes the final public `<release-identity>` tag, the tag action record for that same candidate identity must attach these exact evidence references instead of assuming the earlier review step is enough by itself:

- the canonical candidate evidence archive path: `docs/completed/stage9-release-candidate-evidence.md`
- the exact validation logs / approver review notes reference recorded for that same candidate identity inside the candidate evidence archive
- the exact artifact/checksum and release-notes references recorded for that same candidate identity inside the candidate evidence archive

The final public tag action must point at those exact attached evidence references on the same candidate lane before `git tag` or `git push origin <release-identity>` continues; do not leave the final public tag action detached from the archived evidence bundle, private shell history, or chat memory.

Treat `Canonical Candidate Evidence Bundle Archive`, `Canonical Final GA Evidence Review Step`, and `Canonical Tag Approval Review Evidence` as downstream prerequisite owners for this attachment lane. This section owns the final public tag action attachment requirement itself, not the deeper review or evidence-content policy.

Run `make check-release-tag-evidence-attachment` after editing this section, `Release Procedure -> Step 6: Create Tag`, the approval-facing release checklist bullets, or contributor-facing wording about which evidence references must be attached before the final public tag action.

## Canonical GA Tag Review-And-Attachment Proof

Use this block as the single release-governance owner for the Stage 9 product parent `Only tag public GA once evidence is attached and reviewed`.

The canonical closure proof for that parent is `make check-release-ga-tag-review-attachment`.

That aggregate lane must rerun `make check-release-final-ga-review-step` and `make check-release-tag-evidence-attachment` together so the final public GA tag stays blocked until the same candidate lane has both the explicit maintainer review handoff and the exact evidence attachments already complete.

Run `make check-release-ga-tag-review-attachment` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `Makefile`, `Release Procedure -> Step 6: Create Tag`, or contributor-facing wording about reviewed-and-attached public GA tagging so this parent lane stays executable.

Treat `Canonical Final GA Evidence Review Step` and `Canonical Final Public Tag Evidence Attachment` as downstream child owners of this parent lane rather than substitute closure on their own.

## Canonical GA Tag Final-Step Proof

Use this block as the single release-governance owner for proving that the final public Stage 9 GA tag is only the last step on an already-validated candidate lane, not the start of validation.

Before `Release Procedure -> Step 6: Create Tag` may create or push the final stable `<release-identity>` tag, all of these same-candidate prerequisite lanes must already be green together:

- declared candidate gates are already green: `make check-release-candidate-declared-gates`
- the final GA review handoff is already complete: `make check-release-final-ga-review-step`
- the final public tag action already has the required evidence attachments: `make check-release-tag-evidence-attachment`

Treat `Canonical Candidate Declared Gates Proof`, `Canonical Final GA Evidence Review Step`, and `Canonical Final Public Tag Evidence Attachment` as the downstream prerequisite owners for this lane. This section owns the aggregate rule that `git tag` and `git push origin <release-identity>` happen only after those validation lanes are already complete on the same candidate identity.

Run `make check-release-ga-tag-final-step` after editing this section, `Release Procedure -> Step 6: Create Tag`, candidate-gate wording, final-GA review wording, final public tag-attachment wording, or contributor-facing guidance about the GA tag being the last step.

Treat this block as the canonical owner for the Stage 9 GA launch-gate child `current final public GA tag stays blocked until declared candidate gates, final GA review handoff, and tag-evidence attachment are already green on the same candidate lane`: keep `make check-release-candidate-declared-gates`, `make check-release-final-ga-review-step`, and `make check-release-tag-evidence-attachment` green together before treating that launch-gate child as closed.

## Canonical Candidate Evidence Bundle Reviewability Proof

Use this block as the single release-governance owner for the Stage 9 product acceptance item `release candidate evidence bundle exists and is reviewable`.

For Stage 9, that acceptance item is closed only when one stable checked-in candidate evidence archive already exists for the current candidate identity and the same candidate lane is already reviewable end to end instead of relying on scattered loop notes, separate owner sections, or an implied pre-tag story.

Treat all of these same-candidate prerequisite lanes as already green together before this acceptance item may be claimed:

1. `make check-release-candidate-evidence-bundle`
2. `make check-release-candidate-declared-gates`
3. `make check-release-line-identity`
4. `make check-release-ga-tag-final-step`

Treat `Canonical Candidate Evidence Bundle Archive`, `Canonical Candidate Declared Gates Proof`, `Canonical Release-Line Identity Proof`, and `Canonical GA Tag Final-Step Proof` as the downstream focused owners for those prerequisite lanes. This aggregate proof closes only the exact product acceptance item that the current candidate evidence bundle both exists and is reviewable on one maintained lane.

Run `make check-release-candidate-evidence-reviewable` after editing this section, candidate evidence archive wording, declared candidate gate wording, release-line identity wording, GA-tag final-step wording, or contributor-facing guidance about when the current candidate evidence bundle may be treated as reviewable.

This same owner also closes the exact Stage 9 GA launch-gate child `current candidate evidence bundle stays reviewable on the same candidate lane`: the checked-in candidate evidence archive, declared candidate gates, current release-line identity, and final GA tag-last-step lane must all stay green together on one maintained candidate lane before reviewability is claimed here.

Before Stage 9 may claim that the candidate evidence bundle exists and is reviewable, rerun the aggregate proof lane:

```bash
make check-release-candidate-evidence-reviewable
```

## Canonical Public GA Candidate Tag-Confidence Proof

Use this block as the single release-governance owner for the Stage 9 product child `a public GA candidate can be tagged with confidence`.

For Stage 9, this child is closed only when the same candidate lane keeps the branch/tag source procedure, the full pre-tag checklist, and the evidence-reviewability lane green together instead of leaving tag confidence implied across separate governance notes or older loop history.

Treat all of these same-candidate prerequisite lanes as already green together before this child may be claimed:

1. `make check-release-candidate-branch-tag-procedure`
2. `make check-release-full-pre-tag-checklist`
3. `make check-release-candidate-evidence-reviewable`

Treat `Canonical Candidate Branch And Tag Procedure End-To-End`, `Canonical Full Candidate Pre-Tag Checklist Proof`, and `Canonical Candidate Evidence Bundle Reviewability Proof` as the downstream focused owners for those prerequisite lanes. This aggregate proof closes only the exact Stage 9 product child that the current public GA candidate may be tagged with confidence; it does not replace the separate supported-platform, workaround-free, or release-driver exit-criterion lanes.

Run `make check-release-public-ga-candidate-tag-confidence` after editing this section, candidate branch/tag procedure wording, full pre-tag checklist wording, candidate evidence reviewability wording, or contributor-facing guidance about when the current public GA candidate may be tagged with confidence.

Before Stage 9 may claim that the current public GA candidate can be tagged with confidence, rerun the aggregate proof lane:

```bash
make check-release-public-ga-candidate-tag-confidence
```

## Canonical Supported-Platform Sanitizer/Release/Smoke Evidence Proof

Use this block as the single release-governance owner for the Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`.

For Stage 9, this exit criterion is closed only when the current supported-platform evidence lane keeps sanitizer coverage, candidate smoke coverage, supported release-matrix coverage, and native-host release validation green together on one maintained proof path instead of leaving that evidence implied across separate gate items or older candidate notes.

The current supported-platform evidence bundle is exactly:

1. `make check-release-candidate-test-build-gates`
2. `make check-release-vjpm-candidate-smoke`
3. `make check-release-candidate-build-matrix`
4. `make release-validate`

Treat `Canonical Candidate Test/Build Gate Rerun`, `Stage 9 Minimum Candidate VJPM Smoke Path`, `Stage 9 Candidate Release Build Matrix`, and `Canonical Release Validation Entry Point` as the downstream prerequisite owners for those four same-candidate proofs. This aggregate lane closes only the exact Stage 9 exit criterion `sanitizer, release, and smoke-test evidence exists for supported platforms`; it does not replace the separate no-stress-stalled retry/repeat-run lane, the workaround-free stdlib lane, or the final GA tagging/review lanes.

Treat `make check-release-supported-platform-evidence` as the focused combined proof for this exit criterion: it must rerun the four commands above on the same candidate lane before Stage 9 may claim that supported-platform sanitizer/release/smoke evidence exists.

Run `make check-release-supported-platform-evidence` after editing Stage 9 release-governance docs, candidate gate wording, candidate smoke wording, candidate build-matrix wording, native-host release-validation wording, or contributor-facing guidance about supported-platform evidence so this exit criterion stays executable instead of spreading across prose-only owner lanes.

Treat `Canonical Release Identity Consistency`, `Canonical Version Sync Flow`, `Canonical Release-Prep Changelog Readiness`, `Canonical Release-Prep Migration Notes Readiness`, `Canonical Release-Prep Compatibility Review And Artifact Verification`, and `Canonical Release-Stage Promotion Evidence Bundle` as downstream prerequisite owners for this review lane; this section fixes the minimum evidence the approver must review, not the deeper implementation details of each prerequisite.

Treat `make check-release-tag-approval` as the focused combined proof lane for this Stage 9 child: it must rerun both the tag-approval-authority and tag-approval-review-evidence checks before release governance can claim that approval authority plus the approver-facing review checklist are explicit for the current candidate lane.

Run `make check-release-tag-approval` after editing either canonical tag-approval section, the approval-facing release checklist bullets, or contributor-facing tagging-governance wording so this combined approval lane stays executable.

Run `make check-release-tag-approval-review-evidence` after editing this section, the approval-facing release checklist bullets, or contributor-facing tagging-review wording so the minimum Stage 9 approver evidence stays explicit.

## Canonical Maintainer Pre-Tag Evidence Requirements

Use this block as the single release-governance owner for the Stage 9 product child `the Stage 9 queue names `make check-release-tag-approval` as the canonical owner for maintainer pre-tag evidence requirements`.

The canonical closure proof for that child is `make check-release-pre-tag-evidence-requirements`.

That aggregate lane must rerun `make check-release-tag-approval` so the same current candidate lane keeps one explicit answer to what maintainers must review before approving or continuing a Stage 9 tagging decision: one project-maintainer approver plus the exact same-candidate review bundle already required by `Canonical Tag Approval Authority` and `Canonical Tag Approval Review Evidence`.

Treat `Canonical Tag Approval Authority` and `Canonical Tag Approval Review Evidence` as the downstream focused owners for that maintained proof lane. This aggregate child closes only the queue requirement that maintainers know the pre-tag evidence requirements; it does not replace the separate final-GA review handoff, candidate evidence archive, or final public tag-attachment lanes.

Run `make check-release-pre-tag-evidence-requirements` after editing this section, either canonical tag-approval section, the approval-facing release checklist bullets, or contributor-facing wording about maintainer pre-tag evidence requirements so this child stays executable instead of falling back to umbrella prose.

## Canonical Maintainer Pre-Tag Evidence Synchronization

Use this block as the single release-governance owner for the Stage 9 product child `the Stage 9 queue keeps maintainer pre-tag evidence requirements synchronized with the candidate evidence archive and the final GA review handoff`.

The canonical closure proof for that child is `make check-release-pre-tag-evidence-sync`.

That aggregate lane must rerun `make check-release-pre-tag-evidence-requirements`, `make check-release-candidate-evidence-bundle`, and `make check-release-final-ga-review-step` together so the same current candidate lane keeps one explicit pre-tag evidence answer, one stable candidate evidence archive, and one completed final GA review handoff before tagging continues.

Treat `Canonical Maintainer Pre-Tag Evidence Requirements`, `Canonical Candidate Evidence Bundle Archive`, and `Canonical Final GA Evidence Review Step` as downstream focused owners for this child rather than letting those lanes drift independently.

Run `make check-release-pre-tag-evidence-sync` after editing this section, candidate evidence archive wording, final-GA review wording, the approval-facing release checklist bullets, or contributor-facing wording about how maintainer pre-tag evidence stays synchronized on the same candidate lane.

## Canonical Post-GA Hotfix Allowance

Use this block as the single release-governance owner for when a post-GA hotfix release is allowed on the current Stage 9 line.

A post-GA hotfix is allowed only after the affected line has already been promoted to GA and only when the shipped GA line has a release-blocking defect on a supported GA surface that should not wait for the next planned release train.

Allowed post-GA hotfix triggers are limited to: security defects, correctness regressions, data-loss or upgrade-breakage defects, install/uninstall/rollback failures on the supported release path, or supported-surface availability failures that leave GA users without a truthful supported path.

A post-GA hotfix is not allowed for prerelease-only churn, Beta or experimental surface changes, roadmap features, routine refactors, benchmark-only tuning, doc-only fixes, or issues that already have a truthful supported workaround within the current GA contract and can wait for the next planned release.

Before maintainers declare that a post-GA hotfix is allowed, the triggering defect must be written down against the current supported surface and explicitly judged severe enough that deferring it to the normal release train would leave the GA contract misleading or broken.

Treat `Canonical Release-Stage Promotion Evidence Bundle`, `Canonical Tag Approval Authority`, `Canonical Tag Approval Review Evidence`, and the `Hotfix Process` section below as downstream consumers of this owner; this section fixes when a hotfix is allowed, not the full evidence, tagging, or communication steps that follow.

Run `make check-release-hotfix-allowance` after editing this section or contributor-facing wording about when a post-GA hotfix is allowed so the Stage 9 hotfix-entry boundary stays explicit.

## Canonical Post-GA Hotfix Evidence, Tagging, And Communication

Use this block as the single release-governance owner for the evidence, tagging, and communication rules that must accompany an already-allowed post-GA hotfix on the current Stage 9 line.

Before a project maintainer publishes a post-GA hotfix `<next-patch-release-identity>`, the same hotfix identity must carry these exact closure lanes together:

- hotfix evidence bundle: the triggering supported-surface defect write-up, the exact impacted GA surface, the focused regression commands that prove the fix, and the recorded `make release-validate` artifact verification run for that same rebuilt hotfix identity
- hotfix tagging lane: one project maintainer approves the hotfix branch/tag, the branch uses `hotfix/<next-patch-release-identity>`, and the pushed tag plus release draft reuse that same `<next-patch-release-identity>` instead of inventing a second patch string
- hotfix communication lane: `CHANGELOG.md` and `VERSION-NOTES.md` are updated for `<next-patch-release-identity>`, the user-impact summary plus upgrade/rollback guidance are written down, and the exact archived artifacts, checksums, and validation notes referenced by the public hotfix announcement stay attached to that same identity

Public hotfix docs, release checklists, and release drafts must name these exact lanes for the same hotfix identity instead of relying on ad-hoc maintainer memory or post-publish cleanup.

Treat `Canonical Post-GA Hotfix Allowance`, `Canonical Tag Approval Authority`, `Canonical Tag Approval Review Evidence`, `Canonical Release Identity Consistency`, `Canonical Version Sync Flow`, and `Canonical Release-Stage Promotion Evidence Bundle` as prerequisite owners for this lane; this section fixes what must accompany an allowed hotfix, not the separate decision of whether the hotfix is allowed at all.

Run `make check-release-hotfix-governance` after editing this section, the `Hotfix Process` checklist bullets, or contributor-facing hotfix evidence/tagging/communication wording so the Stage 9 post-GA hotfix closure lane stays explicit.

---

## Release Schedule

### Monthly Release Cycle

```
Week 1: Feature development continues
Week 2: Feature freeze, testing begins
Week 3: Bug fixes, polish
Week 4: Release preparation and publish

Release Date: First Monday of each month
```

### Annual Roadmap

| Quarter | Focus |
|---------|-------|
| Q1 | Performance and optimization |
| Q2 | New language features |
| Q3 | Tooling and IDE support |
| Q4 | Stability and documentation |

---

## Pre-Release Checklist

### Code Quality

- [ ] All tests pass on all platforms
- [ ] No known critical bugs
- [ ] Static analysis passes
- [ ] Code review complete for all changes
- [ ] Stage 9 RC/GA performance gate is reviewed through `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` plus the current snapshot in `docs/completed/stage9-benchmark-evidence.md`, not from ad-hoc local benchmark summaries

### Documentation

- [ ] CHANGELOG.md is ready for the current `<release-identity>` before candidate build/tagging; `make check-release-changelog-notes-maturity` and `make check-release-changelog-unreleased` are green
- [ ] VERSION-NOTES.md is ready for the current `<release-identity>` before candidate build/tagging; `make check-release-changelog-notes-maturity` and `make check-release-upgrade-observation` are green
- [ ] Compatibility review is complete for the current `<release-identity>` before candidate build/tagging, `make check-release-stage-stable-surfaces` and `make check-release-validation-sequence` are green, and the same candidate identity has a recorded `make release-validate` artifact verification run
- [ ] API documentation current
- [ ] Migration guide (if breaking changes)
- [ ] README.md accurate
- [ ] Website/docs site updated

### Release Preparation

- [ ] Version numbers updated
- [ ] Release branch created (if applicable)
- [ ] `docs/completed/stage9-release-candidate-evidence.md` is the current candidate evidence archive for the same candidate `<release-identity>`, and `make check-release-candidate-evidence-bundle` is green before tagging or release approval continues
- [ ] The current candidate commit has rerun `zig build test`, `zig build test-w15-backend`, and `zig build test -Dasan=true -Dubsan=true`, with the recorded output attached to the same candidate `<release-identity>` before tagging or release approval continues
- [ ] The candidate `<release-identity>` tag is approved by one explicit current release approver who is a project maintainer
- [ ] The explicit current release approver has reviewed the minimum evidence bundle for the same candidate `<release-identity>`: `make check-release-identity`, `make check-release-version-sync`, `make check-release-prep-changelog-readiness`, `make check-release-prep-migration-notes-readiness`, `make check-release-prep-compatibility-artifact-readiness`, and `make check-release-stage-evidence-bundle`, plus the exact archived artifacts, notes, and validation logs being approved
- [ ] The final public tag action for the current candidate `<release-identity>` attaches `docs/completed/stage9-release-candidate-evidence.md`, the exact validation logs / approver review notes reference, and the exact artifact/checksum plus release-notes references recorded for that same candidate identity before tagging continues
- [ ] Dependencies audited
- [ ] License compliance verified
- [ ] Security vulnerabilities addressed

### Testing

- [ ] Full test suite passes
- [ ] Integration tests pass
- [ ] Manual testing complete
- [ ] Upgrade testing (from previous version)
- [ ] Platform-specific testing done

---

## Supported GA Platform Matrix

The GA release line supports the following platform matrix:

| Platform | Release target | Zig target triple |
| --- | --- | --- |
| Linux x86_64 | `release-linux-x86_64` | `x86_64-linux-gnu.2.35` |
| Linux ARM64 | `release-linux-aarch64` | `aarch64-linux-gnu.2.35` |
| macOS x86_64 | `release-macos-x86_64` | `x86_64-macos.10.15.0` |
| macOS ARM64 | `release-macos-aarch64` | `aarch64-macos.11.0.0` |

This section is the canonical public support list for shipped `release-*` artifacts.
This matrix defines the supported GA targets for the release line. Artifact naming and directory layout are tracked separately.
Buildable targets that are not listed in the matrix above must be documented as non-matrix targets, not as GA-supported release artifacts.
That includes ad-hoc `zig build -Dtarget=...` outputs, WebAssembly/WASI workflows, and other runtime or experimental targets that can be built in this repository but are not shipped through the GA `release-*` matrix.
If a target is buildable but not in the matrix, docs may describe it as implementation coverage, experimental validation, or local buildability only; they must not present it as a shipped GA support promise until it is added to the matrix above.
Run `make check-release-platform-matrix` after editing this section, `build.zig` release targets, or contributor-facing GA support claims so the public platform matrix stays locked to the shipped release graph.

## Release Target Inventory

This inventory maps every shipped `release-*` target to the actual build path it drives.
All release-line targets build the same canonical `src/main.cpp`-backed `vj` executable through `install-vj-release`; none of them may drift onto auxiliary tool mains or deleted legacy driver paths.

| Release target | Make wrapper | Zig target triple | Build path | Output subpath | Shipped executable | Canonical source |
| --- | --- | --- | --- | --- | --- | --- |
| `release-all` | `make release-all` | aggregate of all GA release triples | loops over every cross-target and runs `zig build -Doptimize=ReleaseFast -Drelease_subpath=<target-name> [-Dtarget=<triple>] install-vj-release` | `zig-out/<target-name>/` per target | `vj` or `vj.exe` per target OS | `src/main.cpp` |
| `release-linux-x86_64` | `make release-linux` | `x86_64-linux-gnu.2.35` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-x86_64 -Dtarget=x86_64-linux-gnu.2.35 install-vj-release` | `zig-out/linux-x86_64/` | `zig-out/linux-x86_64/bin/vj` | `src/main.cpp` |
| `release-linux-aarch64` | `make release-linux-arm` | `aarch64-linux-gnu.2.35` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-aarch64 -Dtarget=aarch64-linux-gnu.2.35 install-vj-release` | `zig-out/linux-aarch64/` | `zig-out/linux-aarch64/bin/vj` | `src/main.cpp` |
| `release-macos-x86_64` | `make release-macos` | `x86_64-macos.10.15.0` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-x86_64 -Dtarget=x86_64-macos.10.15.0 install-vj-release` | `zig-out/macos-x86_64/` | `zig-out/macos-x86_64/bin/vj` | `src/main.cpp` |
| `release-macos-aarch64` | `make release-macos-arm` | `aarch64-macos.11.0.0` | native host and cross-host runs use `zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-aarch64 -Dtarget=aarch64-macos.11.0.0 install-vj-release` | `zig-out/macos-aarch64/` | `zig-out/macos-aarch64/bin/vj` | `src/main.cpp` |

Run `make check-release-target-inventory` after editing this table, `build.zig`, or the release wrappers so the documented inventory stays locked to the real build graph.

## Release Target Driver Ownership

Every shipped `release-*` target resolves to the same `install-vj-release` pipeline and the same canonical `src/main.cpp` driver.
Only the target triple and output subpath are allowed to differ across Linux and macOS GA release targets.

| Release target | Ownership proof |
| --- | --- |
| `release-linux-x86_64` | `make release-linux` delegates to `zig build release-linux-x86_64`, which is created from the `cross_targets` loop and runs `install-vj-release` for the `src/main.cpp`-backed `vj` executable. |
| `release-linux-aarch64` | `make release-linux-arm` delegates to `zig build release-linux-aarch64`, which is created from the same `cross_targets` loop and runs `install-vj-release` for the `src/main.cpp`-backed `vj` executable. |
| `release-macos-x86_64` | `make release-macos` delegates to `zig build release-macos-x86_64`, which is created from the same `cross_targets` loop and runs `install-vj-release` for the `src/main.cpp`-backed `vj` executable. |
| `release-macos-aarch64` | `make release-macos-arm` delegates to `zig build release-macos-aarch64`, which is created from the same `cross_targets` loop and runs `install-vj-release` for the `src/main.cpp`-backed `vj` executable. |

Run `make check-release-target-drivers` after editing `build.zig`, `Makefile`, or release-driver docs so per-target driver ownership stays locked.

## Release Artifact Naming And Layout

The shipped release-line artifact is always the canonical `vj` executable, with `vj.exe` only on Windows targets.

Default native installs without `-Drelease_subpath` land at `$VJ_ARTIFACT_ROOT/bin/vj` or `$VJ_ARTIFACT_ROOT/bin/vj.exe`, where `VJ_ARTIFACT_ROOT` is the complete target/configuration-owned namespace printed by the build.

Every shipped `release-*` wrapper must install exactly one release-line executable to the selected artifact namespace's `bin/vj` or `bin/vj.exe`.

Shipped release wrappers must not add an additional nested `bin/` directory, alternate basename, or auxiliary-tool executable below that canonical namespace.

This contract is the naming/layout owner for shipped release artifacts; later checksum, bundle, or archive steps must package these paths as-is instead of inventing a second directory convention.

Run `make check-release-artifact-layout` after editing this section, `build.zig`, or release-wrapper assumptions so shipped artifact naming/layout stays locked to the real install path.

## Local User Install Mode Decision

At Stage 9, local user install into `~/.local/bin` is not a supported public release installation mode.

`make install-user` and `scripts/distribution/install-local.sh` symlink the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` artifact into a user PATH directory, so they remain repo-dev-only helper paths for a source checkout.

Before either repo-dev helper mutates a PATH link, it must verify that the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` binary exists, is executable, and can answer `--version` successfully.

Before either repo-dev helper reports success, it must also verify that the helper-owned installed path answers `--version` and that the first version line exactly matches the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` version line.

If that prerequisite check fails, the helper must stop with actionable source-checkout repair text that tells the maintainer to install Zig `0.16.0+` when `zig` is missing or to rebuild the checkout with `zig build` when the binary is missing or broken.

If `PATH` still resolves `vj` to a different command after helper install, the helper must say which command won, keep the direct helper-owned `INSTALL_PATH --version` proof visible, and avoid claiming that the helper-installed link is already the active shell command.

Those repo-dev helper prerequisite failures are not public release install failures: they belong to the source-checkout helper lane only.

If the helper prerequisite check fails, the maintainer must repair the checkout helper path; public install failure reports must stay on the unpacked `<release-identity>/bin/vj` path from `Unpack-And-Run Install Mode Decision`, not on `make install-user` or `scripts/distribution/install-local.sh`.

Do not present those helper flows as release-artifact installation, fresh-machine public setup, uninstall/upgrade proof, or GA user onboarding.

Public installation claims must stay on documented release-artifact modes once those modes are explicitly closed elsewhere in this Stage 9 checklist.

Run `make check-release-local-user-install` after editing this section, `make install-user`, `scripts/distribution/install-local.sh`, or contributor-facing claims about `~/.local/bin` installation so this Stage 9 disposition stays explicit.
Run `make check-release-install-helper-prerequisites` after editing `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, or repo-dev install-helper prerequisite/failure wording so these helper checks stay exact.

## System Install Mode Decision

At Stage 9, system install into `/usr/local/bin`, `/usr/bin`, or any platform-equivalent machine-wide PATH location is not a supported public release installation mode on any GA platform.

`make install` and `scripts/distribution/install.sh` symlink the checkout-built `$VJ_ARTIFACT_ROOT/bin/vj` artifact into `/usr/local/bin`, so they remain Unix-like repo-dev-only helper paths for a source checkout rather than release-artifact installers.

No supported Stage 9 Windows system-wide installer, MSI, or `Program Files` install flow exists yet.

Repo-dev helper prerequisite failures on this `/usr/local/bin` path are not public release install failures.

If this helper fails, repair the source checkout or its prerequisites; public install failure reports must stay on the unpacked `<release-identity>/bin/vj` or `bin/vj.exe` path from `Unpack-And-Run Install Mode Decision`, not on `make install` or `scripts/distribution/install.sh`.

Do not present those helper flows as release-artifact installation, fresh-machine public setup, uninstall/upgrade proof, enterprise fleet rollout, or GA user onboarding.

Public system-install claims must stay disabled until a future change adds release-artifact-based installer inputs, per-platform privilege/elevation rules, uninstall/rollback semantics, and focused verification for each claimed platform.

Run `make check-release-system-install` after editing this section, `make install`, `scripts/distribution/install.sh`, or contributor-facing claims about machine-wide installation so this Stage 9 disposition stays explicit.

## Canonical Source-Checkout Helper Validation Lane

Use this lane only for validating the repo-dev source-checkout helper contract, not for claiming public release installation.

The prerequisites for this validation are exactly the documented source checkout plus the helper preflight contract: Zig `0.16.0+` must be available when `$VJ_ARTIFACT_ROOT/bin/vj` is missing, `zig build` must be able to rebuild `$VJ_ARTIFACT_ROOT/bin/vj`, and the checkout-built binary must answer `--version` before any helper mutates a PATH link.

Treat `scripts/distribution/source_checkout_validate.sh` plus `make source-checkout-validate` as the canonical owner for this source-checkout helper validation sequence; if the sequence changes, update that script, this section, and the focused checker in the same change.

That same helper contract must also prove the helper-owned installed path's `--version` line matches the checkout-built binary version before the helper reports success, even when `PATH` still resolves `vj` somewhere else.

The exact command order is:

1. `make check-release-local-user-install`, `make check-release-system-install`, and `make check-release-install-helper-prerequisites` to lock the current source-checkout helper ownership, support boundary, and prerequisite wording before any fresh-machine helper claim is made.
2. Capture `<repo-root>` as the absolute source checkout root, then create a clean temporary home directory and a clean temporary working directory outside that checkout so no pre-existing `~/.local/bin/vj` link, shell state, or repo-relative cwd behavior can satisfy the proof accidentally.
3. From the source checkout root, run `HOME=<temp-home> make install-user` so the repo-dev helper creates `~/.local/bin/vj` as a symlink to this checkout's `$VJ_ARTIFACT_ROOT/bin/vj` instead of copying a detached binary.
4. From the clean temporary working directory, run `<temp-home>/.local/bin/vj --version`.
5. From that same clean temporary working directory, run `<temp-home>/.local/bin/vj run <repo-root>/examples/tutorial/01HelloWorld.vj`.
6. From that same clean temporary working directory, run `<temp-home>/.local/bin/vj run <repo-root>/examples/tutorial/13BasicModuleImportSmoke.vj` so file-backed `std/math` import still resolves through the helper-owned checkout sibling `stdlib/` lane.

Treat `docs/project/RELEASE.md#local-user-install-mode-decision`, `docs/project/RELEASE.md#system-install-mode-decision`, and this section as the canonical owner for the exact prerequisites and commands used to prove fresh-machine source-checkout helper setup.

Run `make check-release-source-checkout-validation-sequence` after editing this section, `scripts/distribution/source_checkout_validate.sh`, the repo-dev install-helper proof wording, or contributor-facing claims about source-checkout helper validation so this Stage 9 lane stays exact.

## Source-Checkout Install Helper Closure Lane

At Stage 9, treat `install scripts and docs agree on what gets installed` as closed only when one focused proof lane keeps the repo-dev local-user helper scope, repo-dev system-helper scope, helper prerequisite proofs, helper failure boundary, and documented source-checkout validation sequence green together.

The aggregate source-checkout install-helper lane is `make check-release-install-helper-contract`.

That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat install-script ownership and helper documentation as closed:

- `make check-release-local-user-install`
- `make check-release-system-install`
- `make check-release-install-helper-prerequisites`
- `make check-release-install-helper-boundary`
- `make check-release-source-checkout-validation-sequence`

Treat this section together with `Local User Install Mode Decision`, `System Install Mode Decision`, and `Canonical Source-Checkout Helper Validation Lane` as the canonical owner for the Stage 9 source-checkout install-helper acceptance lane.

Run `make check-release-install-helper-contract` after editing install-helper docs, `make install`, `make install-user`, `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, `scripts/distribution/source_checkout_validate.sh`, or contributor-facing claims about source-checkout helper setup so the Stage 9 install-helper lane stays executable instead of depending on scattered child checks.

## Unpack-And-Run Install Mode Decision

At Stage 9, unpack-and-run from the published `vj-<version>-<target>` release bundle is the supported first-class public installation mode on every GA target.

The canonical public install flow is: download the target-specific archive, extract the `<release-identity>/` bundle root, and run `bin/vj` or `bin/vj.exe` directly from that unpacked bundle without requiring a repo checkout, symlink helper, or machine-wide installer.

This public install mode is owned by the documented release bundle contract: `Release Artifact Layout`, `Release Archive And Bundle Naming`, and the shipped smoke commands must continue to describe the same unpacked bundle root and executable path.

File-backed standard-library imports on this lane must resolve from the unpacked bundle's `stdlib/std` tree instead of depending on the caller's current working directory or a source checkout.

Do not widen unpack-and-run into implicit PATH mutation, system install, package-manager ownership, or auxiliary-tool inclusion unless those contracts are explicitly closed in the same change.

Fresh-machine public setup, first-time release onboarding, and shipped-artifact smoke proof should treat this unpacked bundle flow as the canonical Stage 9 install lane until another supported public mode is explicitly added.

`make release-validate` must stage a temporary unpacked bundle with both `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` and the sibling `stdlib/` tree from the rebuilt native `install-vj-release` artifact, then run the shipped smoke behavior from a clean temporary home directory and clean temporary working directory before any public install claim is treated as proven.

Run `make check-release-unpack-and-run` after editing this section, `build.zig`, release bundle docs, the native release validation entrypoint, or contributor-facing unpack-and-run claims so this Stage 9 public install mode stays explicit.

## Package-Manager Install Mode Decision

At Stage 9, package-manager-based installation is out of scope for the supported public release contract, not GA and not Beta.

No official Homebrew formula, apt repository, dnf/yum repository, pacman package, winget manifest, Chocolatey package, Scoop bucket, or equivalent OS package-manager distribution is currently owned, published, or verified as part of the Stage 9 release line.

The current package-manager surface in this repository is `vjpm`, which is a source/dev-install-only auxiliary tool for VJ project dependencies; it is not an OS-level public installer for the shipped `vj` release artifact and it remains outside `install-vj-release`, `release-*`, and published target bundle roots.

Final Stage 9 GA decision for package distribution: public onboarding stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` path, and the first shipped public package-distribution lane may be an explicit npm-style transition path. A VJ-owned public registry remains later ecosystem work, not a first-GA requirement.

The shipped Stage 9 package-source contract is equally narrow: `vjpm install`, `vjpm add`, and `vjpm update` may only consume dependencies that are already staged under `vj_packages/<name>/` or exposed through `VJPM_REGISTRY=file://...` for focused validation. Authenticated remote/private registry flows remain future work until the real CLI dispatches and verifies them.

Without a shipped public package-distribution lane, GA package-distribution onboarding remains blocked on purpose.
The current interim ship story is narrower: public prerelease/Beta users still onboard through the
unpacked release bundle `bin/vj` or `bin/vj.exe` path, while `vjpm` stays limited to Beta/manual
source/dev-install dependency work plus focused `VJPM_REGISTRY=file://...` validation.

Do not present package-manager installation as fresh-machine public setup, upgrade/rollback proof, enterprise rollout, or GA/Beta user onboarding until a future change also adds the exact package-manager owners, published manifests/formulas, target-to-artifact mapping, uninstall/upgrade semantics, and focused verification for each claimed manager.

Until that future closure exists, public installation claims must stay on the unpack-and-run release bundle lane and package-manager wording must stay limited to future work or explicitly unsupported distribution.

Run `make check-release-package-manager-install` after editing this section, auxiliary-tool distribution docs, release-install claims, or contributor-facing package-manager wording so this Stage 9 install decision stays explicit.

## Supported Install Modes Closure Lane

At Stage 9, treat `Define supported installation modes: local user install, system install, unpack-and-run, package-manager-based install` as closed only when one focused proof lane keeps the repo-dev local-user helper disposition, the repo-dev system-helper disposition, the public unpack-and-run lane, and the package-manager-install exclusion green together.

The aggregate install-mode lane is `make check-release-install-modes`.

That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat the supported-install-modes parent as closed:

- `make check-release-local-user-install`
- `make check-release-system-install`
- `make check-release-unpack-and-run`
- `make check-release-package-manager-install`

Treat this section together with `Local User Install Mode Decision`, `System Install Mode Decision`, `Unpack-And-Run Install Mode Decision`, and `Package-Manager Install Mode Decision` as the canonical owner for the Stage 9 supported-install-modes parent.

Run `make check-release-install-modes` after editing install-mode docs, `make install`, `make install-user`, `scripts/distribution/install.sh`, `scripts/distribution/install-local.sh`, `build.zig`, `scripts/build/tooling/release_validate.sh`, or contributor-facing claims about supported Stage 9 installation modes so this parent stays executable instead of depending on four scattered child checks.

## Stage 9 VJPM Registry E2E Validation Split

Use this section as the single release-governance owner for the current Stage 9 package-manager
registry-validation lane that must not stay collapsed into one mixed `publish/install/update`
checkbox.

The `VJ Language C++ source-layer root cause` was checked first again in `src/package/vjpm.cpp`
and `src/package/package.cpp` and ruled out as a fresh registry/package-manager defect for this
lane. The real maintained C++ owner proofs are already split by behavior:

- `TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)` proves clean-temp-project
  `vjpm install` against the focused `VJPM_REGISTRY=file://...` file-backed registry contract.
- `TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project)` proves clean-temp-
  project `vjpm update` revalidates against that same configured file-backed registry through the
  real `$VJ_ARTIFACT_ROOT/bin/vjpm` binary.
- `TEST(vjpm_publish_and_install_cli_roundtrip_via_file_registry_on_clean_projects)` now proves
  the real `vjpm publish` CLI dispatch can publish one clean project into the focused
  `VJPM_REGISTRY=file://...` registry lane and then feed a separate clean-project `vjpm install`
  proof through the same real binary surface.
- `TEST(vjpm_help_examples_match_manual_stage9_source_contract)` together with the live `$VJ_ARTIFACT_ROOT/bin/vjpm --help`
  assertion inside `make check-release-vjpm-registry-e2e-split` proves the real shipped help surface still
  prints `Shipped VJ-owned public registry endpoint: UNASSIGNED` and `Shipped VJ-owned public registry
  environment: UNASSIGNED` while this exact replacement child remains externally blocked.
- Stage 9 closes this conditional package-distribution branch on the current scope:
  install/update already stay proven on the focused file-backed validation lane, the new file-backed
  `publish` roundtrip remains explicit as partial progress, and any future shipped-public-registry
  closure work stays later ecosystem work instead of an active first-GA release-queue blocker.

Keep this queue item scoped exactly this way for Stage 9:

- install against the configured file-backed registry is already a closed clean-temp-project proof
- update against the configured file-backed registry is already a closed clean-temp-project proof
- publish is now split again into:
  - one checked partial-progress child for the focused file-backed `vjpm publish` roundtrip
  - one checked child to keep the explicit `UNASSIGNED` shipped-public-registry placeholder on shipped owner surfaces until the project either ships an npm-style distribution lane or later chooses a VJ-owned public registry
  - any later VJ-owned public registry endpoint/environment replacement work stays future ecosystem work unless the project explicitly chooses that lane
  - any later clean-temp-project shipped-public-registry `vjpm publish` proof stays future ecosystem work unless the project ships that lane
- the focused file-backed dispatch/proof lane is only partial progress for the publish branch and
  must not be described as public-registry closure

Keep the current shipped-public-registry recording slot explicit too:

- Shipped VJ-owned public registry endpoint: `UNASSIGNED`
- Shipped VJ-owned public registry environment: `UNASSIGNED`
- The shipped `$VJ_ARTIFACT_ROOT/bin/vjpm --help` surface itself must also state that these two `UNASSIGNED`
  placeholders are reserved only for a future VJ-owned public registry lane and are not fulfilled
  by an npm-style first-GA package-distribution lane.
- Do not replace either placeholder with the focused `VJPM_REGISTRY=file://...` validation lane.
- Do not describe the focused `VJPM_REGISTRY=file://...` environment hook as the shipped public
  registry endpoint or environment; it is only the file-backed validation source for the current
  partial-progress lane.
- These two `UNASSIGNED` lines are reserved only for a future VJ-owned public registry lane; an
  acceptable first-GA npm-style package-distribution lane does not fulfill or rewrite them.
- If first-GA package distribution ships as an npm-style lane, record that lane on the package-distribution owner surfaces instead of pretending the `UNASSIGNED` public-registry placeholders were fulfilled.
- Update the endpoint line only in the same turn that a real shipped public registry endpoint exists and becomes the maintained Stage 9 validation owner.
- Update the environment line only in the same turn that a real shipped public registry environment exists and becomes the maintained Stage 9 validation owner.
- Keep the same two `UNASSIGNED` lines on the shipped `vjpm --help` surface in `src/package/vjpm.cpp`
  until that same shipped public registry exists and owns the validation lane.

- Do not merge the current focused file-backed proof and later ecosystem registry work back into one umbrella checkbox.
- Do not reintroduce the retired VJ-owned-registry replacement bullets as active Stage 9 release-queue children unless the project explicitly chooses that later ecosystem lane.

Run `make check-release-vjpm-registry-e2e-split` after editing `src/package/vjpm.cpp`,
`src/package/package.cpp`, `tests/package/test_vjpm.cpp`, this section,
`docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the Stage 9
clean-temp-project registry validation split. That proof lane must keep the real `$VJ_ARTIFACT_ROOT/bin/vjpm --help`
placeholder contract green before the owner-text scan passes.

## Stage 9 Minimum Candidate VJPM Smoke Path

Use this section as the single release-governance owner for the Stage 9 package-manager child
`choose the minimum package-manager smoke path required for every candidate release`.

The `VJ Language C++ source-layer root cause` was checked first in `src/package/vjpm.cpp` and
ruled out as a fresh package-manager behavior defect for this child: the dedicated auxiliary-tool
owner already exposes the smallest shipped smoke-only surfaces needed for candidate-level package-
manager sanity, namely the built `vjpm` binary's direct-path `--version` identity line and direct-
path `--help` truth surface.

The current minimum candidate `vjpm` smoke path is exactly:

1. `zig build vjpm`
2. `$VJ_ARTIFACT_ROOT/bin/vjpm --version`
3. `$VJ_ARTIFACT_ROOT/bin/vjpm --help`

At Stage 9, this smoke path is intentionally narrow:

- `zig build vjpm` proves the dedicated auxiliary-tool binary still builds on the candidate commit
- `$VJ_ARTIFACT_ROOT/bin/vjpm --version` proves the built binary still reports the current release identity
- `$VJ_ARTIFACT_ROOT/bin/vjpm --help` proves the shipped command/help surface still exposes the current
  support tiers, no-public-registry decision, package-source contract, and not-shipped command
  boundary on the real CLI entrypoint
- this child does not widen into install/add/update end-to-end behavior reruns, frozen/lockfile
  contract proof; those remain separate Stage 9 package-manager children and owner lanes

The canonical checklist wiring for this smoke path is now explicit: rerun
`make check-release-vjpm-candidate-smoke` in `Canonical Pre-Tag Command Sequence` and in
`Release Procedure -> Step 5: Test Release Build` before the native-host `make release-validate`
lane.

This same owner lane closes the candidate-release checklist child
`rerun package-manager smoke on the candidate`; do not claim that child through broader
release-validation, lifecycle, or release-matrix reruns.

Run `make check-release-vjpm-candidate-smoke` after editing this section,
`docs/features/package-manager.md`, `docs/stages/stage9-product-release-todo.md`,
`docs/CONTRIBUTING.md`, or contributor-facing wording about the exact minimum candidate `vjpm`
smoke path.

## Canonical GA Package-Manager Smoke Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate `vjpm` smoke path remains archived on the same candidate commit`.

For the current Stage 9 GA launch gate, this child is closed only when the exact candidate `vjpm` smoke path still reruns on the same candidate commit, the already-closed product candidate child `rerun package-manager smoke on the candidate` remains explicit, and the GA launch gate records that same auxiliary-tool smoke lane instead of leaving package-manager smoke evidence implied across separate product and launch-gate notes.

The current GA package-manager smoke proof bundle is exactly:

1. `make check-release-vjpm-candidate-smoke`
2. `docs/stages/stage9-product-release-todo.md` child `rerun package-manager smoke on the candidate`

Treat `Stage 9 Minimum Candidate VJPM Smoke Path`, the canonical pre-tag command sequence, and the product candidate child `rerun package-manager smoke on the candidate` as the downstream prerequisite owners for that same candidate auxiliary-tool smoke lane. This aggregate lane closes only the exact GA launch-gate child `current candidate `vjpm` smoke path remains archived on the same candidate commit`; it does not replace the separate launch-gate children `release build(s)`, `install/onboarding validation`, or `one realistic non-trivial application flow`.

Treat `make check-release-ga-package-manager-smoke` as the focused combined proof for this GA child: it must rerun `make check-release-vjpm-candidate-smoke` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate `vjpm` smoke path remains archived on the same candidate commit.

Run `make check-release-ga-package-manager-smoke` after editing Stage 9 release-governance docs, candidate `vjpm` smoke wording, the product candidate smoke child, GA launch-gate package-manager smoke wording, or contributor-facing guidance about launch-gate auxiliary-tool smoke evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Install/Onboarding Candidate Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit`.

For the current Stage 9 GA launch gate, this child is closed only when the exact candidate public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` onboarding path still reruns on the same candidate commit, the already-closed product candidate child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` remains explicit, and the GA launch gate records that same public-bundle onboarding lane instead of leaving install/onboarding evidence implied across separate product and launch-gate notes.

The current GA install/onboarding proof bundle is exactly:

1. `make check-release-candidate-clean-machine-onboarding`
2. `docs/stages/stage9-product-release-todo.md` child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane`

Treat `Stage 9 Candidate Clean-Machine Onboarding Proof`, `Release Host Prerequisites`, and the product candidate child `public candidate proof stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` lane, not the repo-dev source-checkout helper lane` as the downstream prerequisite owners for that same candidate public-bundle onboarding lane. This aggregate lane closes only the exact GA launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit`; it does not replace the separate launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit` or the later launch-gate child `one realistic non-trivial application flow`.

Treat `make check-release-ga-install-onboarding` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-clean-machine-onboarding` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit.

Run `make check-release-ga-install-onboarding` after editing Stage 9 release-governance docs, candidate clean-machine onboarding wording, the product candidate onboarding child, GA launch-gate install/onboarding wording, or contributor-facing guidance about launch-gate onboarding evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Install/Onboarding Docs-Only Command Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit`.

For the current Stage 9 GA launch gate, this child is closed only when the exact docs-only prerequisite set and the exact docs-only command order for the public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` onboarding lane still remain archived on the same candidate commit, the already-closed product candidate child `record the exact docs-only commands and prerequisites used for that public candidate proof` remains explicit, and the GA launch gate records that same prerequisites-and-command-order lane instead of leaving it implied across separate product and release-governance notes.

The current GA docs-only prerequisite and command-order proof bundle is exactly:

1. `make check-release-candidate-clean-machine-onboarding`
2. `docs/stages/stage9-product-release-todo.md` child `record the exact docs-only commands and prerequisites used for that public candidate proof`

Treat `Stage 9 Candidate Clean-Machine Onboarding Proof`, `Release Host Prerequisites`, and the product candidate child `record the exact docs-only commands and prerequisites used for that public candidate proof` as the downstream prerequisite owners for that same candidate docs-only onboarding lane. This aggregate lane closes only the exact GA launch-gate child `current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit`; it does not replace the earlier launch-gate child `current candidate public unpacked-bundle onboarding path remains archived on the same candidate commit` or the later launch-gate child `one realistic non-trivial application flow`.

Treat `make check-release-ga-install-onboarding-command-order` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-clean-machine-onboarding` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate docs-only onboarding prerequisites and command order remain archived on the same candidate commit.

Run `make check-release-ga-install-onboarding-command-order` after editing Stage 9 release-governance docs, candidate clean-machine onboarding prerequisites, the product candidate onboarding command-order child, GA launch-gate install/onboarding wording, or contributor-facing guidance about launch-gate docs-only onboarding command evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Realistic Application Flow Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`.

For the current Stage 9 GA launch gate, this child is closed only when the exact realistic application proof still stays on `express/run_small_prod_app_cycle` under the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, the already-closed product candidate child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions` remains explicit, and the GA launch gate records that same candidate realistic-application lane instead of leaving it implied across separate product and release-governance notes.

The current GA realistic application proof bundle is exactly:

1. `make check-release-candidate-realistic-app-flow`
2. `docs/stages/stage9-product-release-todo.md` child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`

Treat `Stage 9 realistic application flow validation steps`, `Stage 9 realistic application flow observed result`, and the product candidate child `current candidate application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions` as the downstream prerequisite owners for that same GA realistic-application lane. This aggregate lane closes only the exact GA launch-gate child `current candidate realistic application proof stays on `express/run_small_prod_app_cycle` on the canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane, not `examples/**` or helper-only regressions`; it does not replace the later launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``.

Treat `make check-release-ga-realistic-app-flow` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-realistic-app-flow` and keep the checked product candidate child aligned before the GA launch gate may claim that the current candidate realistic application proof stays on the maintained candidate lane.

Run `make check-release-ga-realistic-app-flow` after editing Stage 9 release-governance docs, candidate realistic-application wording, the product candidate realistic-application child, GA launch-gate realistic-application wording, or contributor-facing guidance about launch-gate realistic-application evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Realistic Application Evidence Archive Proof

Use this block as the single release-governance owner for the Stage 9 GA launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``.

For the current Stage 9 GA launch gate, this child is closed only when the realistic application proof stays on the already-checked `express/run_small_prod_app_cycle` candidate lane, the same candidate archive still records the exact validation steps plus observed result for that flow in `docs/completed/stage9-release-candidate-evidence.md`, and the GA launch gate keeps that archive-record lane explicit instead of leaving it implied across the candidate archive and product queue.

The current GA realistic application archive proof bundle is exactly:

1. `make check-release-candidate-realistic-app-flow`
2. `make check-release-candidate-evidence-archive-contents`

Treat `Stage 9 realistic application flow validation steps`, `Stage 9 realistic application flow observed result`, `Realistic application flow validation log`, and `Canonical Candidate Evidence Archive Contents Proof` as the downstream prerequisite owners for that same GA archive-record lane. This aggregate lane closes only the exact GA launch-gate child `current candidate realistic application proof records the exact validation steps and observed result in `docs/completed/stage9-release-candidate-evidence.md``; it does not replace the earlier GA child that keeps the realistic application proof on the maintained candidate benchmark lane.

Treat `make check-release-ga-realistic-app-evidence-archive` as the focused combined proof for this GA child: it must rerun `make check-release-candidate-realistic-app-flow`, rerun `make check-release-candidate-evidence-archive-contents`, and keep the checked realistic-application archive record aligned before the GA launch gate may claim that the current candidate realistic application proof is archived explicitly enough for launch review.

Run `make check-release-ga-realistic-app-evidence-archive` after editing Stage 9 release-governance docs, realistic-application archive wording, `docs/completed/stage9-release-candidate-evidence.md`, GA launch-gate realistic-application wording, or contributor-facing guidance about realistic-application archive evidence so this child stays executable instead of spreading across prose-only owner lanes.

## Canonical GA Archive-Evidence Parent Proof

Use this block as the single release-governance owner for when the Stage 9 GA launch-gate parent `Run and archive evidence for:` is actually closed.

For the current Stage 9 GA launch gate, this parent is closed only when the current no-stress core-test archive lane, sanitizer lane, release-build lane, package-manager smoke lane, install/onboarding lanes, and realistic-application archive lane all stay green on the same candidate commit, and the launch gate records those archive-evidence children on one maintained proof path instead of leaving launch-review evidence implied across separate child notes.

The current GA archive-evidence parent proof bundle is exactly:

1. `make check-release-core-tests-no-retry-masking`
2. `make check-release-ga-sanitizer-tests`
3. `make check-release-ga-release-builds`
4. `make check-release-ga-package-manager-smoke`
5. `make check-release-ga-install-onboarding`
6. `make check-release-ga-install-onboarding-command-order`
7. `make check-release-ga-realistic-app-flow`
8. `make check-release-ga-realistic-app-evidence-archive`

Treat `Canonical Core-Test No-Retry/No-Rerun Proof`, `Canonical GA Sanitizer Evidence Proof`, `Canonical GA Release-Build Parent Proof`, `Canonical GA Package-Manager Smoke Proof`, `Canonical GA Install/Onboarding Candidate Proof`, `Canonical GA Install/Onboarding Docs-Only Command Proof`, `Canonical GA Realistic Application Flow Proof`, and `Canonical GA Realistic Application Evidence Archive Proof` as the downstream focused owners for those current-candidate archive-evidence lanes. This aggregate lane closes only the exact Stage 9 GA launch-gate parent `Run and archive evidence for:`; it does not replace the earlier still-open deferred repeat-run child `testApp.vj` no longer reproduces over 120 isolated runs after the local-debug suppression` or the later sibling GA release-governance parents.

Treat `make check-release-ga-archive-evidence` as the focused combined proof for this parent: it must rerun the eight GA archive-evidence child commands above on the same candidate commit before the launch gate may claim that `Run and archive evidence for:` is archived explicitly enough for the current candidate lane.

Run `make check-release-ga-archive-evidence` after editing Stage 9 release-governance docs, candidate archive-evidence wording, GA launch-gate archive-evidence wording, or contributor-facing guidance about how the launch-review archive-evidence children stay closed together on the same candidate lane.

## Stage 9 VJPM Local Path Source Behavior

Use this section as the single release-governance owner for the Stage 9 package-manager child
`document local path source behavior`.

The `VJ Language C++ source-layer root cause` was checked first in `src/package/package.cpp` and
ruled out as a fresh package-manager correctness defect for this child: the real owner install path
already only installs from staged `vj_packages/<name>/` content or the separate
`VJPM_REGISTRY=file://...` validation lane, and it already writes project-relative
`source = "vj_packages/<name>"` lockfile entries after install.

At Stage 9, the shipped local-path source rule is:

- the only shipped local-path package source is the staged project directory `vj_packages/<name>/`
- `vjpm install`, `vjpm add`, and `vjpm update` do not accept arbitrary `../pkg`, `./vendor/pkg`,
  absolute filesystem paths, or manifest-level path dependency syntax as a supported source lane
- when install succeeds, `vj.lock` records the installed project-relative source path
  `source = "vj_packages/<name>"` instead of preserving a host-local staging path
- this child does not define remote registry or private/authenticated source behavior; those remain
  separate Stage 9 package-manager children

Run `make check-release-vjpm-local-path-source` after editing `src/package/vjpm.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or contributor-facing wording
about the shipped local-path package-source contract.

## Stage 9 VJPM Remote Source Behavior

Use this section as the single release-governance owner for the Stage 9 package-manager child
`document remote source behavior`.

The `VJ Language C++ source-layer root cause` was checked first in `src/package/package.cpp` and
`include/vj/package.hpp`. The real shipped owner path already stays narrow: the `vjpm` CLI only
accepts `VJPM_REGISTRY=file://...`, and low-level registry declarations/comments do not promote
network registry transport into a shipped user-facing Stage 9 contract.

At Stage 9, the shipped remote-source rule is:

- the only shipped remote package source behavior is the focused `VJPM_REGISTRY=file://...`
  environment hook for a local file-backed registry
- `vjpm install`, `vjpm add`, and `vjpm update` may read from that configured file-backed source
  during focused validation
- non-`file://` registry URLs, including `https://...` and other network registry endpoints, are
  rejected by the shipped CLI instead of attempting a remote fetch
- this child does not define private/authenticated registry behavior; those expectations remain the
  next separate Stage 9 package-manager child

Run `make check-release-vjpm-remote-source` after editing `src/package/package.cpp`,
`src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or
contributor-facing wording about the shipped remote package-source contract.

## Stage 9 VJPM Private Source/Auth Expectations

Use this section as the single release-governance owner for the Stage 9 package-manager child
`document private source/auth expectations`.

The `VJ Language C++ source-layer root cause` was checked first in `include/vj/package.hpp` and
`src/package/vjpm.cpp`. The remaining blocker was a low-level wording mismatch, not a fresh
resolver/install defect: the shipped CLI already fails closed on private/authenticated registry
flows, but the registry-facing header still exposed future auth fields without one explicit owner
lane stating that those hooks are not a shipped Stage 9 user contract.

At Stage 9, private/authenticated package-source expectations are:

- the shipped `vjpm` CLI does not implement `login`, token bootstrap, credential prompts, or
  private-registry session recovery as a supported workflow
- `VJPM_REGISTRY` remains limited to `file://...` local registry paths for focused validation; it
  is not a shipped remote-auth or credential-based private-registry lane
- low-level fields such as `VJRegistryConfig.auth_token` remain future implementation hooks only
  until the real CLI dispatch and owner docs promote them together
- if a package flow depends on authenticated/private registry access, Stage 9 treats that flow as
  future work instead of pretending partial auth support exists

Run `make check-release-vjpm-private-source-auth` after editing `include/vj/package.hpp`,
`src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, or
contributor-facing wording about Stage 9 private/auth package-source expectations.

## Stage 9 VJPM First-Install Lockfile State

Use this section as the single release-governance owner for the Stage 9 package-manager child
`validate first install creates the expected lockfile state`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/package.cpp` and ruled out as a fresh correctness defect: the real first-install
owner path already creates `vj.lock` from the installed package graph. The remaining blocker was
that the product queue still lacked one dedicated real-CLI proof for the exact first-install
lockfile state it already claimed.

`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_cli_first_install_records_expected_lockfile_state)`
so the shipped `$VJ_ARTIFACT_ROOT/bin/vjpm install` path must prove the first-install lockfile contract end
to end on a clean temp project with a file-backed registry package graph.

At Stage 9, the expected first-install lockfile state is:

- a clean `vjpm install` writes `vj.lock` on the first successful install
- the saved lockfile records the actual installed direct and transitive package graph
- each saved `source` stays on the installed project-relative `vj_packages/<name>` path
- leaf packages still persist `dependencies = []` so the first-install graph is explicit at every node

Run `make check-release-vjpm-first-install-lockfile` after editing `src/package/package.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about the Stage 9 first-install `vj.lock` contract.

## Stage 9 VJPM Re-Install Lockfile Reuse

Use this section as the single release-governance owner for the Stage 9 package-manager child
`validate re-install reuses that lockfile state correctly`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/package.cpp` and the remaining defect was real: top-level reinstall already used
`vj.lock`, but transitive reinstall still fell back to the freshly reinstalled manifest
constraint instead of the locked version entry. `install_transitive_dependencies(...)` now
routes transitive reinstall through the same lock-aware constraint selection as the top-level
install lane, so plain `vjpm install` keeps the full locked graph stable instead of drifting on
transitive dependencies.

`tests/package/test_vjpm.cpp` now adds `TEST(vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state)`
so the shipped `$VJ_ARTIFACT_ROOT/bin/vjpm install` path must prove the plain reinstall lockfile contract
end to end on a temp project that starts from a real first install, then retries install after
the staged direct package and file-backed registry metadata have drifted.

At Stage 9, the expected plain reinstall lockfile-reuse state is:

- plain `vjpm install` reuses `vj.lock` as the reinstall baseline when it already exists
- the reinstall keeps the locked direct and transitive package graph instead of drifting
- the rewritten lockfile still records the same locked graph after a successful reinstall
- project-relative `source = "vj_packages/<name>"` paths remain stable across the reinstall

Run `make check-release-vjpm-reinstall-lockfile` after editing `src/package/package.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about the Stage 9 plain reinstall `vj.lock` contract.

## Stage 9 VJPM Frozen Lockfile Contract

Use this section as the single release-governance owner for the Stage 9 package-manager child
`define the expected `--frozen` behavior contract`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/package.cpp`, where the live blocker was real in the owner install path:
`vjpm install --frozen` already required an existing `vj.lock`, but it still accepted direct
manifest drift and resolved newly added packages outside the locked graph while leaving the
lockfile text unchanged. The owner frozen-install lane must fail closed before any install work
when the current direct install set no longer matches `vj.lock`.

The current required Stage 9 `--frozen` contract is:

- `vjpm install --frozen` requires an existing `vj.lock`
- every direct dependency that the current install mode would install must already have a matching
  direct lock entry in `vj.lock`
- if `vj.json` drifts outside that locked direct dependency set, `install --frozen` fails closed
  instead of resolving new packages from the manifest
- a failed frozen install leaves both `vj.lock` text and the installed package graph unchanged

The current focused proof owner for this contract is
`TEST(vjpm_install_frozen_cli_rejects_manifest_drift_outside_vj_lock)` in
`tests/package/test_vjpm.cpp`.

Run `make check-release-vjpm-frozen-contract` after editing `src/package/package.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about the Stage 9 `--frozen` contract.

## Stage 9 VJPM Frozen CI-Like Clean-Environment Proof

Use this section as the single release-governance owner for the Stage 9 package-manager child
`validate it in a CI-like clean environment`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/package.cpp` and ruled out as a fresh install defect: the owner frozen-install path
already honored the shipped lockfile contract, and the live `$VJ_ARTIFACT_ROOT/bin/vjpm` binary already
survived a real minimal-environment run. The remaining blocker was only missing dedicated proof
that the shipped CLI still closes the same install then frozen-reinstall lane when the shell is
reduced to CI-like ambient state instead of inheriting a full developer session.

The current required Stage 9 clean-environment proof is:

- `$VJ_ARTIFACT_ROOT/bin/vjpm install` succeeds with only a minimal CI-like environment plus `VJPM_REGISTRY=file://...`
- the follow-up `$VJ_ARTIFACT_ROOT/bin/vjpm install --frozen` succeeds in that same clean environment
- the second clean-environment run keeps `vj.lock` text unchanged
- the installed package graph remains present after the clean-environment frozen reinstall

The current focused proof owner for this contract is
`TEST(vjpm_install_frozen_cli_succeeds_in_ci_like_clean_environment)` in
`tests/package/test_vjpm.cpp`.

Run `make check-release-vjpm-frozen-clean-env` after editing `tests/package/test_vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about the Stage 9
clean-environment frozen-install proof lane.

## Stage 9 VJPM Stdlib Package API SemVer Compatibility

Use this section as the single release-governance owner for the Stage 9 package-manager child
`define semver rules for stdlib package API compatibility`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/vjpm.cpp` and `src/package/package.cpp` and ruled out as a fresh package-resolution
or install correctness defect: the real remaining gap was not another resolver/runtime bug, but
that the shipped package-manager owner surfaces still lacked one executable definition of what
counts as a stdlib package API compatibility break on the current Stage 9 line.

At Stage 9, stdlib package API compatibility is measured at the exported package boundary:

- public package names
- exported functions and exported types
- required package entrypoints that downstream packages import or invoke
- documented observable behavior that those exported APIs promise to callers

The current SemVer rule for that boundary is:

- `MAJOR`: breaking change to the exported stdlib package API boundary above
- `MINOR`: backward-compatible exported API addition
- `PATCH`: compatible behavior fix, implementation fix, or documentation clarification that keeps
  the exported API shape intact

This child does not own manifest schema evolution, lockfile schema evolution, or `vjpm` CLI flag /
exit-code / behavior compatibility. Those remain separate Stage 9 semver children and must not be
folded into this stdlib package API rule by implication.

The current focused proof owners for this contract are the shipped owner help surface in
`src/package/vjpm.cpp`, the package-manager reader docs in `docs/features/package-manager.md`, and
the focused checker `make check-release-vjpm-stdlib-package-api-semver`.

Run `make check-release-vjpm-stdlib-package-api-semver` after editing `src/package/vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about the Stage 9
stdlib package API SemVer rule.

## Stage 9 VJPM Manifest And Lockfile Schema SemVer Compatibility

Use this section as the single release-governance owner for the Stage 9 package-manager child
`define semver rules for manifest and lockfile schema evolution`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/vjpm.cpp` and `src/package/package.cpp`. The real remaining gap was not a fresh
resolver/install correctness defect: the shipped parser/writer already owned the current manifest
and lockfile schema, but the Stage 9 release lane still lacked one executable definition of what
counts as a schema-compatible versus schema-breaking change.

At Stage 9, manifest/lockfile schema compatibility is measured at the shipped on-disk
package-manager schema boundary:

- `vj.json` field names and field meanings used by the current CLI
- the object shapes for `dependencies`, `devDependencies`, and `scripts`
- the `vj.lock` top-level `lockfile_version`
- the current per-package lock entry fields `name`, `version`, `source`, `dependencies`, and
  optional `integrity`

The current SemVer rule for that boundary is:

- `MAJOR`: rename, remove, or change the meaning of those existing schema fields, or require a new
  manifest/lockfile shape that the current shipped parser/writer cannot read as the same contract
- `MINOR`: additive optional schema fields that older Stage 9 parsers safely ignore while the
  existing field meanings and accepted file shapes remain compatible
- `PATCH`: compatible parser/writer fixes, formatting normalization, or documentation
  clarification that preserve the accepted schema and field meanings above

This child does not own stdlib package API compatibility or `vjpm` CLI flag / exit-code /
behavior compatibility. Those remain separate Stage 9 semver children and must not be folded into
this schema rule by implication.

The current focused proof owners for this contract are the shipped owner help surface in
`src/package/vjpm.cpp`, the package-manager reader docs in `docs/features/package-manager.md`, and
the focused checker `make check-release-vjpm-manifest-lockfile-semver`.

Run `make check-release-vjpm-manifest-lockfile-semver` after editing `src/package/vjpm.cpp`,
`src/package/package.cpp`, `docs/features/package-manager.md`, this section, or contributor-facing
wording about the Stage 9 manifest/lockfile schema SemVer rule.

## Stage 9 VJPM CLI SemVer Contract

Use this section as the single release-governance owner for the Stage 9 package-manager child
`define semver rules for `vjpm` CLI flags, exit codes, and behavior changes`.

The `VJ Language C++ source-layer root cause` was checked first for this child in
`src/package/vjpm.cpp` and `tests/package/test_vjpm.cpp` and ruled out as a fresh package-manager
correctness defect: the shipped CLI already dispatched the current command/alias/flag surface, but
the Stage 9 release lane still lacked one executable definition of what counts as compatible versus
breaking `vjpm` CLI change on the current Beta/experimental tool surface.

At Stage 9, `vjpm` CLI compatibility is measured at the shipped command boundary:

- documented command names
- documented aliases and global flags
- success-vs-error exit code class
- documented observable behavior/output contracts for shipped `Beta` or `experimental` commands

The current SemVer rule for that boundary is:

- `MAJOR`: remove or rename a documented command, alias, or flag; invert success/failure exit
  code class; or break a documented command behavior/output contract without same-change demotion
- `MINOR`: add a backward-compatible command, alias, or flag, or extend documented output or
  behavior in a way that preserves existing success/error meaning
- `PATCH`: compatible fixes or wording clarifications that preserve documented flags, exit-code
  class, and observable command behavior

This child does not own stdlib package API compatibility or manifest/lockfile schema evolution.
Those remain separate Stage 9 semver children and must not be folded into this CLI rule by
implication.

The current focused proof owners for this contract are the shipped owner help surface in
`src/package/vjpm.cpp`, the focused real-binary CLI behavior proof
`TEST(vjpm_cli_semver_contract_preserves_help_version_and_exit_code_behavior)` in
`tests/package/test_vjpm.cpp`, the package-manager reader docs in `docs/features/package-manager.md`,
and the focused checker `make check-release-vjpm-cli-semver`.

Run `make check-release-vjpm-cli-semver` after editing `src/package/vjpm.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about the Stage 9 `vjpm` CLI SemVer rule.

## Stage 9 VJPM Lockfile/Reproducibility Closure Lane

Treat `make check-release-vjpm-lockfile-reproducibility` as the aggregate Stage 9 proof for
`aggregate owner maps first-install / re-install / frozen / CI-like reproducibility proofs plus
schema/CLI compatibility owners to the Stage 9 lockfile/reproducibility claim`.

The `VJ Language C++ source-layer root cause` was checked first again in `src/package/package.cpp`
and `src/package/vjpm.cpp` and ruled out because the maintained C++ package-manager lane already
owned all six focused lockfile/reproducibility sub-lanes. The remaining blocker for this
acceptance child was only missing aggregate release-governance ownership.

This closure lane must keep these focused owner checks green together before the package-manager
acceptance lane may treat lockfile/reproducibility behavior as verified:

- `make check-release-vjpm-first-install-lockfile`
- `make check-release-vjpm-reinstall-lockfile`
- `make check-release-vjpm-frozen-contract`
- `make check-release-vjpm-frozen-clean-env`
- `make check-release-vjpm-manifest-lockfile-semver`
- `make check-release-vjpm-cli-semver`

This closure lane is intentionally narrower than the adjacent package-manager lifecycle and
truth-surface acceptance lanes:

- command lifecycle proof ownership remains on `Stage 9 VJPM Core Lifecycle End-To-End Proof`
- package-source, placeholder, support-tier, and GA-truth wording remains on the package-manager
  truth-surface closure lane
- stdlib package API compatibility remains on its separate semver owner and is not folded into
  this lockfile/reproducibility claim

Run `make check-release-vjpm-lockfile-reproducibility` after editing `src/package/package.cpp`,
`src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this
section, `docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the
Stage 9 package-manager lockfile/reproducibility acceptance lane.

## Stage 9 VJPM Core Lifecycle End-To-End Proof

Use this section as the single release-governance owner for the Stage 9 package-manager acceptance
child `aggregate owner maps dedicated real-binary `init` / `install` / `add` / `remove` / `update`
/ `list` / `run` proofs to the Stage 9 lifecycle claim`.

The `VJ Language C++ source-layer root cause` was checked first again in `src/package/vjpm.cpp`
and `src/package/package.cpp` and ruled out because the maintained C++ auxiliary-tool lane already
owns the real package-lifecycle behavior surface on the shipped `$VJ_ARTIFACT_ROOT/bin/vjpm` entrypoint. The
remaining blocker for this acceptance lane was only missing aggregate proof ownership.

The Stage 9 core lifecycle claim is now closed by this exact dedicated real-binary proof set:

- `init`: `TEST(vjpm_init_cli_creates_manifest_with_defaults)` and
  `TEST(vjpm_init_cli_long_yes_option_creates_manifest_with_defaults)`
- `install`: `TEST(vjpm_install_cli_creates_lock_and_packages_dir)`,
  `TEST(vjpm_install_cli_alias_creates_lock)`,
  `TEST(vjpm_install_cli_honors_registry_env_for_focused_validation)`,
  `TEST(vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package)`,
  `TEST(vjpm_install_cli_uses_staged_local_package_without_registry)`,
  `TEST(vjpm_install_cli_runs_lifecycle_scripts_from_project_root)`, and
  `TEST(vjpm_install_cli_production_omits_dev_dependencies)`
- `add`: `TEST(vjpm_add_cli_rewrites_manifest_and_installs_dependency)`,
  `TEST(vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency)`, and
  `TEST(vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency)`
- `remove`: `TEST(vjpm_remove_cli_rewrites_manifest_dependencies)` and
  `TEST(vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies)`
- `update`: `TEST(vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project)` and
  `TEST(vjpm_update_cli_reinstalls_specific_package_from_constraint)`
- `list`: `TEST(vjpm_list_cli_reports_installed_package_manifests)` and
  `TEST(vjpm_list_cli_ls_alias_reports_installed_package_manifests)`
- `run`: `TEST(vjpm_run_cli_executes_named_script_from_project_root)`

This owner is intentionally narrower than the separate lockfile/reproducibility acceptance lane:

- first-install lockfile state, re-install lockfile reuse, frozen installs, and clean-environment
  reproducibility remain owned by their dedicated Stage 9 lockfile sections
- command-surface inventory, support tiers, smoke-only help/version coverage, and unshipped
  ecosystem wording remain owned by their separate truth-surface sections

Run `make check-release-vjpm-core-lifecycle` after editing `src/package/vjpm.cpp`,
`src/package/package.cpp`, `tests/package/test_vjpm.cpp`, this section,
`docs/stages/stage9-product-release-todo.md`, or contributor-facing wording about the Stage 9
package-manager core lifecycle claim.

## Package-Manager Truth-Surface Closure Lane

Treat `make check-release-vjpm-truth-surface` as the aggregate Stage 9 proof that package-manager docs describe only implemented or explicitly downgraded user-facing features.

This closure lane must keep `check-release-vjpm-command-surface`, `check-release-vjpm-support-tiers`, `check-release-vjpm-ga-decision`, `check-release-vjpm-local-path-source`, `check-release-vjpm-source-contract`, `check-release-vjpm-publish-classification`, `check-release-vjpm-search-info-classification`, `check-release-vjpm-outdated-audit-cache-classification`, `check-release-vjpm-remaining-ga-required-commands`, and `check-release-vjpm-unshipped-ecosystem` green together before the GA launch gate may treat the package-manager truth surface as closed.

Run `make check-release-vjpm-truth-surface` after editing `src/package/vjpm.cpp`, `include/vj/package.hpp`, `docs/features/package-manager.md`, `README.md`, `docs/guides/FAQ.md`, package-manager release wording, or contributor-facing package-manager claims so this Stage 9 truth surface stays executable instead of depending on scattered per-doc checks.

## Stage 9 VJPM Support Tiers

Use this section as the single release-governance owner for the Stage 9 package-manager child
`release support-tier inventory matches the shipped list/ls proof owners`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
the shipped `vjpm` help surface in `src/package/vjpm.cpp` already exposed the current Beta versus
experimental command split, and the dedicated CLI behavior proofs in `tests/package/test_vjpm.cpp`
already covered both `vjpm list` and `vjpm ls`. The remaining blocker was only stale support-tier
inventory truth in the maintained owner lane.

No current `vjpm` command is GA; the shipped command surface remains `Beta` / `experimental` only
until the broader package-manager truth, lifecycle, and reproducibility lanes close.

| Command | Tier | Current Stage 9 basis |
| --- | --- | --- |
| `init` | `Beta` | Dedicated CLI end-to-end tests cover `vjpm init -y` and `vjpm init --yes` manifest creation/defaults in `tests/package/test_vjpm.cpp`; still not promoted to GA because clean-machine package lifecycle proof is incomplete. |
| `install` / `i` | `Beta` | Dedicated CLI tests cover no-dependency install, `--production` omitting `devDependencies`, and lockfile creation, with explicit Stage 9 lockfile semantics: graph-level reinstall fidelity and explicit `--frozen` behavior are documented below. |
| `add` | `Beta` | Dedicated CLI end-to-end tests now cover `vjpm add`, `vjpm add -D`, and `vjpm add --dev` rewriting `vj.json` and installing the requested package through the real `vjpm` binary; the broader GA lifecycle/install story is still open. |
| `remove` / `rm` | `Beta` | Dedicated CLI end-to-end tests cover shipped dependency removal and manifest rewrite through both `vjpm remove` and `vjpm rm`; the broader GA lifecycle/install story is still open. |
| `list` / `ls` | `Beta` | Dedicated CLI end-to-end tests cover both `vjpm list` and `vjpm ls` reading installed package manifests from `vj_packages/`; broader package-manager GA scope remains open. |
| `update` | `experimental` | Dedicated CLI end-to-end tests now cover reinstalling a claimed package through `vjpm update <package>`, and the lockfile/reproducibility behavior is explicit for reinstall baselines and drift checks. |
| `run` | `experimental` | Dedicated CLI end-to-end tests cover `vjpm run <script>` dispatch from the project root; it remains experimental because broader lifecycle/script-contract promotion is still open. |
| `outdated` | `experimental` | Dedicated CLI end-to-end tests cover the current no-dependency reporting lane; broader registry-metadata freshness claims remain out of scope. |
| `audit` | `experimental` | Dedicated CLI end-to-end tests cover the current clean local audit-report lane; the broader vulnerability/registry security story remains provisional. |
| `cache clean` | `experimental` | Dedicated CLI end-to-end tests cover cache-directory cleanup behavior; the command remains an experimental maintenance helper outside the GA package lifecycle. |

Run `make check-release-vjpm-support-tiers` after editing `src/package/vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about the current
Stage 9 `vjpm` command tiers.

## Implemented VJPM Commands With Behavior-Test Coverage

Use this section as the single release-governance owner for the Stage 9 package-manager child
`inventory documented commands that already have implementation plus behavior tests`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
the shipped `vjpm` command dispatch in `src/package/vjpm.cpp` and the dedicated CLI behavior
tests in `tests/package/test_vjpm.cpp` already existed, but the release/package docs did not yet
inventory that proven command set together.

The current documented `vjpm` commands that already have both real implementation and dedicated
behavior-test coverage are:

| Command | Current behavior-test coverage |
| --- | --- |
| `init` | `vjpm_init_cli_creates_manifest_with_defaults`, `vjpm_init_cli_long_yes_option_creates_manifest_with_defaults` |
| `install` / `i` | `vjpm_install_cli_creates_lock_and_packages_dir`, `vjpm_install_cli_alias_creates_lock`, `vjpm_install_cli_first_install_records_expected_lockfile_state`, `vjpm_install_cli_reinstalls_locked_version_from_vj_lock`, `vjpm_install_cli_plain_reinstall_reuses_existing_lockfile_state`, `vjpm_install_cli_honors_registry_env_for_focused_validation`, `vjpm_install_cli_without_registry_fails_closed_instead_of_creating_placeholder_package`, `vjpm_install_cli_uses_staged_local_package_without_registry`, `vjpm_install_cli_runs_lifecycle_scripts_from_project_root`, `vjpm_install_cli_production_omits_dev_dependencies`, `vjpm_install_cli_rejects_non_file_registry_env`, `vjpm_install_frozen_cli_requires_existing_lockfile` |
| `add` | `vjpm_add_cli_rewrites_manifest_and_installs_dependency`, `vjpm_add_dev_cli_rewrites_manifest_and_installs_dev_dependency`, `vjpm_add_dev_cli_long_option_rewrites_manifest_and_installs_dev_dependency` |
| `remove` / `rm` | `vjpm_remove_cli_rewrites_manifest_dependencies`, `vjpm_remove_cli_rm_alias_rewrites_manifest_dependencies` |
| `update` | `vjpm_install_and_update_cli_refresh_from_registry_env_on_clean_project`, `vjpm_update_cli_reinstalls_specific_package_from_constraint` |
| `list` / `ls` | `vjpm_list_cli_reports_installed_package_manifests`, `vjpm_list_cli_ls_alias_reports_installed_package_manifests` |
| `run` | `vjpm_run_cli_executes_named_script_from_project_root` |
| `outdated` | `vjpm_outdated_cli_reports_no_dependencies_for_empty_manifest` |
| `audit` | `vjpm_audit_cli_reports_clean_audit_state_for_installed_package` |
| `cache clean` | `vjpm_cache_clean_cli_cleans_project_cache_directory` |

Keep this inventory aligned with the command-tier owner in `docs/features/package-manager.md`
and the real CLI tests in `tests/package/test_vjpm.cpp`; do not let implemented commands drift
back into prose-only claims about being merely present or merely smoke-covered when dedicated
behavior assertions already exist.

Run `make check-release-vjpm-command-coverage-inventory` after editing
`src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`,
this section, or contributor-facing wording about which documented `vjpm` commands already have
behavior-test coverage.

## Documented VJPM Help/Version Surfaces With Smoke-Level Coverage

Use this section as the single release-governance owner for the Stage 9 package-manager child
`help/version smoke-coverage inventory stays aligned with the current completed Stage 9 queue state`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
the shipped `vjpm` auxiliary-tool entrypoint in `src/package/vjpm.cpp` already dispatches
`help`, `--help`, `-h`, `--version`, and `-v`, while the remaining gap was only that release
docs did not yet inventory which of those documented user-facing surfaces still stop at smoke
or identity proof instead of dedicated command-behavior assertions.

The adjacent Stage 9 package-manager inventory lanes for implemented command coverage and shipped
support tiers are already closed on their own proof owners. This remaining inventory is only for
documented `vjpm` help/version surfaces that still stop at smoke-level proof:

| Surface | Current smoke-level proof owner | Why this is not command-behavior coverage |
| --- | --- | --- |
| `help`, `--help`, `-h` | `TEST(vjpm_help_examples_match_manual_stage9_source_contract)` and `TEST(vjpm_package_doc_examples_match_manual_stage9_source_contract)` in `tests/package/test_vjpm.cpp` | These lanes keep the help text and package-doc wording synchronized with the shipped CLI contract, but they do not exercise deeper package-manager lifecycle behavior beyond the help/manual-source truth surface. |
| `--version`, `-v` | `make check-release-aux-tool-version-identity` | This lane proves only the built `vjpm` release identity line from `include/vj/version.hpp`; it does not exercise package-manager command behavior beyond version output. |

Keep this inventory aligned with the command-tier owner in `docs/features/package-manager.md`,
the help/doc-sync tests in `tests/package/test_vjpm.cpp`, and the auxiliary-tool version-identity
lane. Do not let this smoke-only section drift backward into command-behavior or support-tier
claims that are already closed on their separate proof lanes, and do not promote these surfaces
into behavior-test inventory until they actually gain dedicated command-behavior assertions.

Run `make check-release-vjpm-smoke-coverage-inventory` after editing `src/package/vjpm.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about which documented `vjpm` help/version surfaces remain
smoke-covered only.

## Documented VJPM Aliases/Option Variants Still Lacking Dedicated Behavior Assertions

Use this section as the single release-governance owner for the Stage 9 package-manager child
`inventory documented aliases and option variants that exist but still lack dedicated behavior assertions`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
the shipped `vjpm` auxiliary-tool entrypoint in `src/package/vjpm.cpp` already dispatches the
documented command aliases and options below, while the remaining gap was only that release docs
did not yet inventory which of those documented variants still stop at dispatch-level proof or
neighboring-command assertions instead of dedicated variant-specific behavior tests.

The currently documented variants that already do have dedicated behavior assertions and are
therefore not part of this gap inventory are `i`, `ls`, `-D`, `--dev`, `rm`, `-y`, `--yes`, `--production`, and `--frozen`.

There are currently no remaining documented `vjpm` aliases/options that exist on the shipped
Stage 9 CLI surface while still lacking dedicated behavior assertions.

Keep this inventory aligned with `docs/features/package-manager.md`, the real CLI dispatch in
`src/package/vjpm.cpp`, and the current `tests/package/test_vjpm.cpp` proof owners; do not let
dispatch-covered variants drift into the behavior-test inventory until they actually gain
dedicated variant assertions.

Run `make check-release-vjpm-alias-option-inventory` after editing `src/package/vjpm.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about which documented `vjpm` aliases/options still lack dedicated
behavior assertions.

## Documented VJPM Commands Still Placeholder or Absent

Use this section as the single release-governance owner for the Stage 9 package-manager child
`inventory documented commands that are still placeholders or absent`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
the shipped `vjpm` auxiliary-tool entrypoint in `src/package/vjpm.cpp` already makes the current
absence boundary explicit through its `Registry/public-package surfaces still not shipped at Stage 9`
help inventory, while the remaining
gap was only that release/package docs did not yet inventory which documented command names still
remain placeholder-only or absent on the real CLI surface.

The current documented `vjpm` commands/surfaces that are still placeholders or absent are:

| Documented command or surface | Current real owner | Current Stage 9 status |
| --- | --- | --- |
| `publish` | focused `src/package/vjpm.cpp` file-backed dispatch plus `docs/project/RELEASE.md#stage-9-vjpm-registry-e2e-validation-split` | Beta-only placeholder for public package distribution: the shipped CLI only dispatches `publish` on the focused `VJPM_REGISTRY=file://...` validation lane, not as a shipped public-registry onboarding flow. |
| `search` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; no public `vjpm search` dispatch exists yet. |
| `info` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; no public `vjpm info` dispatch exists yet. |
| `login` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-truth-surface` | Placeholder/absent on the shipped CLI; authenticated registry login is not a current Stage 9 CLI contract. |
| `config` | `src/package/vjpm.cpp` not-shipped list plus the focused `VJPM_REGISTRY=file://...` environment contract | Placeholder/absent on the shipped CLI; registry configuration remains environment-only for focused validation. |
| Global package installation via `-g` / `--global` | `src/package/vjpm.cpp` not-shipped list plus `docs/project/RELEASE.md#package-manager-install-mode-decision` | Placeholder/absent on the shipped CLI; package-manager-based public installation remains out of scope. |

Keep this inventory aligned with `docs/features/package-manager.md`, the shipped `vjpm --help`
surface in `src/package/vjpm.cpp`, and the current package-manager truth-surface governance lanes;
do not let placeholder/absent names drift into the shipped command inventory until the real CLI
dispatch, support tier, and focused behavior proof all land together.

Run `make check-release-vjpm-placeholder-inventory` after editing `src/package/vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about which
documented `vjpm` commands still remain placeholder-only or absent.

## Stage 9 VJPM Inventory Truth Closure Lane

Use this section as the single release-governance owner for the Stage 9 package-manager parent
`inventory documented commands that exist but only have non-crash or smoke-level coverage`.

The `VJ Language C++ source-layer root cause` was checked first for this parent and ruled out:
the shipped `vjpm` auxiliary-tool entrypoint in `src/package/vjpm.cpp` already kept the
implemented-command inventory, help/version smoke-only inventory, alias/option gap inventory,
and placeholder/absent inventory real on the maintained C++ package-manager lane, while the
remaining blocker was only that Stage 9 still lacked one aggregate proof lane tying those
inventory owners together.

This parent is closed only when all of these adjacent inventory owners stay green together on the
same maintained proof lane:

1. `make check-release-vjpm-command-coverage-inventory`
2. `make check-release-vjpm-smoke-coverage-inventory`
3. `make check-release-vjpm-alias-option-inventory`
4. `make check-release-vjpm-placeholder-inventory`

Treat `Implemented VJPM Commands With Behavior-Test Coverage`,
`Documented VJPM Help/Version Surfaces With Smoke-Level Coverage`,
`Documented VJPM Aliases/Option Variants Still Lacking Dedicated Behavior Assertions`, and
`Documented VJPM Commands Still Placeholder or Absent` as the downstream focused owners for those
four inventory lanes. This aggregate proof closes only the Stage 9 parent inventory item itself;
it does not replace the child-specific command, smoke-only, alias-gap, or placeholder/absence
owners.

Run `make check-release-vjpm-inventory-truth` after editing `src/package/vjpm.cpp`,
`tests/package/test_vjpm.cpp`, `docs/features/package-manager.md`, this section, or
contributor-facing wording about how the documented `vjpm` command inventories stay aligned with
the shipped Stage 9 CLI surface.

## Stage 9 `vjpm publish` Classification

Use this section as the single release-governance owner for the Stage 9 package-manager child
`classify `publish``.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
`src/package/vjpm.cpp` already dispatches `publish` on the focused file-backed validation lane, so
the remaining gap was the exact support-tier classification for public package-distribution claims.

At Stage 9, `publish` is classified as a `Beta-only placeholder` for public package distribution:
the real `vjpm publish` CLI dispatch now exists for the focused `VJPM_REGISTRY=file://...`
validation lane, but it must not be presented as a shipped `experimental` command, a `GA` feature,
or the default onboarding path until one shipped public package-distribution lane and its behavior
proof land together on the same owner lane. An npm-style distribution lane is acceptable transition
scope; a VJ-owned public registry remains later ecosystem work.

Run `make check-release-vjpm-publish-classification` after editing `src/package/vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about the Stage 9
classification of `publish`.

## Stage 9 `vjpm search` / `info` Classification

Use this section as the single release-governance owner for the Stage 9 package-manager child
`classify `search` / `info``.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
`src/package/vjpm.cpp` already makes the dedicated auxiliary-tool boundary explicit by not
dispatching any public `search` or `info` command, so the remaining gap was the exact support-tier
classification for those documented-but-unshipped names.

At Stage 9, `search` and `info` are classified as `Beta-only placeholders`: they are not shipped
CLI commands, they have no public `vjpm search` or `vjpm info` dispatch, and they must not be
presented as `experimental`, `GA`, or as supported package-discovery onboarding paths until a
VJ-owned public registry, real CLI dispatch, and focused behavior proof land together on the same
owner lane.

Run `make check-release-vjpm-search-info-classification` after editing `src/package/vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about the Stage 9
classification of `search` / `info`.

## Stage 9 `vjpm outdated` / `audit` / `cache clean` Classification

Use this section as the single release-governance owner for the Stage 9 package-manager child
`classify `outdated` / `audit` / `cache``.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
`src/package/vjpm.cpp` already dispatches `outdated`, `audit`, and `cache clean`, while
`tests/package/test_vjpm.cpp` already proves each command on the real auxiliary-tool binary. The
remaining gap was only that this shipped-command classification had no dedicated owner lane yet.

At Stage 9, `outdated`, `audit`, and `cache clean` are classified as shipped `experimental`
commands: they are not placeholders, they do have public CLI dispatch today, and they must not be
presented as `GA` package-manager features until registry freshness, vulnerability-data, and
cache-policy guarantees land with broader focused release proof on the same owner lane.

Run `make check-release-vjpm-outdated-audit-cache-classification` after editing
`src/package/vjpm.cpp`, `docs/features/package-manager.md`, this section, or contributor-facing
wording about the Stage 9 classification of `outdated` / `audit` / `cache`.

## Remaining VJPM Commands Required Before First GA

Use this section as the single release-governance owner for the Stage 9 package-manager child
`record the exact remaining `vjpm` command implementations, if any, that are still required before first GA`.

The `VJ Language C++ source-layer root cause` was checked first for this child and ruled out:
the shipped `vjpm` auxiliary-tool entrypoint in `src/package/vjpm.cpp` already exposes the current
implemented command surface plus the current not-shipped boundary, and the no-public-registry GA
decision already keeps public onboarding off the package-manager lane. The remaining blocker was
only that Stage 9 had no single owner stating whether any extra `vjpm` command dispatch still had
to land before first GA.

The current Stage 9 remaining GA-required `vjpm` command set is empty.

This decision stays valid only while all of the following remain true together:

- public onboarding stays on the unpacked release bundle `bin/vj` or `bin/vj.exe` path
- package-manager-based public distribution stays off the default onboarding lane until one shipped public package-distribution lane is explicitly owned and verified
- documented-but-unshipped `publish`, `search`, `info`, `login`, `config`, and `-g` / `--global`
  remain explicit future work instead of implied shipped behavior
- shipped Stage 9 `vjpm` commands keep advancing through their separate truth, lifecycle, lockfile,
  and reproducibility proof lanes instead of being mistaken for missing dispatch work

Do not reinterpret this owner as a blanket `vjpm is GA` claim. It closes only the narrower
question of whether another `vjpm` command implementation must land before the current first-GA
release scope can proceed.

Run `make check-release-vjpm-remaining-ga-required-commands` after editing `src/package/vjpm.cpp`,
`docs/features/package-manager.md`, this section, or contributor-facing wording about whether any
additional `vjpm` command implementation is still required before first GA.

## Install-Mode Uninstall Steps

At Stage 9, uninstall/removal instructions must stay aligned with the current install-mode decisions instead of implying a broader installer or package-manager contract.

No current supported Stage 9 install mode needs a standalone uninstall script: the public unpack-and-run lane owns only the extracted `<release-identity>/` bundle root, and each repo-dev helper lane owns only the single `vj` PATH entry it created from this checkout.

For the supported public unpack-and-run lane, uninstall by deleting the extracted `<release-identity>/` bundle root; no files outside that bundle are part of the supported public install contract.

For the repo-dev local-user helper lane, uninstall by removing `~/.local/bin/vj` only when that path was created from this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`; this is source-checkout helper cleanup, not public release uninstall proof.

For the repo-dev system helper lane, uninstall by removing `/usr/local/bin/vj` only when that path was created from this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`; this is source-checkout helper cleanup, not public release uninstall proof.

Package-manager uninstall steps remain unsupported in Stage 9 because package-manager distribution itself is out of scope for the current public release contract.

If a future install mode writes broader owned state than that bundle root or single helper path, the same change must add its uninstall owner, uninstall commands or script, and focused verification before claiming support.

Run `make check-release-uninstall-steps` after editing this section, install-mode docs, repo-dev install helpers, or contributor-facing uninstall wording so Stage 9 removal guidance stays aligned with the current install contract.

## Upgrade Replacement Safety Policy

At Stage 9, upgrade/replacement semantics must stay inside the install mode that already owns the existing path instead of silently deleting unrelated binaries or broadening the supported public install contract.

For the supported public unpack-and-run lane, upgrade by unpacking the newer `vj-<version>-<target>` archive into its own `<release-identity>/` bundle root and then using that new `bin/vj` or `bin/vj.exe` path; do not treat Stage 9 public upgrade as an in-place overwrite of an older bundle root.

For the repo-dev helper lanes, in-place replacement of `~/.local/bin/vj` or `/usr/local/bin/vj` is supported only when that existing path is already the symlink owned by this checkout's helper and already points to this checkout-built `$VJ_ARTIFACT_ROOT/bin/vj`.

If a repo-dev helper finds an existing non-symlink `vj` binary or a symlink that points anywhere else, it must fail closed and require manual inspection/removal instead of silently deleting that path while claiming a safe upgrade.

Treat unknown existing PATH entries as incompatible leftovers until a later install-mode change explicitly adds broader detection/cleanup ownership and focused verification for them.

Run `make check-release-upgrade-replacement` after editing this section, repo-dev install helpers, install-mode upgrade wording, or contributor-facing replacement claims so Stage 9 safe replacement semantics stay exact.

## Incompatible Prerelease Leftover Detection And Cleanup

At Stage 9, incompatible prerelease leftovers must be detected by install-mode ownership first instead of by best-effort deletion heuristics.

For the supported public unpack-and-run lane, treat any older extracted `vj-<version>-<target>/` or equivalent `<release-identity>/` bundle root beside the currently selected bundle as a prerelease leftover owned only by that older bundle root. Cleanup is manual bundle-root deletion, and it must not mutate any unrelated PATH entry or file outside the older bundle root.

For the repo-dev helper lanes, treat `~/.local/bin/vj` or `/usr/local/bin/vj` as helper-owned only when that path is the symlink created by this checkout and already resolves to this checkout's `$VJ_ARTIFACT_ROOT/bin/vj`. Any standalone binary, any symlink to a different target, or any leftover from another checkout/version is an incompatible prerelease leftover that must fail closed for manual inspection/removal instead of being auto-cleaned by the helper.

Treat package-manager installs, foreign PATH shims, copied standalone binaries outside the current bundle root, and leftovers whose owner cannot be proven from the current Stage 9 install contract as incompatible prerelease leftovers outside supported automatic cleanup scope.

If a future install mode wants broader leftover detection or cleanup, the same change must add the exact leftover classes, owning paths, cleanup command or script, rollback/downgrade expectations, and focused verification before claiming that broader cleanup support.

Run `make check-release-prerelease-leftovers` after editing this section, repo-dev install helpers, install-mode cleanup wording, or contributor-facing prerelease-upgrade claims so incompatible-leftover handling stays explicit.

## Prior Prerelease Upgrade Proof Baseline

At Stage 9, the first required prior-prerelease upgrade proof baseline for the current release family is `v0.2.0-beta.1`.

Treat `v0.2.0-beta.1` as the minimum prior prerelease identity that the first supported upgrade proof must start from before broader prerelease upgrade matrices are claimed.

Do not substitute older alpha examples, floating `latest prerelease` wording, repo-dev helper installs, or unpacked stable bundle-to-stable bundle swaps for this first baseline unless the same change updates this section, the contributor guidance, and the focused checker.

The next upgrade-proof child must record the exact observed behavior when moving from an unpacked `vj-v0.2.0-beta.1-<target>/` bundle root to the newer `<release-identity>/` bundle root, including any manual leftover cleanup or migration notes required by that path.

Run `make check-release-upgrade-baseline` after editing this section, prerelease-upgrade docs, or contributor-facing baseline wording so the first supported upgrade proof always starts from one explicit prerelease identity.

## Observed Prior Prerelease Upgrade Behavior And Migration Notes

For the first supported prerelease-upgrade proof lane, the observed move from `vj-v0.2.0-beta.1-<target>/` to the newer `<release-identity>/` bundle root is selection of a new unpacked bundle root, not in-place mutation of the older prerelease bundle.

After the newer archive is unpacked, the supported executable becomes `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` only when the user intentionally switches to that new bundle path.

The older `vj-v0.2.0-beta.1-<target>/` bundle root remains untouched and still runnable until the user manually deletes that older bundle root as prerelease-leftover cleanup.

No supported step in this first public upgrade proof mutates PATH, rewrites files inside the older bundle root, or reuses the repo-dev helper lane as part of the public unpack-and-run upgrade contract.

Required migration note for this lane: update any launch script, shell alias, service unit, deployment manifest, or manual command that still points at `vj-v0.2.0-beta.1-<target>/bin/vj[.exe]` so it points at the newer `<release-identity>/bin/vj[.exe]` path before calling the upgrade complete.

Required leftover note for this lane: once the newer bundle path is verified, delete `vj-v0.2.0-beta.1-<target>/` manually if that older prerelease bundle is no longer needed.

Treat this section together with `Prior Prerelease Upgrade Proof Baseline`, `Upgrade Replacement Safety Policy`, and `Incompatible Prerelease Leftover Detection And Cleanup` as the canonical owner for the first observed prerelease-upgrade behavior and migration-note contract.

Run `make check-release-upgrade-observation` after editing this section, prerelease-upgrade wording, leftover/migration-note claims, or contributor-facing upgrade observations so the first observed upgrade lane stays exact.

## Prior Prerelease Upgrade-Pair Readiness

Executable prior-prerelease upgrade proof now has a real older-to-newer pair available because the checked-in current release identity has advanced beyond the baseline prerelease `v0.2.0-beta.1`.

`VERSION` and `include/vj/version.hpp` now define `v1.0.0-beta.1`, so the first focused prior-prerelease upgrade lane now has a real older-to-newer pair available: `v0.2.0-beta.1` -> `v1.0.0-beta.1`.

The remaining executable child for this lane is therefore not another migration-note rewrite or another version bump: it is recording one focused unpacked-bundle upgrade proof from the older prerelease bundle root `vj-v0.2.0-beta.1-<target>/` to the newer `<release-identity>/` bundle root.

Run `make check-release-upgrade-pair-readiness` after editing this section, prerelease-upgrade closure wording, or contributor-facing claims about tested prior-prerelease upgrades so the first real older-to-newer proof boundary stays explicit.

## Focused Prior Prerelease Upgrade Proof

The canonical first older-to-newer prerelease upgrade proof lane is `make release-upgrade-validate`.

Treat `scripts/build/tooling/release_upgrade_validate.sh` plus `make release-upgrade-validate` as the canonical owner for this focused proof lane: the script must stage the older baseline bundle root `vj-v0.2.0-beta.1-<target>/`, stage the newer `<release-identity>/` bundle root beside it, prove the older bundle remains runnable after the newer unpack, rewrite one launcher path from the older bundle to the newer bundle, and only then remove the older bundle root as manual leftover cleanup while keeping the newer bundle runnable.

This focused proof lane is intentionally narrower than the broader native-host `make release-validate` lane: it proves the first supported older-to-newer prerelease bundle transition and its required migration/leftover notes, not the whole release-matrix or checksum/archive publication surface.

Run `make check-release-upgrade-proof` after editing this section, `scripts/build/tooling/release_upgrade_validate.sh`, the `make release-upgrade-validate` entrypoint, or contributor-facing claims about tested older-to-newer prerelease upgrades so the first executable upgrade proof stays tied to one exact script and command order.

## Rollback And Downgrade Support Decision

At Stage 9, rollback/downgrade from a newer unpacked public release bundle to an older prerelease or stable bundle is not yet a supported public contract.

The current public install/upgrade contract supports selecting a newer `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` bundle path and manually cleaning up older bundle roots later; it does not yet support a documented reverse move as a verified rollback lane.

Do not describe deleting the newer bundle, repointing PATH, reviving an older bundle path, or reusing repo-dev helper symlinks as a supported rollback/downgrade proof lane in Stage 9.

If a user must return to an older bundle today, treat that as manual unsupported recovery outside the current public release contract, not as supported rollback evidence.

For that unsupported manual recovery case, treat user-authored project files and any older unpacked bundle root that the user already kept as preserved only by virtue of not being touched yet; Stage 9 does not add a rollback tool, rollback script, or supported reverse transition that recreates them.

Treat launch-path selections, PATH entries, shell aliases, service units, deployment manifests, helper-owned symlinks, and any other config that still points at the newer bundle as not preserved by a supported rollback lane: if a user edits those back manually, that is unsupported recovery work outside the current contract, not preserved rollback state.

Treat package-manager state as not preserved or restored by rollback because package-manager distribution is out of scope for the current Stage 9 public install contract; no supported rollback lane may claim Homebrew/apt/winget/Chocolatey/Scoop/vjpm package downgrade or package-state recovery.

Do not claim rollback/downgrade support until the same change adds the exact supported version pair, owning bundle/path transition, preserved versus discarded state rules, user-facing commands, and focused verification for that rollback lane.

Treat this section together with `Prior Prerelease Upgrade Proof Baseline`, `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Upgrade Replacement Safety Policy`, and `Incompatible Prerelease Leftover Detection And Cleanup` as the canonical owner for the current Stage 9 rollback/downgrade decision.

Run `make check-release-rollback-policy` after editing this section, upgrade/rollback wording, install-mode state-transition claims, or contributor-facing rollback guidance so Stage 9 rollback support does not drift ahead of evidence.

Run `make check-release-rollback-state` after editing this section, preserved/discarded rollback-state wording, package-manager rollback claims, or contributor-facing rollback-state guidance so the unsupported rollback state boundary stays exact.

## Rollback Expectations Closure Lane

At Stage 9, treat `Validate downgrade / rollback expectations or explicitly declare them unsupported` as closed only when one focused proof lane keeps the rollback/downgrade support decision and the unsupported rollback-state boundary green together.

The aggregate rollback-expectations lane is `make check-release-rollback-expectations`.

That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat rollback/downgrade expectations as closed:

- `make check-release-rollback-policy`
- `make check-release-rollback-state`

Treat this section together with `Rollback And Downgrade Support Decision` as the canonical owner for the Stage 9 product parent `Validate downgrade / rollback expectations or explicitly declare them unsupported`.

Run `make check-release-rollback-expectations` after editing rollback/downgrade docs, preserved/discarded rollback-state wording, install-mode state-transition claims, `scripts/build/tooling/release_validate.sh`, or contributor-facing rollback guidance so this Stage 9 parent stays executable instead of depending on scattered child checks.

## Prior Prerelease Upgrade Closure Lane

At Stage 9, treat `Validate upgrade from prior prerelease versions` as closed only when one focused proof lane keeps the baseline selection, observed migration notes, checked-in newer release identity, and the first older-to-newer upgrade proof green together.

The aggregate prior-prerelease upgrade lane is `make check-release-prior-prerelease-upgrade`.

That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat prior-prerelease upgrade validation as closed:

- `make check-release-upgrade-baseline`
- `make check-release-upgrade-observation`
- `make check-release-upgrade-pair-readiness`
- `make check-release-upgrade-proof`

Treat this section together with `Prior Prerelease Upgrade Proof Baseline`, `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Prior Prerelease Upgrade-Pair Readiness`, and `Focused Prior Prerelease Upgrade Proof` as the canonical owner for the Stage 9 product parent `Validate upgrade from prior prerelease versions`.

Run `make check-release-prior-prerelease-upgrade` after editing prerelease-upgrade docs, upgrade proof wording, `scripts/build/tooling/release_upgrade_validate.sh`, or contributor-facing claims about validated older-to-newer prerelease upgrades so this Stage 9 parent stays executable instead of depending on scattered child checks.

## Upgrade Path Closure Lane

At Stage 9, treat `upgrade path is documented and tested` as closed only when one focused proof lane keeps replacement safety, incompatible-leftover handling, prerelease baseline selection, observed migration notes, upgrade-pair readiness, focused older-to-newer proof, and rollback/downgrade scope green together.

The aggregate upgrade-path lane is `make check-release-upgrade-path`.

That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat upgrade documentation and testing as closed:

- `make check-release-upgrade-replacement`
- `make check-release-prerelease-leftovers`
- `make check-release-upgrade-baseline`
- `make check-release-upgrade-observation`
- `make check-release-upgrade-pair-readiness`
- `make check-release-upgrade-proof`
- `make check-release-rollback-policy`
- `make check-release-rollback-state`

Treat this section together with `Upgrade Replacement Safety Policy`, `Incompatible Prerelease Leftover Detection And Cleanup`, `Prior Prerelease Upgrade Proof Baseline`, `Observed Prior Prerelease Upgrade Behavior And Migration Notes`, `Prior Prerelease Upgrade-Pair Readiness`, `Focused Prior Prerelease Upgrade Proof`, and `Rollback And Downgrade Support Decision` as the canonical owner for the Stage 9 upgrade-path acceptance lane.

Run `make check-release-upgrade-path` after editing upgrade/rollback docs, prerelease-upgrade wording, leftover or migration-note claims, `scripts/build/tooling/release_upgrade_validate.sh`, or contributor-facing claims about tested older-to-newer prerelease upgrades so the Stage 9 upgrade path stays executable instead of depending on scattered child checks.

## Public Install Binary Inventory

At Stage 9, the complete user-facing binary list for supported public install flows is exactly one executable: `vj` on Unix-like targets and `vj.exe` on Windows targets.

The canonical unpack-and-run public install lane must place that one executable at `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe`, and no supported public install mode may claim any additional user-facing binary until the same change also closes its shipped-artifact, discovery, upgrade, uninstall, and verification rules.

`vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner are not part of the current public install binary inventory because they remain outside `install-vj-release`, outside published `release-*` bundle roots, and outside the supported Stage 9 public install contract.

Treat this section together with `Release Artifact Naming And Layout`, `Unpack-And-Run Install Mode Decision`, `Auxiliary Tool Release-Bundle Policy`, and `Auxiliary Tool Stage 9 Distribution Decision` as one contract: Stage 9 public install/discovery claims must describe only the shipped `vj[.exe]` binary until a future change explicitly widens that inventory.

Run `make check-release-install-binary-inventory` after editing this section, `build.zig`, release bundle/install docs, auxiliary-tool distribution claims, or the native release validation entrypoint so the Stage 9 public install binary inventory stays exact.

## Artifact Bundle Structure Repeatability

At Stage 9, treat the shipped artifact bundle structure as fixed and repeatable only when one focused proof lane keeps the public-binary inventory, target-bundle layout, auxiliary-tool public-install boundary, and auxiliary-tool no-separate-artifact decision green together.

The aggregate repeatability lane is `make check-release-artifact-bundle-repeatability`.

That aggregate lane must keep these four focused checks green together before the GA gate may treat bundle structure repeatability as closed:

- `make check-release-install-binary-inventory`
- `make check-release-bundle-layout`
- `make check-release-aux-tools-public-install-contract`
- `make check-release-aux-tools-stage9-disposition`

Treat this section together with `Public Install Binary Inventory`, `Release Artifact Layout`, `Auxiliary Tool Public Install Contract`, and `Auxiliary Tool Stage 9 Distribution Decision` as the canonical owner for the Stage 9 bundle repeatability claim.

Run `make check-release-artifact-bundle-repeatability` after editing release bundle/install docs, `build.zig`, auxiliary-tool distribution claims, or the native release validation entrypoint so the Stage 9 artifact bundle repeatability lane stays executable instead of depending on scattered child checks.

## Public Release Install Closure Lane

At Stage 9, treat `a user can install VJ from release artifacts without repo-specific knowledge` as closed only when one focused proof lane keeps the supported unpack-and-run lane, shipped public-binary inventory, package-manager install exclusions, shipped smoke coverage, and fresh-machine release validation green together.

The aggregate public-release-install lane is `make check-release-public-install-surface`.

That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat release-artifact installation as closed:

- `make check-release-unpack-and-run`
- `make check-release-install-binary-inventory`
- `make check-release-package-manager-install`
- `make check-release-shipped-artifact-smoke`
- `make check-release-validation-sequence`

Treat this section together with `Unpack-And-Run Install Mode Decision`, `Public Install Binary Inventory`, `Package-Manager Install Mode Decision`, `Shipped Artifact Smoke Closure Lane`, and `Canonical Native-Host Release Validation Sequence` as the canonical owner for the Stage 9 public-release-install acceptance lane.

Run `make check-release-public-install-surface` after editing public release-install docs, unpack-and-run claims, install-binary inventory, package-manager install exclusions, shipped smoke wording, or the native release validation entrypoint so the Stage 9 public-release-install lane stays executable instead of depending on scattered install-policy checks.

## Stage 9 Candidate Clean-Machine Onboarding Proof

For the current Stage 9 candidate, the clean-machine onboarding proof path is the public unpacked `<release-identity>/bin/vj` or `bin/vj.exe` bundle lane, not the repo-dev source-checkout helper lane.

Treat `make check-release-public-install-surface` as the aggregate owner for that candidate proof choice: it keeps the unpack-and-run install decision, the shipped public-binary inventory, the package-manager install exclusion, the shipped smoke lane, and the native-host release validation sequence aligned on one public docs-only onboarding surface.

Treat `make source-checkout-validate` and `make check-release-install-helper-contract` as maintainer-only supporting evidence for the repo checkout helper lane. They validate source-checkout helper behavior, but they must not replace the public candidate clean-machine proof.

The prerequisites for this candidate proof are exactly `Release Host Prerequisites`, the matching host-family prerequisite section for the active native release target, and the checked-in release payload inputs required by `make release-validate`; do not substitute repo-checkout helper prerequisites, PATH-mutating install helpers, or auxiliary-tool install assumptions when claiming this public onboarding proof.

Run the current docs-only command sequence for this candidate proof in this exact order:

```bash
make check-release-host-prerequisites
make check-release-public-install-surface
make release-validate
```

Treat `make check-release-host-prerequisites` as the shared host/readiness gate, `make check-release-public-install-surface` as the public unpacked-bundle policy gate, and `make release-validate` as the executable staged-bundle proof for this child. Record results against the same candidate identity instead of substituting repo-relative smoke commands or source-checkout helper runs.

Until another supported public install mode is explicitly promoted in the same release line, this exact unpacked-bundle lane is the candidate proof owner for `Validate at least one clean-machine onboarding flow from docs only`.

Run `make check-release-candidate-clean-machine-onboarding` after editing this section, the unpack-and-run owner docs, the source-checkout helper boundary, or contributor-facing wording about which clean-machine path counts as the Stage 9 candidate proof.

## Shipped Artifact Contract Closure Lane

At Stage 9, treat `release naming/layout/checksums are consistent` as closed only when one focused proof lane keeps artifact naming/layout, bundle repeatability, public install binary inventory, auxiliary-tool public-install boundary, auxiliary-tool Stage 9 distribution decision, archive naming, and checksum publication scope green together.

The aggregate artifact-contract lane is `make check-release-artifact-contract`.

That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat the release-artifact-and-checksum child as closed:

- `make check-release-artifact-layout`
- `make check-release-install-binary-inventory`
- `make check-release-aux-tools-public-install-contract`
- `make check-release-aux-tools-stage9-disposition`
- `make check-release-artifact-bundle-repeatability`
- `make check-release-archive-naming`
- `make check-release-checksum-manifest`

Treat this section together with `Release Artifact Naming And Layout`, `Public Install Binary Inventory`, `Artifact Bundle Structure Repeatability`, `Auxiliary Tool Public Install Contract`, `Auxiliary Tool Stage 9 Distribution Decision`, `Release Archive And Bundle Naming`, and `Checksums` as the canonical owner for the Stage 9 release-artifact-and-checksum acceptance lane.

Run `make check-release-artifact-contract` after editing release artifact docs, `build.zig`, auxiliary-tool distribution claims, archive/checksum publication assumptions, or the native release validation entrypoint so the Stage 9 release-artifact-and-checksum lane stays executable instead of depending on scattered release-policy checks.

## Auxiliary Tool Public Install Contract

At Stage 9, no auxiliary tool is part of the supported public install contract.

Public install/discovery claims stop at the shipped `vj` or `vj.exe` bundle path; do not tell users to expect `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner on PATH, inside unpacked target bundles, or inside any supported public install flow.

Those auxiliary tools remain maintainer/developer-only surfaces on the separate repo-backed install lane (`zig build -Dinstall_aux_tools=true` and `make release-aux-tools-validate`), which is not a public install contract and does not widen the supported Stage 9 user-facing install/discovery promise.

If a future change promotes any auxiliary tool into the public install contract, close that tool's shipped-artifact, install-location, discovery, upgrade, uninstall, and verification rules in the same change before claiming public support.

Run `make check-release-aux-tools-public-install-contract` after editing this section, `build.zig`, auxiliary-tool install/discovery docs, or the native release validation entrypoint so the Stage 9 public install contract stays explicit.

## Auxiliary Tool Default Install Location And Discovery

At Stage 9, the opt-in maintainer/developer auxiliary-tool lane installs `vjc`, `vjpm`, `vjbuild`, `vjfmt`, and `vjdoc` into `$VJ_ARTIFACT_ROOT/bin/` on the current native maintainer machine.

The canonical discovery mechanism for that lane is direct execution by explicit path from the repository root (`$VJ_ARTIFACT_ROOT/bin/vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjc`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc`), not PATH mutation and not public bundle discovery.

Treat temporary PATH exports for those tools as maintainer convenience only; they are not part of the Stage 9 supported install/discovery contract and must not replace the explicit `$VJ_ARTIFACT_ROOT/bin/` proof path in docs or validation.

If a future change moves any auxiliary tool out of `$VJ_ARTIFACT_ROOT/bin/` or changes its discovery mechanism, update `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, this section, and the focused checker in the same change before claiming that new contract.

Run `make check-release-aux-tools-default-location` after editing this section, `build.zig`, or `scripts/build/tooling/release_aux_tools_validate.sh` so the Stage 9 auxiliary-tool location/discovery contract stays executable.

## Auxiliary Tool Install And Discovery Closure Lane

Use this section as the single release-governance owner for the Stage 9 product parent `Decide where auxiliary tools (`vjc`, `vjbuild`, `vjpm`, `vjfmt`, `vjdoc`) are installed and how users discover them`.

The canonical closure proof for that parent is `make check-release-aux-tools-install-discovery`.

That aggregate lane must rerun `make check-release-aux-tools-public-install-contract` and `make check-release-aux-tools-default-location` together so the current Stage 9 auxiliary-tool install/discovery story keeps one maintained contract: no auxiliary tool is part of the public install surface, and every intentionally excluded auxiliary tool still installs only to `$VJ_ARTIFACT_ROOT/bin/` and is proven there by direct-path discovery on the maintainer lane instead of through shipped bundles, PATH assumptions, or public release claims.

Treat `Auxiliary Tool Public Install Contract` and `Auxiliary Tool Default Install Location And Discovery` as downstream focused owners for the two child lanes. This aggregate lane closes only the exact Stage 9 product parent about where auxiliary tools are installed and how they are discovered.

Run `make check-release-aux-tools-install-discovery` after editing these sections, `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, or contributor-facing claims about auxiliary-tool install/discovery boundaries.

## Canonical Public Install/Upgrade/Version/Changelog Workflow Proof

Use this section as the single release-governance owner for the Stage 9 exit criterion `public install, upgrade, versioning, and changelog workflows are proven`.

The canonical closure proof for that exit criterion is `make check-release-public-install-upgrade-version-changelog`.

That aggregate lane must rerun `make check-release-public-install-surface`, `make check-release-install-modes`, `make check-release-candidate-clean-machine-onboarding`, `make check-release-prior-prerelease-upgrade`, `make check-release-version-source-truth`, `make check-release-version-consistency`, and `make check-release-changelog-structure-credible` together so the current public install surface, supported install modes, clean-machine onboarding lane, prerelease-upgrade lane, current version-source truth, version-consistency lane, and changelog-credibility lane stay green on one maintained Stage 9 release workflow instead of being treated as unrelated governance notes.

Treat `Canonical Public Install Surface`, `Canonical Install Modes Policy`, `Canonical Candidate Clean-Machine Onboarding`, `Canonical Prior-Prerelease Upgrade Proof`, `Canonical Version Source Truth Proof`, `Canonical Version Consistency Checks`, and `Canonical Changelog Credibility Proof` as the downstream focused owners for those seven prerequisite lanes. This aggregate lane closes only the exact Stage 9 exit criterion about proving public install, upgrade, versioning, and changelog workflows.

Run `make check-release-public-install-upgrade-version-changelog` after editing release install/onboarding wording, upgrade policy wording, version-source/version-sync wording, changelog workflow wording, `docs/stages/stage9-product-release-todo.md`, or contributor-facing claims about Stage 9 public install/upgrade/version/changelog readiness.

## Auxiliary Tool Release-Bundle Policy

Stage 9 target-specific release bundles intentionally exclude auxiliary tool binaries.

Published `vj-<version>-<target>` archives and the underlying `zig-out/<target>/` release outputs ship only the canonical `vj` or `vj.exe` release-line executable, plus the already-documented bundle-root docs and metadata files.

Do not add `vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, or the test runner to `install-vj-release`, any `release-*` wrapper, any published `vj-<version>-<target>` archive, or any target bundle root.

`zig build -Dinstall_aux_tools=true` remains an opt-in maintainer/developer install lane for dedicated tool entrypoints outside the release line; it is not release-bundle evidence and does not widen the GA shipped-bundle contract.

This section fixes only the Stage 9 bundle-inclusion decision. The separate public install/discovery contract for auxiliary tools remains tracked under `docs/stages/stage9-product-release-todo.md`.

Run `make check-release-aux-tools` after editing this section, `build.zig`, or contributor-facing release-bundle claims so the auxiliary-tool boundary stays explicit.

## Auxiliary Tool Maintainer Install And Proof Lane

Use `make release-aux-tools-validate` as the canonical maintainer/developer Stage 9 install/proof lane for auxiliary tools that are intentionally excluded from shipped `release-*` bundles.

This lane is intentionally separate from release-bundle evidence: it proves only that the opt-in auxiliary-tool install path still builds and exposes the dedicated tool entrypoints under `$VJ_ARTIFACT_ROOT/bin/` on the current maintainer machine.

The exact command order is:

1. `make check-release-aux-tools`, `make check-release-aux-tools-install-lane`, and `make check-release-aux-tools-default-location` to keep the bundle-exclusion contract, maintainer-path discovery rule, and this maintainer-only install lane executable before any tool-install claim is made.
2. `zig build -Dinstall_aux_tools=true` to install the opt-in auxiliary-tool set into the default native output lane.
3. Verify `$VJ_ARTIFACT_ROOT/bin/vj`, `$VJ_ARTIFACT_ROOT/bin/vjpm`, `$VJ_ARTIFACT_ROOT/bin/vjc`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`, and `$VJ_ARTIFACT_ROOT/bin/vjdoc` exist, while `$VJ_ARTIFACT_ROOT/bin/test_runner` and `$VJ_ARTIFACT_ROOT/bin/test_test_runner` remain absent from this install lane.
4. `$VJ_ARTIFACT_ROOT/bin/vjpm --version`.
5. `$VJ_ARTIFACT_ROOT/bin/vjc --help`.
6. `$VJ_ARTIFACT_ROOT/bin/vjbuild --version`.
7. `$VJ_ARTIFACT_ROOT/bin/vjfmt --help`.
8. `$VJ_ARTIFACT_ROOT/bin/vjdoc --version`.

Treat `scripts/build/tooling/release_aux_tools_validate.sh` plus `make release-aux-tools-validate` as the canonical owner for this maintainer/developer auxiliary-tool proof sequence; if the lane changes, update that script, this section, and the focused checker in the same change.

Run `make check-release-aux-tools-install-lane` after editing this section, `scripts/build/tooling/release_aux_tools_validate.sh`, the auxiliary-tool install/proof order, or the `make release-aux-tools-validate` entrypoint so the maintainer-facing lane stays exact.

## Auxiliary Tool Discoverability Closure Lane

At Stage 9, treat `auxiliary tool discoverability is documented` as closed only when one focused proof lane keeps the public auxiliary-tool install/discovery exclusion, the no-separate-artifact decision, the maintainer-only default install/discovery rule, the maintainer install/proof lane, and the dedicated `vjc` / `vjpm` / `vjbuild` / `vjfmt` / `vjdoc` proof commands green together.

The aggregate auxiliary-tool discoverability lane is `make check-release-aux-tool-discoverability`.

That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat auxiliary-tool discoverability as closed:

- `make check-release-aux-tools-public-install-contract`
- `make check-release-aux-tools-stage9-disposition`
- `make check-release-aux-tools-default-location`
- `make check-release-aux-tools-install-lane`
- `make check-release-vjc-tool-contract`
- `make check-release-vjpm-tool-contract`
- `make check-release-vjbuild-tool-contract`
- `make check-release-vjfmt-tool-contract`
- `make check-release-vjdoc-tool-contract`

Treat this section together with `Auxiliary Tool Public Install Contract`, `Auxiliary Tool Default Install Location And Discovery`, `Auxiliary Tool Maintainer Install And Proof Lane`, and `Auxiliary Tool Stage 9 Distribution Decision` as the canonical owner for the Stage 9 auxiliary-tool discoverability acceptance lane.

Run `make check-release-aux-tool-discoverability` after editing auxiliary-tool install/discovery docs, `build.zig`, `scripts/build/tooling/release_aux_tools_validate.sh`, or contributor-facing claims about dedicated tool discovery/proof so the Stage 9 auxiliary-tool discoverability lane stays executable instead of depending on scattered child checks.

## Auxiliary Tool Stage 9 Distribution Decision

At Stage 9, none of the intentionally excluded auxiliary tools currently qualifies for a separate shipped artifact.

`vjc`, `vjpm`, `vjbuild`, `vjfmt`, `vjdoc`, and the test runner all remain source/dev-install-only surfaces for this stage.

The only supported Stage 9 proof lane for those tools is the repo-backed maintainer/developer install flow documented above (`zig build -Dinstall_aux_tools=true` and the dedicated dev/test build steps); do not present any of those tools as downloadable target-specific release archives, installer payloads, standalone checksum-manifest entries, or public unpack-and-run bundle roots yet.

If any auxiliary tool later needs a separate shipped artifact, add its target matrix, artifact naming/layout, checksum scope, smoke commands, and install/upgrade contract in the same change before claiming public distribution.

Run `make check-release-aux-tools-stage9-disposition` after editing this section, release/install docs, or contributor-facing claims about separate auxiliary-tool distribution so the Stage 9 no-separate-artifact decision stays explicit.

## Release Archive And Bundle Naming

Each published release asset must package exactly one target-specific bundle for one shipped `release-*` artifact.

The canonical published release identity is `vj-<version>-<target>`, where `<version>` is the exact release tag string such as `v0.2.0` or `v0.2.0-rc.1`, and `<target>` is one of `linux-x86_64`, `linux-aarch64`, `windows-x86_64`, `macos-x86_64`, or `macos-aarch64`.

Non-Windows published release assets must use `<release-identity>.tar.gz`.
The Windows published release asset must use `<release-identity>.zip`.

The archive root directory inside each published release asset must be the same `<release-identity>/` directory.
Do not publish a flat archive, a root named only by platform, or a root that drops the exact release version.

When staging local release assets before upload, place them at `release/<release-identity>.<ext>` so the staged filename matches the published GitHub release asset name exactly.

This archive/bundle naming contract packages the shipped `zig-out/<target>/vj[.exe]` artifact path as release publication output; later checksum manifests, package-manager formulas, and release-upload steps must reuse the same `<release-identity>` stem instead of inventing a second archive name.

Current release-family examples for `v1.0.0-beta.1`:

- `release/vj-v1.0.0-beta.1-linux-x86_64.tar.gz`
- `release/vj-v1.0.0-beta.1-linux-aarch64.tar.gz`
- `release/vj-v1.0.0-beta.1-macos-x86_64.tar.gz`
- `release/vj-v1.0.0-beta.1-macos-aarch64.tar.gz`
- `release/vj-v1.0.0-beta.1-windows-x86_64.zip`

Run `make check-release-archive-naming` after editing this section, release-upload examples, checksum examples, or bundle-publication assumptions so shipped archive naming stays locked to one contract.

## Release Verification Ownership

Support scope and verification scope are separate. The GA matrix above stays unchanged, but the current validation host does not natively verify every target.

Native-host-verified means the maintainer host OS/arch already matches the release target OS/arch. Every release wrapper passes its full target triple, including macOS deployment versions and the Linux glibc baseline.

Cross-built on the host SDK family means the maintainer host OS family matches but the CPU arch differs, so the artifact is still not native-host verification evidence even if it can reuse the same SDK family.

Cross-target requiring external SDK/toolchains means the maintainer host OS family differs from the release target OS family, so the wrapper adds `-Dtarget=<triple>` and the artifact stays cross-built evidence until a matching host or target SDK/toolchain validates it.

Current validation host: `Darwin arm64`.

| Verification class | Rule | Release targets on current validation host |
| --- | --- | --- |
| Native-host-verified | Host `os/arch` matches target `os/arch`; macOS wrapper pins the declared deployment target with `-Dtarget=<triple>` | `release-macos-aarch64` |
| Cross-built on host SDK family | Host `os` matches target `os` but `arch` differs; artifact is packaging evidence only and still needs a matching native host for runtime proof | `release-macos-x86_64` |
| Cross-target requiring external SDK/toolchains | Host `os` differs from target `os`; wrapper adds `-Dtarget=<triple>` and the artifact needs target-specific SDK/toolchain-backed validation | `release-linux-x86_64`, `release-linux-aarch64` |

Run `make check-release-target-verification` after editing this section, the host-classification policy, or `build.zig` release-wrapper logic so native-vs-cross validation evidence stays explicit.

## Release Combination Support Tiers

These tiers classify a maintainer host plus release-target proof combination; they do not replace or rewrite the public GA platform matrix.

- `first-class`: the release target is in the Supported GA Platform Matrix, the maintainer host matches the target `os/arch`, and the same host can carry packaging, smoke, and runtime proof for that artifact.
- `best-effort`: the release target is still in the Supported GA Platform Matrix, but the current maintainer host can only cross-build it on the same SDK family, so the artifact is packaging evidence only until a matching native host validates runtime behavior.
- `unsupported`: the maintainer host/target combination is outside the GA matrix or depends on a different OS-family SDK/toolchain path that the current host cannot validate directly, so it must not be presented as first-class release proof on that host.

A target can therefore stay GA-supported in the public matrix while still being only `best-effort` or `unsupported` on a specific maintainer host until matching native-host evidence exists.

### Promotion Rule For First-Class Evidence

A `best-effort` or `unsupported` host/target combination may only move into `first-class` evidence when all of the following are true on the same matching native host for that target:

- the release target is already listed in the `Supported GA Platform Matrix`
- the validating maintainer host matches the target `os/arch`
- that same host completes the release packaging path for the artifact
- that same host records the shipped smoke proof for the artifact: version, hello-world compile/run, and basic module import
- that same host records runtime proof for the artifact without relying on cross-family SDK/toolchain substitution
- `Current Validation-Host Support Tier Classification` is updated in the same change so the host-specific tier table reflects the newly promoted proof status

Cross-build success by itself does not promote a combination into `first-class` evidence.
Public GA support claims also do not promote a combination by themselves; the promotion happens only after the matching native-host proof bundle exists and the host-specific classification table is updated to reflect it.

Run `make check-release-support-tiers` after editing this section, release-wrapper assumptions, or host/target support-tier wording so these terms keep one executable meaning.

## Current Validation-Host Support Tier Classification

Current validation host: `Darwin arm64`.

This table applies the support-tier definitions above to every currently shipped `release-*` target on the current maintainer host. The GA matrix stays unchanged; this is the host-specific proof classification for the maintainer machine that is running the release lane today.

| Release target | Current validation-host tier | Why |
| --- | --- | --- |
| `release-linux-x86_64` | `unsupported` | `Darwin arm64` has a different target OS family, so this host cannot validate first-class runtime proof without target-specific host/toolchain evidence. |
| `release-linux-aarch64` | `unsupported` | `Darwin arm64` has a different target OS family, so this host cannot validate first-class runtime proof without target-specific host/toolchain evidence. |
| `release-windows-x86_64` | `unsupported` | `Darwin arm64` has a different target OS family, so this host cannot validate first-class runtime proof without target-specific host/toolchain evidence. |
| `release-macos-x86_64` | `best-effort` | `Darwin arm64` has the target OS family but not the target arch, so the current host can only cross-build packaging evidence on the same SDK family. |
| `release-macos-aarch64` | `first-class` | `Darwin arm64` matches the target `os/arch`, so the same host can carry packaging, smoke, and runtime proof. |

Run `make check-release-support-tiers` after editing this table, the support-tier definitions above, or the release-wrapper assumptions so the current host classification stays tied to the real release graph.

## Supported Build Matrix Closure Lane

At Stage 9, treat `supported build matrix is documented` as closed only when one focused proof lane keeps the release target inventory, canonical release driver ownership, public GA platform matrix, native-vs-cross verification split, and current validation-host support tiers green together.

The aggregate supported-build-matrix lane is `make check-release-supported-build-matrix`.

That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat the supported build matrix as documented:

- `make check-release-target-inventory`
- `make check-release-target-drivers`
- `make check-release-platform-matrix`
- `make check-release-target-verification`
- `make check-release-support-tiers`

Treat this section together with `Release Target Inventory`, `Release Target Driver Ownership`, `Supported GA Platform Matrix`, `Release Verification Ownership`, `Release Combination Support Tiers`, and `Current Validation-Host Support Tier Classification` as the canonical owner for the Stage 9 supported-build-matrix acceptance lane.

Run `make check-release-supported-build-matrix` after editing release-target inventory/docs, release-driver ownership, GA platform matrix claims, host verification classification, support-tier wording, or the `build.zig` release wrapper graph so the Stage 9 supported-build-matrix lane stays executable instead of depending on scattered child checks.

## Build Target Source Audit Closure Lane

At Stage 9, treat `Audit build targets for accidental use of stale/secondary sources` as closed only when one focused proof lane keeps both the shipped release-line target-source audit and the dev/test target-source audit green together.

The aggregate build-target-source-audit lane is `make check-release-build-target-source-audit`.

That aggregate lane must keep these focused checks green together before the Stage 9 product queue may treat stale/secondary target-source drift as closed:

- `make check-release-target-sources`
- `make check-dev-target-sources`

Treat this section together with `Release Target Inventory`, `Release Target Driver Ownership`, `Shipped Artifact Smoke Commands`, and `Canonical Release Validation Entry Point` as the canonical owner for the Stage 9 build-target source audit lane.

Run `make check-release-build-target-source-audit` after editing `build.zig`, release wrappers, dev/test entrypoints, auxiliary-tool entrypoint ownership, or contributor-facing build-target source-of-truth wording so the Stage 9 build-target source audit lane stays executable instead of depending on two separate child checks.

## Verification Provenance Closure Lane

At Stage 9, treat `maintainers can tell the difference between native-verified and cross-verified outputs` as closed only when one focused proof lane keeps the native-host verification class, cross-built packaging-only class, current validation-host tier split, and reproducibility claim boundaries green together.

The aggregate verification-provenance lane is `make check-release-verification-provenance`.

That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat native-vs-cross verification provenance as closed:

- `make check-release-target-verification`
- `make check-release-support-tiers`
- `make check-release-reproducibility`

Treat this section together with `Release Verification Ownership`, `Current Validation-Host Support Tier Classification`, and `Reproducibility Expectations` as the canonical owner for the Stage 9 native-vs-cross verification-provenance acceptance lane.

Run `make check-release-verification-provenance` after editing release verification docs, current validation-host tier wording, reproducibility claim boundaries, or the `build.zig` release-wrapper graph so the Stage 9 native-vs-cross provenance lane stays executable instead of depending on scattered child checks.

## Release Host Prerequisites

Before claiming any native-host or cross-built release packaging evidence, the maintainer host must satisfy this shared baseline:

- Zig `0.16.0` or later must be installed and callable as `zig`, because every documented `release-*` wrapper runs through `zig build`.
- A working C++20 toolchain path for Zig's C/C++ compile steps must be available on that host, because the shipped `vj` artifact is built from `src/main.cpp` and the shared compiler core rather than from a prebuilt binary blob.
- The archive/checksum tools used by the documented packaging examples must be present on the validation host: `tar` for non-Windows archive staging, `zip` for Windows archive staging, `rsync` for filtered documentation staging, and `shasum -a 256` for the `SHA256SUMS` manifest generation and verification contract.
- The release checkout must contain the checked-in payload inputs that the current bundle and smoke contracts package directly: `examples/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.

These are the minimum host prerequisites for any release packaging claim at all; later host-family sections may add stricter SDK or native-runtime requirements for specific targets, but they do not replace this shared baseline.

Run `make check-release-host-prerequisites` after editing this section, release packaging prerequisites, or the documented archive/checksum tool assumptions so baseline host requirements stay locked to one contract.

### macOS Host-Specific Prerequisites

For any macOS native packaging claim or same-SDK-family macOS cross-build packaging claim, the maintainer host must also satisfy these target-family requirements:

- The maintainer host itself must be macOS, because same-SDK-family macOS packaging evidence only exists when the host OS family matches the target `macos` family rather than crossing in from Linux or Windows.
- A resolvable macOS SDK path must be available through `SDKROOT` or `xcrun --sdk macosx --show-sdk-path`, because the macOS target-family link path still depends on a real host SDK instead of a repo-shipped SDK bundle.
- Xcode Command Line Tools or full Xcode must be installed far enough that the host can provide the Apple C/C++ toolchain path Zig uses for the `src/main.cpp`-backed release binary, including the `clang`/`clang++` and linker tooling that the macOS target-family build delegates to.
- Native-host proof for a macOS release target still requires the host `arch` to match the target `arch`; when only the OS family matches, the result is same-SDK-family cross-built packaging evidence rather than native-host runtime proof.

On the current `Darwin arm64` validation host, these rules mean `release-macos-aarch64` is the native-host packaging lane, while `release-macos-x86_64` remains same-SDK-family cross-built packaging evidence only until a matching macOS x86_64 host records the native smoke and runtime proof.

### Linux And Windows Cross-Target SDK/Toolchain Prerequisites

For any Linux or Windows packaging claim made from a maintainer host whose OS family does not match the target OS family, the host must also satisfy these target-family requirements before the result counts as cross-built packaging evidence at all:

- The host must provide a target-family SDK/toolchain path that Zig can actually resolve for the requested `-Dtarget=<triple>` release wrapper, because `release-linux-x86_64`, `release-linux-aarch64`, and `release-windows-x86_64` do not reuse the current `Darwin arm64` host SDK family the way the macOS lanes do.
- Linux-target packaging claims must provide the target Linux libc/sysroot inputs for the exact release triple being built (`x86_64-linux-gnu` or `aarch64-linux-gnu`), including the target-family headers, startup objects, and linker-visible runtime libraries that Zig's C/C++ link step consumes for the `src/main.cpp`-backed `vj` binary.
- Windows-target packaging claims must provide a Windows GNU target toolchain path for `x86_64-windows-gnu`, including the MinGW-w64 or equivalent Windows import libraries, startup objects, and PE/COFF linker-visible runtime inputs that Zig delegates to for the shipped `vj.exe` artifact.
- These non-matching-host Linux/Windows builds remain packaging-only evidence even after the target SDK/toolchain is present; they do not become native-host smoke or runtime proof until a matching Linux or Windows host reruns the same `release-*` target and records the shipped smoke/runtime evidence on that native host.

On the current `Darwin arm64` validation host, these rules mean `release-linux-x86_64`, `release-linux-aarch64`, and `release-windows-x86_64` only count as cross-built packaging evidence when the corresponding target SDK/toolchain path is installed and the documented `zig build ... install-vj-release` wrapper succeeds through that external target-family toolchain lane.

## Shipped Artifact Smoke Commands

Start with the version smoke on every concrete shipped artifact before claiming stronger smoke or runtime proof.
Treat `vj run examples/tutorial/01HelloWorld.vj` as the canonical hello-world compile/run smoke for the shipped `vj` executable: it exercises the release-line CLI compile+execute path through the same artifact users download, rather than a repo-only helper or auxiliary tool.
Treat `vj run examples/tutorial/13BasicModuleImportSmoke.vj` as the canonical basic module import smoke for the shipped `vj` executable: it exercises one minimal stdlib import path through the same artifact users download, instead of relying on a repo-only helper, a broader tutorial program, or an auxiliary tool shortcut.

| Smoke child | Release target | Output binary | Command |
| --- | --- | --- | --- |
| `document the shipped `--version` smoke command for each release artifact` | `release-linux-x86_64` | `zig-out/linux-x86_64/bin/vj` | `zig-out/linux-x86_64/bin/vj --version` |
| `document the shipped `--version` smoke command for each release artifact` | `release-linux-aarch64` | `zig-out/linux-aarch64/bin/vj` | `zig-out/linux-aarch64/bin/vj --version` |
| `document the shipped `--version` smoke command for each release artifact` | `release-windows-x86_64` | `zig-out/windows-x86_64/bin/vj.exe` | `zig-out/windows-x86_64/bin/vj.exe --version` |
| `document the shipped `--version` smoke command for each release artifact` | `release-macos-x86_64` | `zig-out/macos-x86_64/bin/vj` | `zig-out/macos-x86_64/bin/vj --version` |
| `document the shipped `--version` smoke command for each release artifact` | `release-macos-aarch64` | `zig-out/macos-aarch64/bin/vj` | `zig-out/macos-aarch64/bin/vj --version` |
| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-linux-x86_64` | `zig-out/linux-x86_64/bin/vj` | `zig-out/linux-x86_64/bin/vj run examples/tutorial/01HelloWorld.vj` |
| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-linux-aarch64` | `zig-out/linux-aarch64/bin/vj` | `zig-out/linux-aarch64/bin/vj run examples/tutorial/01HelloWorld.vj` |
| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-windows-x86_64` | `zig-out/windows-x86_64/bin/vj.exe` | `zig-out/windows-x86_64/bin/vj.exe run examples/tutorial/01HelloWorld.vj` |
| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-macos-x86_64` | `zig-out/macos-x86_64/bin/vj` | `zig-out/macos-x86_64/bin/vj run examples/tutorial/01HelloWorld.vj` |
| `document the shipped hello-world compile/run smoke command for each release artifact` | `release-macos-aarch64` | `zig-out/macos-aarch64/bin/vj` | `zig-out/macos-aarch64/bin/vj run examples/tutorial/01HelloWorld.vj` |
| `document the shipped basic module import smoke command for each release artifact` | `release-linux-x86_64` | `zig-out/linux-x86_64/bin/vj` | `zig-out/linux-x86_64/bin/vj run examples/tutorial/13BasicModuleImportSmoke.vj` |
| `document the shipped basic module import smoke command for each release artifact` | `release-linux-aarch64` | `zig-out/linux-aarch64/bin/vj` | `zig-out/linux-aarch64/bin/vj run examples/tutorial/13BasicModuleImportSmoke.vj` |
| `document the shipped basic module import smoke command for each release artifact` | `release-windows-x86_64` | `zig-out/windows-x86_64/bin/vj.exe` | `zig-out/windows-x86_64/bin/vj.exe run examples/tutorial/13BasicModuleImportSmoke.vj` |
| `document the shipped basic module import smoke command for each release artifact` | `release-macos-x86_64` | `zig-out/macos-x86_64/bin/vj` | `zig-out/macos-x86_64/bin/vj run examples/tutorial/13BasicModuleImportSmoke.vj` |
| `document the shipped basic module import smoke command for each release artifact` | `release-macos-aarch64` | `zig-out/macos-aarch64/bin/vj` | `zig-out/macos-aarch64/bin/vj run examples/tutorial/13BasicModuleImportSmoke.vj` |

Run `make check-release-smoke-version` after editing this table, the release output layout, or the `install-vj-release` wrapper so shipped version-smoke ownership stays tied to the real artifacts.
Run `make check-release-smoke-hello-world` after editing this table, the release output layout, the canonical hello-world example, or the `install-vj-release` wrapper so shipped hello-world compile/run smoke ownership stays tied to the real artifacts.
Run `make check-release-smoke-basic-module-import` after editing this table, the release output layout, the canonical module-import smoke example, or the `install-vj-release` wrapper so shipped basic module import smoke ownership stays tied to the real artifacts.

## Shipped Artifact Smoke Closure Lane

At Stage 9, treat `each shipped artifact has a smoke test` as closed only when one focused proof lane keeps the concrete shipped `--version`, hello-world compile/run, and basic module import smoke commands green together for the release-line `vj[.exe]` artifacts.

The aggregate shipped-artifact-smoke lane is `make check-release-shipped-artifact-smoke`.

That aggregate lane must keep these focused checks green together before the Stage 9 acceptance lane may treat shipped artifact smoke coverage as closed:

- `make check-release-smoke-version`
- `make check-release-smoke-hello-world`
- `make check-release-smoke-basic-module-import`

Treat this section together with `Shipped Artifact Smoke Commands` as the canonical owner for the Stage 9 shipped-artifact smoke acceptance lane.

Run `make check-release-shipped-artifact-smoke` after editing shipped release-smoke docs, the canonical smoke examples, the release output layout, or `install-vj-release` wrapper assumptions so the Stage 9 shipped-artifact smoke lane stays executable instead of depending on three separate child checks.

## Default Product Script-Run Path

Use `$VJ_ARTIFACT_ROOT/bin/vj run <program>.vj` as the default repo-checkout script-run path when the user is building and iterating from this repository.

Use `<release-identity>/bin/vj run <program>.vj` as the default public script-run path when the user is running a shipped unpacked release bundle without a repo checkout.

Treat the shipped script-run contract as the same `src/main.cpp` release-line CLI owner that powers the version, hello-world, and basic-module-import smoke lanes; do not redefine the default script execution path around `make run`, repo-dev install helpers, auxiliary tools, or benchmark harnesses when making product claims.

If a product-facing document needs one concrete shipped script-run example, use `vj run examples/tutorial/01HelloWorld.vj` first, because that is already the canonical shipped compile-and-run smoke lane for the released CLI.

Run `make check-release-default-script-run` after editing this section, the release-line CLI ownership wording, the release bundle `bin/vj[.exe]` path, or product-facing default script-run claims so the default execution lane stays tied to the real build graph.

## Default Contributor Dev Loop Path

Use `zig build run -- run <program>.vj` as the default contributor dev-loop path when iterating from a source checkout and expecting checkout edits to rebuild into the next run.

Treat this dev loop as the same `src/main.cpp`-backed `run` step in `build.zig`: it must rebuild and then execute the canonical `vj` CLI instead of drifting onto `make run`, repo-dev install helpers, `make release-validate`, auxiliary tools, or benchmark runners when describing the default contributor iteration lane.

Use the script-run lane above only when the checkout-built binary is already current and no rebuild is part of the claim; do not collapse the contributor dev loop and the already-built script-run lane into one undocumented shortcut.

If a contributor-facing document needs one concrete dev-loop example, use `zig build run -- run examples/tutorial/01HelloWorld.vj` first so the rebuild-plus-run lane stays tied to the same canonical hello-world proof shape.

Run `make check-release-default-dev-loop` after editing this section, the `build.zig` run-step ownership, or contributor-facing default dev-loop claims so the checkout iteration lane stays tied to the real canonical driver.

## Default Maintainer Benchmark Path

Use `zig build bench` as the default maintainer benchmark path when collecting Stage 9 performance evidence from a source checkout.

Treat this benchmark lane as the canonical ReleaseFast C++ benchmark graph in `build.zig`: it must stay on the `bench` step and the `bench-*` executables it owns instead of drifting onto `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, Express perf-lab scripts, repo-dev install helpers, or the script/dev execution lanes when describing the default maintainer evidence path.

Use the narrower `zig build bench-parser` or other `bench-*` steps only when the claim is intentionally scoped to that owned sub-benchmark; do not silently replace the default maintainer benchmark lane with one subsystem-specific target.

If a maintainer-facing document needs one concrete benchmark example, use `zig build bench` first so the default evidence lane stays tied to the same canonical C++ build graph that owns the benchmark executables.

Run `make check-release-default-benchmark` after editing this section, the `build.zig` benchmark-step ownership, the default `benchmark` Makefile entrypoint, or maintainer-facing benchmark claims so the default evidence lane stays tied to the real canonical benchmark graph.

Run `make check-release-default-execution-paths` after editing any of the four default execution-path sections below, their `build.zig` ownership anchors, or contributor/product/deployment claims about which lane is the default Stage 9 path.

Treat `make check-release-default-execution-paths` as the aggregate closure lane for `Default Product Script-Run Path`, `Default Contributor Dev Loop Path`, `Default Maintainer Benchmark Path`, and `Default Supported Deployment Path`: all four owned lanes must stay green together before the Stage 9 default-execution-path umbrella can be treated as closed.

## Public CLI And Build Performance Claims

For Stage 9, the public CLI/build performance contract is intentionally narrow until named baseline targets and archived release evidence exist.

The current public claim surface includes only three maintained lanes: the shipped `vj` / `release-*` wrappers build the canonical `src/main.cpp` CLI through `-Doptimize=ReleaseFast`; `zig build bench` is the default maintainer proof lane for overall CLI/build performance evidence from a source checkout; and `zig build bench-parser` or another `bench-*` command is public only when the surrounding claim stays explicitly scoped to that named subsystem benchmark.

Do not turn those lanes into unscoped numeric promises yet: no public doc or release note may claim build latency, startup speed, parser speed, or whole-product throughput figures unless the exact statement points at recorded evidence from the matching owned benchmark lane.

Treat `zig build bench-cpp -Dgoogle-benchmark=true`, `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `scripts/benchmarks/express_perf.sh`, and `-Dinstall_bench_tools=true` as maintainer or perf-lab tooling only; they do not define public CLI/build performance claims until a future change promotes them together with release evidence and an explicit support statement.

If a public-facing document needs one concrete CLI/build performance example before broader baselines exist, point at `zig build bench` first or at one explicitly named `bench-*` sub-benchmark whose scope matches the claim exactly.

Run `make check-release-cli-build-performance-claims` after editing this section, `build.zig` benchmark ownership, the default `benchmark` Makefile entrypoint, or public CLI/build performance wording so the claim boundary stays tied to the real canonical benchmark graph.

## Public Runtime And Stdlib Performance Claims

For Stage 9, the public runtime/stdlib performance contract is intentionally narrower than the broader implementation story until named baseline targets and archived release evidence exist.

The current public claim surface includes only three maintained lanes: `zig build bench-runtime` for runtime throughput/startup behavior on the canonical C++ runtime surfaces in `src/runtime/*.cpp` and `src/vm/*.cpp`; `zig build -Dmimalloc=true bench-memory` for allocator and RSS claims on the shipped allocator facade; and one explicitly named stdlib-heavy benchmark or smoke lane only when the surrounding claim stays scoped to that exact command and module family.

Do not turn those lanes into generic product-wide promises: no public doc or release note may claim low startup overhead, low memory usage, fast JSON/package/config/stdlib throughput, or broad runtime competitiveness unless the exact statement points at recorded evidence from the matching owned benchmark lane.

Treat `benchmarks/benchmark_cpp20.json`, `benchmarks/benchmark_dispatch.json`, `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, and ad-hoc local perf notes as maintainer evidence or internal comparison material only; they do not define public runtime/stdlib performance claims until a future change promotes them together with release evidence and an explicit support statement.

If a public-facing document needs one concrete runtime/stdlib performance example before broader baselines exist, point at `zig build bench-runtime`, `zig build -Dmimalloc=true bench-memory`, or one explicitly named stdlib-heavy benchmark command whose scope matches the claim exactly.

Run `make check-release-runtime-stdlib-performance-claims` after editing this section, `build.zig` runtime/memory benchmark ownership, public runtime/stdlib performance wording, or the related README/FAQ claim surfaces so the public claim boundary stays tied to the real canonical benchmark graph.

## Public Express, Web, And Perf-Lab Performance Claims

For Stage 9, there is no public Express/web performance claim surface yet.

Treat latency, throughput, concurrency, keep-alive, router-scaling, and deployment-shape statements for VJ Express as internal-only until one exact release lane records archived evidence for the same claim with hardware, build, commit, and pass-threshold metadata.

Do not let public docs or release notes imply web-server competitiveness, route-dispatch scalability, production gateway capacity, or generic "fast Express backend" positioning from perf-lab artifacts alone.

Treat `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, `benchmarks/express/routerProfile.vj`, `examples/express/benchRadixRouter.vj`, and similar keep-alive/router profile paths as perf-lab or maintainer-only tooling; they do not define public performance claims until a future change promotes one exact lane together with release evidence and an explicit support statement.

If a public-facing document must mention Express/web performance before that promotion exists, limit the wording to "experimental/perf-lab measurement exists" and point back to this section instead of implying a supported public baseline.

Run `make check-release-express-web-performance-claims` after editing this section, `docs/express/vj-express-framework.md`, perf-lab benchmark manifests/scripts, or any public Express/web performance wording so the internal-only boundary stays executable.

## Public Node/Go-Class Competitiveness Claim Boundary

For Stage 9, VJ does not yet have a public Node/Go-class competitiveness claim.

Do not let public docs, release notes, benchmark summaries, or Express/framework comparisons imply that VJ already matches or beats Node-, Go-, or similar production-runtime/toolchain classes unless the exact claim points at current archived evidence from the matching owned benchmark lane and the same change promotes that scope explicitly.

Comparative architecture language is still allowed when it describes product shape or ownership boundaries, but it must stay descriptive rather than promotional until a later release owner promotes a measured competitiveness claim.

Treat broad phrases such as faster-than-Node, Go-class throughput, web-server competitiveness, or production-gateway capacity as internal-only positioning unless a named Stage 9 benchmark archive entry and release owner explicitly back that exact scope.

Run `make check-release-competitiveness-claims` after editing this section, public maturity/performance wording, release-note competitiveness language, or the Stage 9 queue item for competitiveness claims so the owner boundary stays executable.

## Stage 9 Public Performance Claims To Benchmark Evidence Map

For Stage 9, every public performance-facing claim family must map to one current benchmark-evidence owner before public docs, release notes, or candidate reviews use it as product truth.

Use this section as the aggregate release-owner map for that boundary: the narrower public-claim sections above still own their exact wording, but those sections must route through the current benchmark archive and named benchmark-owner lanes below instead of standing alone.

| Public claim family | Canonical wording owner | Current benchmark-evidence owner | Current archive / gate owner |
| --- | --- | --- | --- |
| CLI/build performance claims | `docs/project/RELEASE.md#public-cli-and-build-performance-claims` | `zig build bench` for the default CLI/build lane, plus one explicitly scoped `zig build bench-parser` or other `bench-*` command when the claim stays on that exact subsystem lane | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive` |
| Runtime/stdlib throughput, startup, and memory claims | `docs/project/RELEASE.md#public-runtime-and-stdlib-performance-claims` | `zig build bench-runtime`, `zig build -Dmimalloc=true bench-memory`, or one explicitly named stdlib-heavy benchmark command when the claim stays scoped to that exact lane | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive` |
| Express/web performance positioning | `docs/project/RELEASE.md#public-express-web-and-perf-lab-performance-claims` | No public Express/web benchmark lane is promoted yet; `zig build bench-express` remains internal-only until one exact release lane is promoted with archived evidence | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist` |
| Node/Go-class competitiveness wording | `docs/project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary` | No broad competitiveness lane is promoted yet; any future public competitiveness claim must cite the exact owned benchmark lane promoted for that same scope | `docs/completed/stage9-benchmark-evidence.md` plus `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` |

When a public claim also implies RC/GA significance, cite the centralized gate owner `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` together with the current snapshot in `docs/completed/stage9-benchmark-evidence.md` instead of restating lane-local blocker logic in public-facing docs.

Do not substitute `scripts/loop/stage9-loop-state.md`, PR comments, local shell history, perf-lab manifests, or ad-hoc spreadsheets for this aggregate map; if a public claim family changes scope, update this section, the matching narrower owner section, the current archive/gate owner, and the focused checker together.

Run `make check-release-public-performance-claims-map` after editing this section, any of the narrower public performance-claim owner sections above, `docs/completed/stage9-benchmark-evidence.md`, or contributor-facing wording about public performance evidence so the aggregate map stays executable.

## Stage 9 Long-Running Stdlib Validation Tiers

For Stage 9, long-running but important stdlib-backed scenarios must stay on explicit validation tiers instead of disappearing behind silent batch exclusions or perf-lab-only shorthand.

| Validation tier | Owner command or lane | Current scenarios | Release meaning |
| --- | --- | --- | --- |
| Quick correctness | `zig build test-w15-backend` | Default assert-backed release proofs collected from `tests/**/test_*.vj` after helper-library, stress-only, profile-only, and proof-contract filters | Default focused regression lane for per-turn release correctness |
| Long-running correctness | `zig build test-w15-backend-long` | Week 15 long-running Codegen+VM validation, including profile-heavy `.vj` proofs that still need correctness coverage outside the quick lane | Maintained non-quick correctness lane; still release evidence, but not the default per-turn proof path |
| Representative stdlib/app benchmark | `zig build bench-json`; `zig build bench-express` | JSON-heavy stdlib regressions plus the named Express/web workloads `express/run_router_profile_matrix`, `express/run_small_prod_app_cycle`, and `express/run_nested_router_error_cycle` | Representative benchmark evidence for stdlib-heavy and app-like behavior without promoting a public performance claim by itself |
| Release-only candidate evidence | `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` | `express/run_small_prod_app_cycle`; `express/run_nested_router_error_cycle` | RC/GA-blocking candidate evidence lane for realistic Express/app-shaped slow paths |
| Perf-lab watchpoint | `express/run_router_profile_matrix` on the canonical Express comparison lane | Historical `testRouter_profile.vj` follow-up now owned by `benchmarks/express/routerProfileBench.vj` and tracked as router/profile-heavy watchpoint coverage | Explicit non-blocking watchpoint until a later owner promotes it into release-blocking evidence |

Historical `benchmarks/express/routerProfileBench.vj` is not a silent quick-lane exclusion and is not unnamed skipped residue. Its current Stage 9 release-truth owner is `benchmarks/express/routerProfileBench.vj` on the canonical `zig build bench-express` C++ benchmark lane, where it appears as the named comparison workload `express/run_router_profile_matrix` and remains an explicit perf-lab watchpoint until a later owner promotes it.

On the current release line, this historical router/profile follow-up does not participate in `zig build test-w15-backend` or `zig build test-w15-backend-long`: `_profile.vj` paths stay outside the quick/long Week 15 correctness collectors, and the maintained runnable owner remains `benchmarks/express/routerProfileBench.vj` on `zig build bench-express`.

On the current release line, this router/profile lane is not RC/GA-blocking release-only validation: only `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` currently use the canonical Express comparison lane as release evidence, while `express/run_router_profile_matrix` stays a non-blocking perf-lab watchpoint until a later owner promotes it.

If a later owner promotes `express/run_router_profile_matrix` into release-only validation, the same change must update this release owner, `docs/CONTRIBUTING.md`, and the focused `make check-release-router-profile-truth` evidence lane together before the promotion is claimed.

`express/run_small_prod_app_cycle` is the current realistic stdlib-backed application validation flow on a release-evidence lane beyond isolated function tests: it stays on the canonical `benchmarks/bench_express.cpp` C++ benchmark owner, runs the checked-in `benchmarks/express/smallProdAppBench.vj` workload, and remains RC/GA-blocking candidate evidence on the `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane instead of being demoted to perf-lab-only or generic benchmark residue.

On the current release line, `express/run_small_prod_app_cycle` is also the explicit owner for app/router composition plus handler/params coverage on that canonical Express comparison lane: `benchmarks/express/smallProdAppBench.vj` keeps the mounted app/router shape, route-param extraction, query/header parsing, and handler dispatch on the same named C++ benchmark workload instead of leaving those behaviors implied by helper-only regressions or secondary Express fixtures.

For the current Stage 9 product item `Validate at least one realistic application flow beyond examples`, the chosen candidate application proof stays on `express/run_small_prod_app_cycle` under that same canonical `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` lane; do not substitute `examples/**`, helper-only regressions, or secondary smoke fixtures as the release-facing application proof without updating this owner and the focused checker in the same change.

`express/run_nested_router_error_cycle` stays on that same realistic stdlib-backed release-evidence lane as the second maintained app-shaped slow path, using `benchmarks/express/nestedRouterErrorBench.vj` on the canonical `benchmarks/bench_express.cpp` owner so nested routing plus error-path behavior is represented by named candidate evidence rather than only isolated helper or function tests.

On the current release line, `express/run_nested_router_error_cycle` is also the explicit owner for nested-routing plus error-path coverage on that canonical Express comparison lane: `benchmarks/express/nestedRouterErrorBench.vj` keeps mounted nested-router dispatch, route-local error propagation, and terminal error-path behavior on the same named C++ benchmark workload instead of leaving those release-truth claims implied by isolated router helpers or secondary middleware regressions.

On the current release line, profile-heavy Express follow-up stays explicitly split across those same lanes instead of floating as implied residue: `express/run_router_profile_matrix` remains the profile-heavy perf-lab watchpoint on the canonical Express comparison owner, while only `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` remain RC/GA-blocking candidate evidence there until a later owner promotes the profile-heavy lane.

If this router/profile watchpoint regresses on the current release line, archive that status in `docs/completed/stage9-benchmark-evidence.md` and track the repair work, but do not relabel the lane as generic skipped residue or quick-lane release evidence in the same turn.

Do not silently treat long-running `.vj` proofs, benchmark-owned stdlib scenarios, or router/profile-heavy follow-up as generic "skipped" residue once they leave the quick lane. Each such scenario must point at one of the validation tiers above, or this Stage 9 product lane is not closed.

## Canonical Router Stdlib-Heavy Lane

Use this block as the single release-governance owner for the Stage 9 product child `router stdlib-heavy repeat-run lane is named and current`.

The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `benchmarks/bench_express.cpp` and ruled out because the maintained router-heavy workload already existed on the current source/build path: `benchmarks/express/routerProfileBench.vj` already ran through the canonical C++ benchmark executable and surfaced as `express/run_router_profile_matrix` on `zig build bench-express`.

The canonical closure proof for this child is `make check-release-router-stdlib-heavy-lane`.

That focused proof must confirm `zig build bench-router-stdlib-heavy` stays bound to `benchmarks/express/routerProfileBench.vj` and the named workload `express/run_router_profile_matrix`, without widening this turn into a stress/repeat-run execution lane or promoting the perf-lab watchpoint into a public Express/web performance claim.

Run `make check-release-router-stdlib-heavy-lane` after editing `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/express/routerProfileBench.vj`, `docs/stages/stage9-product-release-todo.md`, or this section so the named router stdlib-heavy lane stays executable.

Run `make check-release-router-profile-truth` after editing the router/profile release-truth wording, the quick/long Week 15 `_profile.vj` exclusion policy, or the canonical `bench-express` router-profile owner so the current quick-vs-perf decision stays executable.

Run `make check-release-stdlib-validation-tiers` after editing this section, `tests/integration/test_w15_backend_run_batch.cpp`, `build.zig` validation-lane ownership, or contributor-facing wording about long-running stdlib validation so the tier map stays tied to the real owner lanes.

## Canonical JSON Stdlib-Heavy Lane

Use this block as the single release-governance owner for the Stage 9 product child `JSON stdlib-heavy repeat-run lane is named and current`.

The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `benchmarks/bench_json.cpp` and ruled out because the maintained JSON-heavy workloads already existed on the current source/build path: `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` already ran through the canonical C++ benchmark executable and surfaced as `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression` on `zig build bench-json`.

The canonical closure proof for this child is `make check-release-json-stdlib-heavy-lane`.

That focused proof must confirm `zig build bench-json-stdlib-heavy` stays bound to `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` on the named workloads `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression`, without widening this turn into a stress/repeat-run execution lane or swapping the owner to shell wrappers.

Run `make check-release-json-stdlib-heavy-lane` after editing `build.zig`, `benchmarks/bench_json.cpp`, the Stage 9 JSON stdlib-heavy child, or this section so the named JSON stdlib-heavy lane stays executable.

## Canonical Package Stdlib-Heavy Lane

Use this block as the single release-governance owner for the Stage 9 product child `package stdlib-heavy repeat-run lane is named and current`.

The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `src/package/package.cpp` and ruled out because the maintained package-heavy workloads already existed on the current source/build path: `zig build test-package` already executed the lower-level lockfile/install package-runtime proofs in `tests/package/test_package.cpp` and the real `vjpm` CLI dependency flows in `tests/package/test_vjpm.cpp` on the same canonical C++ owner lane.

The canonical closure proof for this child is `make check-release-package-stdlib-heavy-lane`.

That focused proof must confirm `zig build test-package-stdlib-heavy` stays bound to `tests/package/test_package.cpp` plus `tests/package/test_vjpm.cpp`, with the maintained package-heavy proofs still covering lockfile/transitive install behavior and real `vjpm` install/add/update/list/run flows, without widening this turn into a stress/repeat-run execution lane or pretending the package watchpoint is only a docs note.

Run `make check-release-package-stdlib-heavy-lane` after editing `build.zig`, `src/package/package.cpp`, `tests/package/test_package.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 package stdlib-heavy child, or this section so the named package stdlib-heavy lane stays executable.

## Canonical Config Parsing Stdlib-Heavy Lane

Use this block as the single release-governance owner for the Stage 9 product child `config parsing stdlib-heavy repeat-run lane is named and current`.

The `VJ Language C++ source-layer root cause` was checked first in `build.zig` and `src/package/vjpm.cpp` and ruled out because the maintained config-parsing workloads already existed on the current source/build path: `zig build test-vjpm` already executed the real `vjpm` registry/config parsing proofs in `tests/package/test_vjpm.cpp`, including `VJPM_REGISTRY=file://...` focused validation, registry refresh on update, and fail-closed rejection of non-file registry values on the same canonical C++ owner lane.

The canonical closure proof for this child is `make check-release-config-parsing-stdlib-heavy-lane`.

That focused proof must confirm `zig build test-config-parsing-stdlib-heavy` stays bound to `tests/package/test_vjpm.cpp`, with the maintained config-parsing proofs still covering `VJPM_REGISTRY=file://...` ingestion, clean-project registry refresh, and fail-closed non-file registry rejection on the real `vjpm` binary surface, without widening this turn into a stress/repeat-run execution lane or pretending the config watchpoint is only a docs note.

Run `make check-release-config-parsing-stdlib-heavy-lane` after editing `build.zig`, `src/package/vjpm.cpp`, `tests/package/test_vjpm.cpp`, the Stage 9 config parsing stdlib-heavy child, or this section so the named config parsing stdlib-heavy lane stays executable.

## Canonical Stdlib-Heavy Repeat-Run Coverage Closure Lane

Use this block as the single release-governance owner for the Stage 9 product parent `Add repeated-run coverage for stdlib-heavy scenarios such as router, JSON, package, and config parsing flows`.

The `VJ Language C++ source-layer root cause` was checked first again in `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/bench_json.cpp`, `src/package/package.cpp`, and `src/package/vjpm.cpp` and ruled out because the maintained stdlib-heavy owner lanes were already real on the current source/build path: `make check-release-router-stdlib-heavy-lane`, `make check-release-json-stdlib-heavy-lane`, `make check-release-package-stdlib-heavy-lane`, and `make check-release-config-parsing-stdlib-heavy-lane` already kept the router, JSON, package, and config parsing watchpoints executable on named no-stress lanes.

The canonical closure proof for this parent is `make check-release-stdlib-heavy-repeat-run-coverage`.

That aggregate proof must keep the named router, JSON, package, and config parsing stdlib-heavy lanes green together so this parent closes on one maintained no-stress owner instead of staying open behind already-closed child lanes or drifting back to loop-history reconstruction.

Run `make check-release-stdlib-heavy-repeat-run-coverage` after editing `build.zig`, `benchmarks/bench_express.cpp`, `benchmarks/bench_json.cpp`, `src/package/package.cpp`, `src/package/vjpm.cpp`, `tests/package/test_package.cpp`, `tests/package/test_vjpm.cpp`, `docs/stages/stage9-product-release-todo.md`, or this section so the parent closure stays executable.

## Current Stage 9 Stdlib Support Levels

For the current public prerelease line, stdlib support levels must use the same customer-facing tier names as the Stage 9C Express contract: `GA`, `Beta`, and `experimental`.

Do not imply that a stdlib surface is `GA` just because code exists in-tree. If a module or helper family is not listed below as `GA`, treat it as `Beta-only` or `experimental` until the same change also promotes its release evidence and public contract.

| Surface | Current tier | Current release-truth owner |
| --- | --- | --- |
| Built-in `std/io` namespace import plus `std/array`, `std/collections`, `std/crypto`, `std/fs`, `std/json`, `std/math`, `std/net`, `std/re`, `std/string`, and `std/time` | GA | Current release evidence already depends on these modules across `zig build test-w15-backend`, `zig build test-w15-backend-long`, `zig build bench-json`, `zig build bench-express`, and the release install smoke lane |
| `express/mod`, `express/app`, `express/appRoutes`, `express/appServer`, `express/router`, `express/request`, `express/response`, and `express/middleware` | GA | Owned by `docs/stages/stage9c-express-commercial-readiness.md#express-api-tier-matrix` and mirrored in `stdlib/express/README.md` |
| `express/template`, `std/db`, and `std/http` | Beta-only | Publicly documented and runnable, but they do not yet sit on the first GA support/evidence lane |
| `express/testing`, `radixRouter`, `std/ws`, and `stdlib/testHandlerLib.vj` | Experimental | Validation-only, perf-lab, or internal helper surfaces; not part of the supported customer runtime contract |

Run `make check-release-stdlib-validation-tiers` after editing this section, `stdlib/express/README.md`, `stdlib/std/*.vj`, or contributor-facing wording about current stdlib support levels so the support-tier map stays tied to the current release truth.

## Compile Latency Baseline Target

For Stage 9, the first published compile-latency baseline target is the parser/front-end lane owned by `zig build bench-parser`.

Treat this as the canonical compile-latency owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-parser` C++ benchmark path, and the checked-in `benchmarks/benchmark_parser_cpp20.json` snapshot is the bootstrap baseline artifact for parser/front-end latency and throughput comparisons.

The Stage 9 compile-latency target is conservative on purpose: when maintainers refresh this lane on the same host class, `parser/1000_declarations` and `parser/500_calls` should not regress by more than 5% from the checked-in baseline in either mean latency or throughput before RC/GA evidence is claimed.

Do not substitute `tools/benchmark/run_benchmark.sh`, ad-hoc shell timing, `benchmarks/baseline.json`, lexer-only benchmark snapshots, or whole-product anecdotes for this compile-latency owner; those may remain maintainer aids, but they do not publish the Stage 9 compile-latency target unless the same change updates this section, the convenience entrypoint, and the focused checker together.

Use `make bench-parser` only as a thin convenience wrapper around `zig build bench-parser`; the build step itself remains the owner, and public compile-latency wording must point at that owned lane plus the checked-in parser baseline artifact instead of a secondary shell harness.

Run `make check-release-compile-latency-baseline` after editing this section, `build.zig` parser benchmark ownership, `Makefile`'s `bench-parser` entrypoint, or parser/front-end compile-latency wording so the published baseline target stays tied to one canonical benchmark lane.

When maintainers need a current C++20 migration comparison instead of the bootstrap target alone, use the same owned parser lane with `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json`; this keeps the comparison on the canonical C++ benchmark owner instead of drifting onto shell timing or a secondary harness.

Run `make check-release-compile-latency-comparison` after editing `benchmarks/bench_parser.cpp`, the parser baseline artifact, or parser comparison wording so the owned parser lane still emits baseline-aware comparison results for the published `parser/1000_declarations` and `parser/500_calls` claims.

## Runtime Throughput Baseline Target

For Stage 9, the first published runtime throughput baseline target is the canonical `zig build bench-runtime` lane.

Treat this as the canonical runtime-throughput owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-runtime` C++ benchmark path, and the checked-in `benchmarks/benchmark_runtime_cpp20.json` snapshot is the bootstrap baseline artifact for runtime-throughput comparisons on representative runtime-owner workloads.

The Stage 9 runtime-throughput target is conservative on purpose: when maintainers refresh this lane on the same host class, `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, `Property lookup`, and `Push/Pop throughput` should not regress by more than 5% in ops/sec from the checked-in baseline before RC/GA evidence is claimed.

Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `benchmarks/baseline.json`, `benchmarks/benchmark_cpp20.json`, ad-hoc shell timing, or startup/memory anecdotes for this runtime-throughput owner; those may remain maintainer aids, but they do not publish the Stage 9 runtime-throughput target unless the same change updates this section, the convenience entrypoint, and the focused checker together.

Use `make bench-runtime` only as a thin convenience wrapper around `zig build bench-runtime`; the build step itself remains the owner, and public runtime-throughput wording must point at that owned lane plus the checked-in runtime baseline artifact instead of a secondary shell harness.

Run `make check-release-runtime-throughput-baseline` after editing this section, `build.zig` runtime benchmark ownership, `Makefile`'s `bench-runtime` entrypoint, or runtime-throughput wording so the published baseline target stays tied to one canonical benchmark lane.

When maintainers need a current C++20 migration comparison instead of the bootstrap target alone, use the same owned runtime lane with `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json`; this keeps the comparison on the canonical C++ benchmark owner instead of drifting onto shell timing or a secondary harness.

Run `make check-release-runtime-throughput-comparison` after editing `benchmarks/runtime_bench.cpp`, the runtime baseline artifact, or runtime-throughput comparison wording so the owned runtime lane still emits baseline-aware comparison results for the published `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, `Property lookup`, and `Push/Pop throughput` claims.

## Runtime Startup Baseline Target

For Stage 9, the first published startup-overhead baseline target is the canonical `zig build bench-runtime` lane.

Treat this as the canonical startup-overhead owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-runtime` C++ benchmark path, and the checked-in `benchmarks/benchmark_runtime_startup_cpp20.json` snapshot is the bootstrap baseline artifact for startup-latency comparisons on the runtime-core bootstrap workload that initializes and tears down `GenGC`, `FastAllocator`, and `ShapeRegistry` in the owned runtime lane.

The Stage 9 startup-overhead target is conservative on purpose: when maintainers refresh this lane on the same host class, `Runtime core bootstrap` should not regress by more than 5% in mean startup latency from the checked-in baseline before RC/GA evidence is claimed.

Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `benchmarks/baseline.json`, `benchmarks/benchmark_cpp20.json`, ad-hoc shell timing, or startup anecdotes outside `benchmarks/runtime_bench.cpp` for this startup-overhead owner; those may remain maintainer aids, but they do not publish the Stage 9 startup-overhead target unless the same change updates this section, the convenience entrypoint, and the focused checker together.

Use `make bench-runtime` only as a thin convenience wrapper around `zig build bench-runtime`; the build step itself remains the owner, and public startup-overhead wording must point at that owned lane plus the checked-in runtime startup baseline artifact instead of a secondary shell harness.

Run `make check-release-runtime-startup-baseline` after editing this section, `build.zig` runtime benchmark ownership, `Makefile`'s `bench-runtime` entrypoint, or startup-overhead wording so the published baseline target stays tied to one canonical benchmark lane.

When maintainers need a current C++20 migration comparison instead of the bootstrap target alone, use the same owned runtime lane with `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json`; this keeps the comparison on the canonical C++ benchmark owner instead of drifting onto shell timing or a secondary harness.

Run `make check-release-runtime-startup-comparison` after editing `benchmarks/runtime_bench.cpp`, the runtime startup baseline artifact, or startup-overhead comparison wording so the owned runtime lane still emits baseline-aware comparison results for the published `Runtime core bootstrap` claim.

## Memory Usage Baseline Target

For Stage 9, the first published memory-usage baseline target is the canonical `zig build -Dmimalloc=true bench-memory` lane.

Treat this as the canonical memory-usage owner until a broader release archive replaces it: the benchmark step stays on `build.zig`'s `bench-memory` C++ benchmark path backed by `benchmarks/bench_memory.cpp`, runs with `-Dmimalloc=true` to match the checked-in baseline allocator, and the checked-in `benchmarks/benchmark_memory_cpp20.json` snapshot is the bootstrap baseline artifact for allocator-throughput and workload-end RSS comparisons on representative allocator workloads.

The Stage 9 memory-usage target is conservative on purpose: when maintainers refresh this lane on the same host class, `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` should not regress by more than 5% in workload-end RSS delta from the checked-in baseline before RC/GA evidence is claimed.

Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, `benchmarks/baseline.json`, `benchmarks/benchmark_cpp20.json`, ad-hoc shell timing, or allocator anecdotes outside `benchmarks/bench_memory.cpp` for this memory-usage owner; those may remain maintainer aids, but they do not publish the Stage 9 memory-usage target unless the same change updates this section, the convenience entrypoint, and the focused checker together.

Use `make bench-memory` only as a thin convenience wrapper around `zig build -Dmimalloc=true bench-memory`; the build step itself remains the owner, and public memory-usage wording must point at that owned lane plus the checked-in memory baseline artifact instead of a secondary shell harness.

Run `make check-release-memory-usage-baseline` after editing this section, `build.zig` memory benchmark ownership, `Makefile`'s `bench-memory` entrypoint, or memory-usage wording so the published baseline target stays tied to one canonical benchmark lane.

When maintainers need a current C++20 migration comparison instead of the bootstrap target alone, use the same owned memory lane with `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json`; this keeps the comparison on the canonical C++ benchmark owner instead of drifting onto shell timing or a secondary harness.

Run `make check-release-memory-usage-comparison` after editing `benchmarks/bench_memory.cpp`, the memory baseline artifact, or memory-usage comparison wording so the owned memory lane still emits baseline-aware RSS comparison results for the published `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` claims.

Run `make check-release-cpp20-migration-comparisons` after editing any of the four Stage 9 C++20 migration comparison lanes below, their benchmark-owner commands, checked-in baseline artifacts, or public comparison wording.

Treat `make check-release-cpp20-migration-comparisons` as the aggregate closure lane for the parser/front-end compile-latency, runtime-throughput, startup-overhead, and memory-usage C++20 migration comparisons: all four owned comparison lanes must stay green together before the Stage 9 C++20 migration-comparison umbrella can be treated as closed.

Run `make check-release-performance-baseline-targets` after editing any of the four Stage 9 baseline-target sections below, their benchmark-owner commands, checked-in bootstrap baseline artifacts, or public baseline-target wording.

Treat `make check-release-performance-baseline-targets` as the aggregate closure lane for `Compile Latency Baseline Target`, `Runtime Throughput Baseline Target`, `Runtime Startup Baseline Target`, and `Memory Usage Baseline Target`: all four owned baseline lanes must stay green together before the Stage 9 baseline-target umbrella can be treated as closed.

Run `make check-release-representative-benchmark-suites` after editing any of the four representative benchmark-suite sections below, their benchmark-owner commands, or maintainer-facing wording about which real product-like Stage 9 scenarios stay on the canonical benchmark lane.

Treat `make check-release-representative-benchmark-suites` as the aggregate closure lane for `Representative CLI Benchmark Suite`, `Representative Module-Heavy Benchmark Suite`, `Representative JSON-Heavy Stdlib Benchmark Suite`, and `Representative Express/Web Benchmark Suite`: all four owned suites must stay green together before the Stage 9 representative-benchmark umbrella can be treated as closed.

## Representative CLI Benchmark Suite

For Stage 9, the representative CLI benchmark suite on the canonical benchmark lane is `zig build bench-cli`.

Treat this suite as the owned front-end CLI evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-cli` through `benchmarks/bench_cli.cpp`, and the suite measures `cli/lex_large_fixture`, `cli/parse_large_fixture`, `cli/parse_hello_world`, and `cli/parse_basic_module_import` against shipped examples and fixtures that mirror `vj lex` plus checkout `vj run` / `vj build` source-loading work.

Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, ad-hoc shell timing, or perf-lab router scripts for this representative CLI suite; those may remain maintainer aids, but they do not close the Stage 9 CLI-suite checkbox unless the same change updates this section, the canonical `bench-cli` step, and the focused checker together.

Use `make bench-cli` only as a thin convenience wrapper around `zig build bench-cli`; the build step itself remains the owner, and maintainer-facing CLI benchmark wording must point at that owned lane instead of a secondary script wrapper.

Run `make check-release-cli-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_cli.cpp`, the suite fixtures/examples, or maintainer-facing CLI benchmark wording so the representative CLI suite stays tied to one canonical benchmark lane.

## Representative Module-Heavy Benchmark Suite

For Stage 9, the representative module-heavy benchmark suite on the canonical benchmark lane is `zig build bench-module`.

Treat this suite as the owned module-heavy evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-module` through `benchmarks/bench_module.cpp`, and the suite measures `modules/compile_two_hop_import`, `modules/compile_three_hop_import`, `modules/compile_diamond_import`, `modules/compile_entry_phase_import`, and `modules/compile_callback_ref_import` against the checked-in `tests/module/workstream2` import graphs that mirror current loader-owned parse/semantic/IR module ordering in the VJ Language C++ source layer.

Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, ad-hoc shell timing, or perf-lab router scripts for this representative module-heavy suite; those may remain maintainer aids, but they do not close the Stage 9 module-heavy benchmark checkbox unless the same change updates this section, the canonical `bench-module` step, and the focused checker together.

Use `make bench-module` only as a thin convenience wrapper around `zig build bench-module`; the build step itself remains the owner, and maintainer-facing module benchmark wording must point at that owned lane instead of a secondary script wrapper.

Run `make check-release-module-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_module.cpp`, or the module-heavy workload fixtures so the representative module-heavy suite stays tied to one canonical benchmark lane.

## Representative JSON-Heavy Stdlib Benchmark Suite

For Stage 9, the representative JSON-heavy stdlib benchmark suite on the canonical benchmark lane is `zig build bench-json`.

Treat this suite as the owned JSON-heavy stdlib evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-json` through `benchmarks/bench_json.cpp`, and the suite measures `json/run_native_values_regression`, `json/run_sibling_exports_regression`, and `json/run_binary_safety_regression` against the checked-in `std/json`-heavy regressions `tests/bugs/testJsonNativeValuesRegression.vj`, `tests/bugs/testJsonSiblingExports.vj`, and `tests/express/testStringJsonBinarySafetyRegression.vj` that mirror current parse/stringify/object-array/native-value behavior in the VJ Language C++ source layer.

Do not substitute `tools/benchmark/run_benchmark.sh`, `scripts/benchmarks/bench_regression.sh`, ad-hoc shell timing, or Express/web perf-lab scripts for this representative JSON-heavy stdlib suite; those may remain maintainer aids, but they do not close the Stage 9 JSON-heavy benchmark checkbox unless the same change updates this section, the canonical `bench-json` step, and the focused checker together.

Use `make bench-json` only as a thin convenience wrapper around `zig build bench-json`; the build step itself remains the owner, and maintainer-facing JSON benchmark wording must point at that owned lane instead of a secondary script wrapper.

Run `make check-release-json-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_json.cpp`, or the JSON-heavy workload fixtures so the representative JSON-heavy stdlib suite stays tied to one canonical benchmark lane.

## Representative Express/Web Benchmark Suite

For Stage 9, the representative Express/web benchmark suite on the canonical benchmark lane is `zig build bench-express`.

Treat this suite as the owned Express/web evidence slice under the default `zig build bench` graph: `build.zig` wires `bench-express` through `benchmarks/bench_express.cpp`, and the suite measures `express/run_router_profile_matrix`, `express/run_small_prod_app_cycle`, and `express/run_nested_router_error_cycle` against the checked-in `benchmarks/express/routerProfileBench.vj`, `benchmarks/express/smallProdAppBench.vj`, and `benchmarks/express/nestedRouterErrorBench.vj` workloads that mirror current router-dispatch, small production-style app, and nested error-path behavior on the VJ Language C++ source layer.

Do not substitute `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, ad-hoc shell timing, or public performance wording for this representative Express/web suite; those may remain perf-lab or policy aids, but they do not close the Stage 9 Express/web benchmark checkbox unless the same change updates this section, the canonical `bench-express` step, and the focused checker together.

Use `make bench-express` only as a thin convenience wrapper around `zig build bench-express`; the build step itself remains the owner, and maintainer-facing Express/web benchmark wording must point at that owned lane instead of a secondary script wrapper or perf-lab manifest.

This representative suite does not promote a public Express/web performance claim by itself: the public claim boundary remains the internal-only contract in `Public Express, Web, And Perf-Lab Performance Claims` until archived release evidence explicitly promotes one exact lane.

The checked-in `benchmarks/benchmark_express_cpp20.json` baseline is valid only when `python3 scripts/archive/refactor/archive_express_benchmark_baseline.py --check` confirms the canonical workload hashes, benchmark-owner hash, command, build mode, host identity, toolchain version, source commit, and collection time. Refresh it only by capturing the exact canonical workload with at least five measured iterations and two warmups, then archiving that raw JSON through `scripts/archive/refactor/archive_express_benchmark_baseline.py`; never hand-edit timing or provenance fields.

Run `make check-release-express-benchmark-suite` after editing this section, `build.zig` benchmark ownership, `benchmarks/bench_express.cpp`, or the owned Express/web workloads so the representative Express/web suite stays tied to one canonical benchmark lane.

## Express/Web Slow-Path Comparison Lane

Use `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json` when Stage 9 needs a current router/profile-facing slow-path comparison instead of the bootstrap benchmark suite alone.

Before treating a result as RC/GA evidence, run `python3 scripts/archive/refactor/archive_express_benchmark_baseline.py --check --require-current-host`; the comparison host must match the archived baseline host and the fixture and benchmark-owner hashes must match. A comparison against a legacy, hand-edited, cross-host, or fixture-mismatched snapshot is invalid evidence rather than a performance regression.

Treat this comparison lane as the same owned `benchmarks/bench_express.cpp` C++ benchmark path, not as a perf-lab shell wrapper: the checked-in `benchmarks/benchmark_express_cpp20.json` snapshot is the bootstrap baseline artifact, and the comparison must stay on `express/run_router_profile_matrix`, `express/run_small_prod_app_cycle`, and `express/run_nested_router_error_cycle` so the router/profile, small production-style app, and nested error-path lanes surface as named comparison results on the canonical benchmark owner.

Do not substitute `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, ad-hoc local notes, or public marketing wording for this slow-path comparison lane. Those may remain maintainer or perf-lab aids, but they do not close the Stage 9 slow-path-identification work unless the same change updates this section, the checked-in Express baseline artifact, and the focused checker together.

This lane still stays on the internal-only Express/web performance boundary: the goal here is to make real-user-visible slow paths show up as tracked release evidence, not to promote a public Express/web competitiveness claim.
Current internal-only slow-path ordering: `express/run_router_profile_matrix > express/run_small_prod_app_cycle > express/run_nested_router_error_cycle`.
Treat that ordering as the checked-in baseline ordering for the owned comparison lane, not as a public performance promise: it records the current Stage 9 maintainer evidence shape for these named slow-path workloads and must not be restated as a public throughput, latency, or competitiveness claim until a later release-evidence promotion explicitly says so.
RC/GA-blocking workloads on this lane: `express/run_small_prod_app_cycle`, `express/run_nested_router_error_cycle`.
Perf-lab-only watchpoint on this lane until a later public Express/web performance promotion: `express/run_router_profile_matrix`.
Until a later public Express/web claim exists, only the RC/GA-blocking workloads above use this lane's regression status as release evidence; the router/profile watchpoint stays on internal-only follow-up even when it crosses the same local comparison threshold.

Run `make check-release-express-slow-path-comparison` after editing `benchmarks/bench_express.cpp`, `benchmarks/benchmark_express_cpp20.json`, the owned Express/web workloads, or this comparison wording so the router/profile-facing comparison lane stays baseline-aware on the canonical benchmark owner.

## Stage 9 Benchmark Evidence Archive

For Stage 9, the canonical benchmark evidence archive path is `docs/completed/stage9-benchmark-evidence.md`.

Treat this archive as the stable release-evidence index for the named benchmark-owner lanes that already back the current Stage 9 performance policy:

- `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json`
- `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json`
- `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json`
- `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json`
- `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json`

The archive records which checked-in baseline artifact each lane uses and whether the lane currently serves a published baseline target, a C++20 migration comparison, or the internal-only Express/web slow-path evidence boundary.

Do not substitute `scripts/loop/stage9-loop-state.md`, PR comments, local shell history, `benchmarks/results/`, `benchmarks/express_performance_manifest.json`, or other ad-hoc notes for this archive when updating Stage 9 benchmark evidence; those may still aid maintainer work, but they do not replace the canonical archive unless the same change updates this section, the archive doc, and the focused checker together.

Run `make check-release-benchmark-evidence-archive` after editing this section, `docs/completed/stage9-benchmark-evidence.md`, or the named benchmark-evidence commands so the tracked evidence archive stays synchronized with the owner lanes.

## Stage 9 RC/GA Performance Regression Thresholds

For Stage 9, RC/GA performance is blocked when any RC/GA-blocking workload on the canonical benchmark-owner lanes crosses its documented threshold on a same-host-class refresh.

Treat this section as the single release-owner summary for threshold decisions across the existing parser/runtime/memory/Express benchmark lanes: the per-lane commands, baseline artifacts, and current snapshots still live in the named owner sections above plus `docs/completed/stage9-benchmark-evidence.md`, but the RC/GA block decision itself must stay centralized here instead of being reconstructed from scattered notes.

RC/GA-blocking thresholds on the current owned lanes:

- Parser/front-end compile latency: `parser/1000_declarations` and `parser/500_calls` must stay within the existing 5% regression guard from `benchmarks/benchmark_parser_cpp20.json`; a worse `status` on either mean latency or throughput blocks RC/GA.
- Runtime throughput: `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, `Property lookup`, and `Push/Pop throughput` must stay within the existing 5% regression guard from `benchmarks/benchmark_runtime_cpp20.json`; a regressed throughput status on any of those workloads blocks RC/GA.
- Runtime startup overhead: `Runtime core bootstrap` must stay within the existing 5% regression guard from `benchmarks/benchmark_runtime_startup_cpp20.json`; a regressed startup status blocks RC/GA.
- Memory usage: `large(64KB)`, `mixed(8B-64KB)`, and `frag(interleaved-32B)` must stay within the existing 5% regression guard from `benchmarks/benchmark_memory_cpp20.json`; a regressed workload-end RSS status on any of those workloads blocks RC/GA.
- Express/web slow-path evidence: `express/run_small_prod_app_cycle` and `express/run_nested_router_error_cycle` must stay `ok` on the canonical `benchmarks/benchmark_express_cpp20.json` comparison lane before RC/GA evidence is claimed; `express/run_router_profile_matrix` remains a perf-lab-only watchpoint and does not block RC/GA by itself on the current release lane.

Use the comparison `status` emitted by the canonical benchmark owners as the gate input, not raw one-off timings or hand-read percentage math from local runs.

Do not substitute `scripts/loop/stage9-loop-state.md`, PR comments, local shell history, ad-hoc spreadsheets, or perf-lab manifests for this threshold owner; if the RC/GA block rule changes, update this section, the matching benchmark-owner section, and the focused checker together.

Run `make check-release-performance-thresholds` after editing this section, the named benchmark-threshold wording in the owner sections above, or contributor-facing RC/GA performance gate wording so the centralized Stage 9 threshold contract stays synchronized with the owned benchmark lanes.

## Stage 9 Performance Requirements Versus Optimization Wishlist

Use this section as the canonical release-owner split between hard Stage 9 product-performance requirements and non-blocking optimization wishlist items.

The benchmark owners still emit the same measured comparison output underneath this policy, but release decisions and public status wording must not treat every archived benchmark delta as an RC/GA blocker by default.

| Category | Current owner lanes | Release meaning |
| --- | --- | --- |
| Hard Stage 9 product-performance requirements | `parser/1000_declarations`, `parser/500_calls`; `Nursery allocation (64 bytes)`, `Small alloc (32 bytes)`, `Property lookup`, `Push/Pop throughput`; `Runtime core bootstrap`; `large(64KB)`, `mixed(8B-64KB)`, `frag(interleaved-32B)`; `express/run_small_prod_app_cycle`, `express/run_nested_router_error_cycle` | These workloads are the current RC/GA blockers. Their comparison `status` on the canonical owner lanes feeds the centralized threshold section above and may block candidate or launch approval. |
| Non-blocking optimization wishlist / watchpoint lanes | `parser/nested_50`, `parser/binary_chain_100`, `parser/comparisons_50`; memory context lanes `small(32B)`, `medium(1KB)`, `calloc(64B)`, `realloc(grow-32B->256B)`; `express/run_router_profile_matrix`; any future perf-lab-only lane not explicitly promoted into the blocking set above | These lanes still matter for tuning, triage, and future release promotion, but they do not block RC/GA by themselves on the current Stage 9 release line unless this section and the centralized threshold owner are updated together. |

When a current snapshot shows a non-blocking watchpoint regressed, archive it in `docs/completed/stage9-benchmark-evidence.md` and track the repair work, but do not restate it as a launch-blocking product requirement unless the same change explicitly promotes that lane into the hard-requirement set above.

When a current snapshot shows a blocking workload regressed, route the decision through `Stage 9 RC/GA Performance Regression Thresholds` above and the current archive snapshot; do not downgrade that blocker into a mere "wishlist" note in release docs, candidate reviews, or contributor guidance.

Contributor-facing performance updates must route back to this section plus `docs/completed/stage9-benchmark-evidence.md`: when editing `docs/CONTRIBUTING.md`, candidate evidence, release notes, or similar guidance, cite the canonical blocker-versus-wishlist owner instead of re-labeling a watchpoint as a release blocker or downgrading a blocker into a tuning-only note.

Run `make check-release-performance-requirements-boundary` after editing this section, the benchmark archive's blocker-vs-watchpoint wording, or release-facing performance status text so the hard-requirement versus wishlist split stays synchronized with the current Stage 9 owner lanes.

## Default Supported Deployment Path

Use the shipped `<release-identity>/bin/vj` or `<release-identity>/bin/vj.exe` path as the default deployment launch path for every supported unpacked-bundle deployment.

Treat this deployment lane as the same `install-vj-release`-owned `src/main.cpp` release graph in `build.zig`: deployment launch configs must point directly at that shipped bundle binary instead of drifting onto `$VJ_ARTIFACT_ROOT/bin/vj`, `zig build run`, `make release-validate`, repo-dev install helpers, package-manager shims, auxiliary tools, or benchmark lanes.

Keep the deployment contract focused on the shipped executable path itself: service units, container entrypoints, launch scripts, and deployment manifests may choose their own app/program argument, but the owned binary path must stay `<release-identity>/bin/vj[.exe]` until another public install mode is explicitly supported.

Use `make release-validate` only as the maintainer proof lane for rebuilding and smoke-checking the current native release artifact; it is not a deployed runtime entrypoint and must not replace the shipped bundle launch path in product docs.

If a deployment-facing document needs one concrete launch example, pin the service or container command to `<release-identity>/bin/vj[.exe] run <app-entry>.vj` first so the deployment lane stays tied to the same shipped bundle binary rather than a repo-local helper or build wrapper.

Run `make check-release-default-deployment` after editing this section, `build.zig` release-wrapper ownership, the shipped bundle `bin/vj[.exe]` path, or deployment-facing default launch claims so the deployment lane stays tied to the real shipped release graph.

## Canonical Default Execution-Path Exit-Criterion Proof

Use this block as the single release-governance owner for the Stage 9 exit criterion `canonical driver and release execution path are unambiguous`.

The canonical closure proof for the current execution-path child `the Stage 9 exit criterion names the aggregate owner for default script-run, dev-loop, benchmark, and deployment paths` is `make check-release-default-execution-paths`.

That aggregate lane must rerun `make check-release-default-script-run`, `make check-release-default-dev-loop`, `make check-release-default-benchmark`, and `make check-release-default-deployment` together so the final Stage 9 execution-path story keeps the default repo-checkout script-run lane, the rebuild-backed contributor dev loop, the canonical maintainer benchmark path, and the shipped bundle deployment path on one maintained proof lane instead of leaving this exit criterion implied by the earlier acceptance parent alone.

Treat `Default Product Script-Run Path`, `Default Contributor Dev Loop Path`, `Default Maintainer Benchmark Path`, and `Default Supported Deployment Path` as downstream child owners of this exit-criterion lane rather than substitute closure on their own.

This aggregate lane closes only the exact Stage 9 execution-path child on the current final queue; it does not replace the separate final-candidate CLI driver truth child, the GA-checklist operationalization lane, or the final tagging/review lane.

Run `make check-release-default-execution-paths` after editing `docs/project/RELEASE.md`, `docs/CONTRIBUTING.md`, `docs/stages/stage9-product-release-todo.md`, `build.zig`, `Makefile`, or contributor/product/deployment default execution-path wording so this final execution-path child stays executable instead of spreading across older acceptance-only owner lanes.

## Canonical Release Validation Entry Point

Use `make release-validate` as the canonical native-host Stage 9 release-validation entrypoint for the current maintainer machine.

This entrypoint is intentionally native-host only: it reruns the release-policy checks, rebuilds the current host's `release-*` artifact through `install-vj-release`, stages a temporary unpacked bundle with `bin/vj` or `bin/vj.exe` plus the sibling `stdlib/` tree from that rebuilt artifact, and then runs the three shipped smoke behaviors from a clean temporary home directory and clean temporary working directory against that staged unpack-and-run binary.

The prerequisites for this validation are exactly the shared `Release Host Prerequisites` section plus the host-family prerequisites for the active native target in `Release Verification Ownership`; do not substitute repo-helper install flows or repo-relative smoke paths when claiming fresh-machine unpacked-release proof.

On the current `Darwin arm64` validation host, `make release-validate` resolves to the native `release-macos-aarch64` lane, rebuilds one isolated raw artifact root below a temporary prefix, stages a temporary `<release-identity>/bin/vj` path plus `stdlib/`, and validates that staged bundle binary from a clean temporary home directory and clean temporary working directory.

The exact command order is:

1. `make check-release-target-sources` through `make check-release-smoke-basic-module-import`, plus `make check-release-install-binary-inventory`, `make check-release-unpack-and-run`, `make check-release-ga-naming-scope`, and `make check-release-validation-sequence`, to keep the documented native-host release contract executable before any new artifact claim is made.
2. `zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-aarch64 install-vj-release` to rebuild the native-host release artifact on the canonical `src/main.cpp` release line.
3. Resolve the unique isolated raw release artifact root below the temporary build prefix, then stage `<release-identity>/bin/vj` plus its sibling `stdlib/` tree.
4. Create a clean temporary home directory plus temporary `hello_world.vj` and `basic_module_import_smoke.vj` smoke sources in a clean temporary working directory outside the repo checkout.
5. Run `<release-identity>/bin/vj --version` with `HOME=<temp-home>` and a minimal PATH so the staged bundle proof does not inherit caller shell state or repo-dev helper discovery.
6. From that clean temporary working directory, run `<release-identity>/bin/vj run hello_world.vj` with `HOME=<temp-home>` and the same minimal PATH.
7. From that clean temporary working directory, run `<release-identity>/bin/vj run basic_module_import_smoke.vj` with `HOME=<temp-home>` and the same minimal PATH.

Treat `scripts/build/tooling/release_validate.sh` plus `make release-validate` as the canonical owner for this native-host release-validation sequence; if the sequence changes, update that script, this section, and the focused checker in the same change.

Run `make check-release-validation-sequence` after editing this section, `scripts/build/tooling/release_validate.sh`, the native-host release-validation order, or the `make release-validate` entrypoint so the maintainer-facing validation lane stays exact.

## Release Procedure

### Step 1: Create Release Branch

Use the canonical candidate-lane owner that matches the current promotion stage before running the example commands below, and keep the same owner lane through the final tag step:

- Beta candidate: create `release/<release-identity>` from `develop` as defined by `Canonical Beta Candidate Branch Procedure`.
- RC candidate: create `release/<release-identity>` from the current validated Beta candidate branch as defined by `Canonical RC Candidate Branch Procedure`.
- GA candidate: do not create a new branch; keep the current validated RC candidate branch as the final candidate source lane as defined by `Canonical GA Candidate Branch And Tag Procedure`.

```bash
# Beta candidate example
git checkout develop
git pull origin develop
git checkout -b release/<release-identity>
git push origin release/<release-identity>
```

### Step 2: Update Version

```bash
# Update the exact current release identity in the canonical owner files
# include/vj/version.hpp
# VERSION
# VERSION-NOTES.md
# CHANGELOG.md

# Commit the release-identity metadata update
git add -A
git commit -m "chore: prepare <release-identity> release metadata"
```

### Step 3: Update Changelog

```markdown
# CHANGELOG.md

## [<release-identity>] - YYYY-MM-DD

### Added
- New feature X
- Support for Y

### Changed
- Improved performance of Z

### Fixed
- Bug in parser (#123)
- Memory leak in VM (#456)

### Deprecated
- Old API function `foo()`

### Removed
- Legacy feature removed in this release line

### Security
- Fixed vulnerability CVE-XXXX-YYYY
```

Before moving on, re-lock the changelog-prep gate:

```bash
make check-release-changelog-notes-maturity
make check-release-changelog-unreleased
make check-release-prep-changelog-readiness
make check-release-prep-migration-notes-readiness
```

Before release artifacts, install/smoke validation, approval review, or tag creation continue, rerun the canonical pre-tag command sequence instead of reconstructing the order from multiple owner sections:

```bash
make check-release-pre-tag-commands
make check-release-version-consistency
make check-release-prep-changelog-readiness
make check-release-prep-migration-notes-readiness
make check-release-candidate-test-build-gates
zig build test
zig build test-w15-backend
zig build test -Dasan=true -Dubsan=true
make check-release-prep-compatibility-artifact-readiness
make release-validate
make check-release-tag-approval
```

### Step 4: Build Release Binaries

```bash
# Build for all platforms
zig build -Doptimize=ReleaseFast -Dtarget=x86_64-linux
zig build -Doptimize=ReleaseFast -Dtarget=aarch64-linux
zig build -Doptimize=ReleaseFast -Dtarget=x86_64-macos
zig build -Doptimize=ReleaseFast -Dtarget=aarch64-macos
zig build -Doptimize=ReleaseFast -Dtarget=x86_64-windows

# Or use release script
./scripts/build-release.sh <release-identity>
```

### Step 5: Test Release Build

Use the documented prerequisites and canonical fresh-machine proof lane instead of repo-relative smoke commands:

```bash
# Reconfirm the documented host prerequisites and validation-host classification
make check-release-host-prerequisites
make check-release-target-verification

# Re-run the exact candidate package-manager smoke lane on the same commit
make check-release-vjpm-candidate-smoke

# Re-run the current validation-host candidate release build matrix on the same commit
make check-release-candidate-build-matrix
zig build candidate-release-matrix

# Run the canonical native-host staged-bundle validation lane
make release-validate

# Re-lock the exact staged-bundle validation contract
make check-release-validation-sequence
```

### Step 6: Create Tag

Before RC or GA tagging continues, complete the explicit release-only stress checklist on the same candidate commit:

```bash
make check-release-stress-checklist
make check-release-flake-policy
zig build test-w15-backend-stress
zig build test-express-stress
make check-release-candidate-evidence-bundle
```

Before tagging, confirm the tag source matches the same candidate lane that owned Step 1:

- Beta/RC candidates may create prerelease tags only after their canonical candidate branch procedure is satisfied.
- GA promotion must create the final stable `<release-identity>` tag from the current validated RC candidate branch tip instead of from a new GA-only branch or detached commit.

Before a public GA tag is created, complete the explicit final GA evidence review step instead of treating `git tag` as the start of validation:

```bash
make check-release-final-ga-review-step
make check-release-tag-evidence-attachment
```

Before a public GA tag is created, rerun the aggregate final-step proof so tagging remains a terminal action on an already-validated candidate lane:

```bash
make check-release-ga-tag-final-step
```

```bash
# Create annotated tag
git tag -a <release-identity> -m "Release <release-identity>"

# Push tag
git push origin <release-identity>
```

### Step 7: Create GitHub Release

1. Go to GitHub Releases page
2. Click "Draft a new release"
3. Select tag `<release-identity>`
4. Title: `VJ Language <release-identity>`
5. Paste changelog content and attach `VERSION-NOTES.md` as the current release-notes body/source
6. Upload binaries
7. If `<release-identity>` is `-alpha.*`, `-beta.*`, or `-rc.*`, mark the GitHub release as a prerelease
8. Publish release

Or use GitHub CLI:

```bash
gh release create <release-identity> \
  --title "VJ Language <release-identity>" \
  --notes-file VERSION-NOTES.md \
  release/SHA256SUMS \
  release/vj-<release-identity>-linux-x86_64.tar.gz \
  release/vj-<release-identity>-linux-aarch64.tar.gz \
  release/vj-<release-identity>-macos-x86_64.tar.gz \
  release/vj-<release-identity>-macos-aarch64.tar.gz \
  release/vj-<release-identity>-windows-x86_64.zip
```

### Step 8: Merge Back to Main

```bash
# Merge release branch to main
git checkout main
git merge release/<release-identity>
git push origin main

# Merge to develop
git checkout develop
git merge main
git push origin develop

# Delete release branch
git branch -d release/<release-identity>
git push origin --delete release/<release-identity>
```

---

## Post-Release

### Announcements

- [ ] Update website with release news
- [ ] Post on social media
- [ ] Send newsletter (if applicable)
- [ ] Update package managers

### Cleanup

- [ ] Close milestone in issue tracker
- [ ] Archive release notes
- [ ] Update roadmap
- [ ] Create next milestone

### Monitoring

- [ ] Monitor for critical bug reports
- [ ] Watch for build/install issues
- [ ] Respond to community feedback

---

## Hotfix Process

For critical bugs or security issues in released versions:

### Step 1: Create Hotfix Branch

- [ ] Confirm `docs/project/RELEASE.md#canonical-post-ga-hotfix-allowance` is satisfied and record the triggering supported-surface defect, impact scope, and why the normal release train is too late
- [ ] A project maintainer approves opening the hotfix branch for the same `<next-patch-release-identity>`

```bash
git checkout <last-stable-release-identity>
git checkout -b hotfix/<next-patch-release-identity>
```

### Step 2: Fix and Test

- [ ] Run the focused regression commands for the defect, run `make release-validate` for the rebuilt `<next-patch-release-identity>` artifact, and archive the exact validation notes that will be attached to the hotfix release
- [ ] Update `CHANGELOG.md` and `VERSION-NOTES.md` for `<next-patch-release-identity>` with the supported-surface impact summary plus upgrade/rollback guidance

```bash
# Make fix
git commit -m "fix: critical bug description"

# Test thoroughly
zig build test
```

### Step 3: Release Hotfix

- [ ] A project maintainer approves the hotfix branch/tag before publication, the branch remains `hotfix/<next-patch-release-identity>`, and the public tag/release draft reuse that same `<next-patch-release-identity>`
- [ ] Publish the hotfix announcement/release draft with the same archived artifacts, checksums, validation notes, and user-facing impact guidance referenced above

```bash
# Update version to <next-patch-release-identity>
# Update changelog
git commit -m "chore: bump version to <next-patch-release-identity>"

# Tag and release
git tag -a <next-patch-release-identity> -m "Hotfix release <next-patch-release-identity>"
git push origin <next-patch-release-identity>
```

### Step 4: Merge Fix

```bash
# Merge to main
git checkout main
git merge hotfix/<next-patch-release-identity>
git push origin main

# Merge to develop
git checkout develop
git merge main
git push origin develop
```

---

## Automation

### GitHub Actions Workflow

```yaml
# .github/workflows/release.yml
name: Release

on:
  push:
    tags:
      - 'v*'

jobs:
  build:
    name: Build (${{ matrix.target }})
    runs-on: ${{ matrix.os }}
    strategy:
      matrix:
        include:
          - os: ubuntu-latest
            target: linux-x86_64
            zig_target: x86_64-linux-gnu
          - os: ubuntu-latest
            target: linux-aarch64
            zig_target: aarch64-linux-gnu
          - os: macos-latest
            target: macos-x86_64
            zig_target: x86_64-macos.10.15.0
          - os: macos-latest
            target: macos-aarch64
            zig_target: aarch64-macos.11.0.0
          - os: windows-latest
            target: windows-x86_64
            zig_target: x86_64-windows-gnu
    
    steps:
      - uses: actions/checkout@v4
      
      - name: Setup Zig
        uses: goto-bus-stop/setup-zig@v2
        with:
          version: '0.16.0'
      
      - name: Build Release
        run: zig build -Doptimize=ReleaseFast -Drelease_subpath=${{ matrix.target }} -Dtarget=${{ matrix.zig_target }} install-vj-release
      
      - name: Package
        run: |
          release_id="vj-${{ github.ref_name }}-${{ matrix.target }}"
          mkdir -p "release/${release_id}/bin" "release/${release_id}/docs"
          cp zig-out/${{ matrix.target }}/bin/* "release/${release_id}/bin/"
          rsync -a --exclude=plan/evidence/ docs/ "release/${release_id}/docs/"
          cp CHANGELOG.md "release/${release_id}/CHANGELOG.md"
          cp VERSION "release/${release_id}/VERSION"
          cp VERSION-NOTES.md "release/${release_id}/VERSION-NOTES.md"
          if [ "${{ matrix.target }}" = "windows-x86_64" ]; then
            cd release && zip -r "${release_id}.zip" "${release_id}"
          else
            tar -czvf "release/${release_id}.tar.gz" -C release "${release_id}"
          fi
      
      - name: Upload Artifact
        uses: actions/upload-artifact@v4
        with:
          name: vj-${{ github.ref_name }}-${{ matrix.target }}
          path: release/vj-${{ github.ref_name }}-${{ matrix.target }}*

  release:
    name: Create Release
    needs: build
    runs-on: ubuntu-latest
    
    steps:
      - uses: actions/checkout@v4
      
      - name: Download Artifacts
        uses: actions/download-artifact@v4
      
      - name: Create Release
        uses: softprops/action-gh-release@v1
        with:
          files: |
            vj-${{ github.ref_name }}-linux-x86_64/release/vj-${{ github.ref_name }}-linux-x86_64.tar.gz
            vj-${{ github.ref_name }}-linux-aarch64/release/vj-${{ github.ref_name }}-linux-aarch64.tar.gz
            vj-${{ github.ref_name }}-macos-x86_64/release/vj-${{ github.ref_name }}-macos-x86_64.tar.gz
            vj-${{ github.ref_name }}-macos-aarch64/release/vj-${{ github.ref_name }}-macos-aarch64.tar.gz
            vj-${{ github.ref_name }}-windows-x86_64/release/vj-${{ github.ref_name }}-windows-x86_64.zip
          generate_release_notes: true
```

### Release Script

```bash
#!/bin/bash
# scripts/release.sh

VERSION=$1

if [ -z "$VERSION" ]; then
    echo "Usage: ./scripts/release.sh <release-identity>"
    exit 1
fi

echo "Releasing $VERSION..."

# Validate version format
if [[ ! "$VERSION" =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-[a-z]+\.[0-9]+)?$ ]]; then
    echo "Invalid version format. Use: v0.2.0 or v0.2.0-beta.1"
    exit 1
fi

# Ensure clean working directory
if [ -n "$(git status --porcelain)" ]; then
    echo "Working directory not clean. Commit or stash changes."
    exit 1
fi

# Run tests
echo "Running tests..."
zig build test || exit 1

# Create tag
echo "Creating tag $VERSION..."
git tag -a "$VERSION" -m "Release $VERSION"
git push origin "$VERSION"

echo "Release $VERSION tagged. GitHub Actions will handle the rest."
```

---

## Checksums

Each release includes SHA256 checksums:

The canonical published checksum manifest filename is `SHA256SUMS`.
Publish exactly one `SHA256SUMS` file beside the staged or uploaded `vj-<version>-<target>.<ext>` release assets for that release version; do not rename it per target, per platform, or per archive extension.
`SHA256SUMS` covers only the published target-specific archives that belong to that release publication set: `vj-<version>-<target>.tar.gz` for non-Windows targets and `vj-<version>-<target>.zip` for Windows.
Do not add unpacked `<release-identity>/` bundle contents, standalone `CHANGELOG.md` / `VERSION` / `VERSION-NOTES.md` files, unpublished staging helpers, or auxiliary-tool binaries to the published `SHA256SUMS` contract for this item.
Run `make check-release-checksum-manifest` after editing this section, release-upload checksum examples, or published-asset-scope assumptions so the `SHA256SUMS` owner contract stays locked to the real shipped archive set.
Before upload, run the checksum generation and verification commands only against the canonical staged release asset set in `release/`: the four non-Windows `vj-<version>-<target>.tar.gz` archives plus the one Windows `vj-<version>-<target>.zip` archive that will be published for that release.
For this Stage 9 checksum contract, verification covers only those published archives named in `SHA256SUMS`.
Do not treat unpacked `<release-identity>/` bundle payload verification as part of `shasum -a 256 -c SHA256SUMS`; if maintainers inspect extracted bundle contents locally, that is a separate spot check outside the published checksum-manifest contract for this item.

```bash
# Generate checksums for the canonical staged upload set
RELEASE_VERSION=<release-identity>
cd release
shasum -a 256 \
  "vj-${RELEASE_VERSION}-linux-x86_64.tar.gz" \
  "vj-${RELEASE_VERSION}-linux-aarch64.tar.gz" \
  "vj-${RELEASE_VERSION}-macos-x86_64.tar.gz" \
  "vj-${RELEASE_VERSION}-macos-aarch64.tar.gz" \
  "vj-${RELEASE_VERSION}-windows-x86_64.zip" > SHA256SUMS

# Verify the same staged upload set before publish
shasum -a 256 -c SHA256SUMS
```

Contents of `SHA256SUMS`:
```
abc123... vj-v1.0.0-beta.1-linux-x86_64.tar.gz
def456... vj-v1.0.0-beta.1-linux-aarch64.tar.gz
ghi789... vj-v1.0.0-beta.1-macos-x86_64.tar.gz
jkl012... vj-v1.0.0-beta.1-macos-aarch64.tar.gz
mno345... vj-v1.0.0-beta.1-windows-x86_64.zip
```

## Reproducibility Expectations

For the first GA release line, VJ promises functionally equivalent rebuilds, not byte-identical published archives.

A rebuild satisfies this Stage 9 contract when it reproduces the same `release-*` target identity, shipped `vj[.exe]` path, bundle-root layout, checksum-manifest scope, and documented shipped smoke behavior, even if the final archive bytes differ.

Do not claim byte-identical release artifacts yet: the current release packaging examples still use ordinary `zip -r` and `tar -czvf` archive creation, and the release lane still allows host-specific SDK/toolchain inputs for cross-built artifacts, so archive bytes are not pinned tightly enough to be stable across rebuilds.

For the current functional-rebuild promise, the following inputs are allowed to vary across rebuilds without breaking the Stage 9 contract:

- timestamps: archive member mtimes, extraction mtimes, and release-publication timestamps may differ
- host toolchain: the host-side Zig / linker / C++ toolchain instance used to produce the same documented `release-*` target may differ
- SDK inputs: the host SDK or target-family SDK/toolchain revision used by the documented release wrapper may differ
- archive metadata: file ordering, compression headers, uid/gid ownership fields, mode normalization, and zip/tar extra metadata may differ
- path embedding: absolute checkout paths, temporary staging paths, and other host-local path text that may appear in debug/build metadata may differ

Those variations are acceptable only while the rebuilt artifact still preserves the documented release-line behavior above; they are not evidence that the archive bytes themselves are stable or interchangeable for a future byte-identical guarantee.

For reproducibility claims, the minimum evidence depends on whether the artifact is native-verified or still cross-built on the current maintainer host:

- native-verified artifact: the matching native host reruns the documented `release-*` wrapper, confirms the rebuilt artifact still matches the documented `release-*` identity, shipped `vj[.exe]` path, bundle-root layout, and checksum-manifest scope, then records the shipped smoke proof (`--version`, hello-world compile/run, and basic module import) plus runtime proof for that rebuilt artifact on the same host
- cross-built artifact: a non-matching host may claim only packaging-level reproducibility after rerunning the documented `release-*` wrapper, confirming the rebuilt archive still matches the documented `release-*` identity, shipped path, bundle-root layout, and checksum-manifest scope, and recording that the artifact remains cross-built rather than native-verified in the current host classification tables
- cross-built packaging evidence alone is not enough to claim native runtime reproducibility, shipped smoke proof on that host, or `first-class` release evidence for that target; those stronger claims remain blocked until a matching native host records the rebuilt smoke and runtime proof

Run `make check-release-reproducibility` after editing this section, GA artifact-equivalence claims, or packaging-determinism assumptions so the release reproducibility promise stays locked to one contract.

---

## Rollback

If a release has critical issues:

1. **Yank the release** (mark as broken, don't delete)
2. **Notify users** through all channels
3. **Create hotfix** or roll back to previous version
4. **Post-mortem** to prevent future issues

```bash
# Mark release as pre-release (yanked)
gh release edit <release-identity> --prerelease

# Add warning to release notes
gh release edit <release-identity> --notes "YANKED: Critical bug. Use <fallback-release-identity> instead."
```

---

## Package Manager Updates

At Stage 9 there are no supported public package-manager update steps, because package-manager-based installation is out of scope for the current release contract.

Do not treat Homebrew, apt/dnf/yum, pacman, winget, Chocolatey, Scoop, or similar manager metadata as required release-publication work until those managers are explicitly added to the supported install contract.

If a future release adds official package-manager distribution, record the exact owner repository, artifact mapping, update command sequence, verification commands, and rollback/uninstall expectations in the same change that changes `Package-Manager Install Mode Decision`.

---

*Last updated: January 2026*

## First-release audit evidence (2026-07-21)

The first-release audit was rerun against the current North Star order. The
following local gates passed:

- `zig build test-vj-language-contract`
- `zig build test-express-stress`
- the real single-instance `vjblog/tests/integration/singleInstanceHost.vj`
  integration entrypoint
- `npm --prefix website run build`
- `npm --prefix website run lint`
- `npm --prefix vscode-vj run compile:all`
- `npm --prefix vscode-vj run test`
- `make check-vjblog-release-artifacts`
- release package channel and macOS ad-hoc signing contract checks

The explicit candidate package flow also completed for exactly these targets:
`linux-x86_64`, `linux-aarch64`, and `macos-aarch64`. It produced the three
archives, `dist/v1.0.0-beta.1/candidate/SHA256SUMS`, and one SPDX SBOM per
archive. All three checksum entries verified successfully.

This is not a GA declaration. The public identity remains `v1.0.0-beta.1`.
`macos-x86_64` native acceptance, the four-target production package, the
manual workflow evidence, and Marketplace publication remain open. The local
candidate release must not include a macOS x86_64 archive or claim four-target
production readiness.

The release stress audit also passed on 2026-07-21: `zig build
test-release-stress-suite` completed `2350/2350` repeated executions with
`60 total, 61 passed, 0 failed`. A real `npm run publish` attempt for the
tested `vscode-vj` `0.2.27` package reached `vsce publish` but was rejected with
Azure DevOps `TF400813` because the configured Marketplace PAT is not
authorized for the publisher resource. The Marketplace listing therefore
remains an open publication gate and must not be described as synchronized.
The online page was separately re-audited and still serves older README
content, including retired grammar examples; the corrected local README is
now package-gated, but it cannot repair the online listing until a
publisher-authorized publication succeeds.

The native release workflow was also moved to
`.github/workflows/native-llvm-release-manual.yml` and the old GitHub workflow
registration was manually disabled. Manual candidate dispatch `29795746024`
reached `prepare-release-matrix` after the invalid job-level `matrix.target`
expression was removed, then failed before runner allocation because of the
account payment/spending-limit restriction. The workflow source and release
matrix contract are therefore valid; the remaining CI evidence is external.

The website has the same distinction: local `npm --prefix website run build`
and lint are green, and the repository now contains the manual
`.github/workflows/website-deploy-manual.yml` contract. GitHub Pages activation
was attempted through the authenticated repository API but returned HTTP 422
because the private repository's current plan does not support Pages. There is
still no deployment record, deployed URL, or declared official domain. The
first GA release must choose an eligible hosting plan/provider, record its
hosting owner and deployed URL, then verify the deployed build from the same
release commit before the website can be considered published.
