# Version Notes: v1.0.0-rc.1

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](docs/design/vj-current-state-2026-10-02.md) for current entry points.

- Release tag: `v1.0.0-rc.1`
- Release identity stem: `vj-v1.0.0-rc.1-<target>`
- Supported public bundle path: `<release-identity>/bin/vj[.exe]`
- Current family: first `1.0.0` release-candidate line
- Release maturity: release candidate for `1.0.0` GA - not public GA. GA
  requires every applicable gate in
  [the GA readiness inventory](docs/plan/vj-ga-release-readiness-inventory-2026-11-03.md)
  to pass for the same frozen candidate.
- The bundle sections below are retained from `v1.0.0-beta.1` and have not been
  requalified for this candidate.
- Canonical release-notes owner: `docs/project/RELEASE.md#release-identity-consistency` for release status, supported platforms, artifact layout, and prerelease/GA wording.

## Current candidate support

This candidate publishes download/extract/run bundles for `linux-x86_64`,
`linux-aarch64`, and `macos-aarch64`. Each bundle carries only the `vj`
product entrypoint under `bin/`; `vjc`, `vjbuild`, `vjfmt`, `vjdoc`, and
`vjpm` remain source/developer tools outside the public bundle.

## Native build delivery model

`vj run` loads the shared VJ core only. Native generation is loaded on demand
through the bundled target-matched LLVM backend and LLVM/LLD payload, so the
downloaded bundle does not require Zig, Homebrew, APT, a global LLVM install, or
a repository checkout. On macOS, `vj build` additionally requires an Apple
macOS SDK because Apple link stubs are platform SDK inputs rather than runtime
libraries.

## Known exclusions and promotion boundary

Windows is outside the published release matrix. `macos-x86_64` remains a
manual-workflow target but is deferred until native Intel macOS acceptance is
available; it is neither validated nor included in this candidate's checksums.
This candidate is not a public production release. Production promotion still
requires four-target acceptance, Developer ID signing/notarization where
applicable, and the production release checksums.
