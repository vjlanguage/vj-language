# Native LLVM Release Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

The `Native LLVM Release` workflow is manual only. It supports a four-target
production manifest, but the current local candidate release contains only:

- `linux-x86_64`
- `linux-aarch64`
- `macos-x86_64`
- `macos-aarch64`

The workflow does not run on push, pull request, merge, or tag creation.

## Current candidate target scope

The current candidate acceptance set is `linux-x86_64`, `linux-aarch64`, and
`macos-aarch64`. `macos-x86_64` remains available in the manual workflow but is
temporarily deferred until native Intel validation is available. It is not
included in a current candidate package or checksum manifest. This deferral
does not treat the target as validated or remove the future Intel acceptance
requirement.

`NATIVE-PLATFORM-002`, `RLS-001`, and `RLS-007` are all deferred until August
2026. They are not prerequisites for the current local three-target release and
must not be represented by placeholder archives, empty checksum entries, or
weakened validation.

## Candidate release

Use this path to validate a proposed release without claiming that it is a
public production artifact.

1. Open the repository's **Actions** tab.
2. Select **Native LLVM Release**.
3. Choose **Run workflow**.
4. Set `release_channel` to `candidate`.
5. Select the branch or tag to build, then start the workflow.

The workflow uses ad-hoc macOS signatures for candidate validation and uploads
one artifact named `vj-release-candidate-<VERSION>`. It is not eligible for
public publication.

## Production release

Production mode requires all four target jobs, archive extraction gates,
Developer ID signing, and macOS notarization to succeed.

Before triggering it, configure these repository Actions secrets:

| Secret | Purpose |
| --- | --- |
| `VJ_MACOS_CODESIGN_IDENTITY` | Exact `Developer ID Application:` identity used by `codesign`. |
| `VJ_MACOS_CODESIGN_CERTIFICATE_BASE64` | Base64-encoded Developer ID P12 certificate. |
| `VJ_MACOS_CODESIGN_CERTIFICATE_PASSWORD` | Password for that P12 certificate and temporary CI keychain. |
| `VJ_MACOS_NOTARY_KEY_BASE64` | Base64-encoded App Store Connect API private key (`.p8`). |
| `VJ_MACOS_NOTARY_KEY_ID` | App Store Connect API key ID. |
| `VJ_MACOS_NOTARY_ISSUER` | App Store Connect issuer UUID. |

Then:

1. Open **Actions** and select **Native LLVM Release**.
2. Choose **Run workflow**.
3. Set `release_channel` to `production`.
4. Select the exact release commit or annotated tag.
5. Start the workflow and wait for all four native jobs and the package job.

Production mode rejects ad-hoc signing, imports the supplied Developer ID
certificate only into the ephemeral macOS runner keychain, verifies the
Developer ID authority on every staged macOS executable and dylib, and submits
each macOS target bundle to `xcrun notarytool --wait`.

Only a successful production run uploads `vj-release-<VERSION>`. Its
`SHA256SUMS` file covers the four formal archives.

## Public standard-library boundary

Formal release staging copies the file-level public module allowlist from
`scripts/build/release/stage_manifest.sh`; it never copies the entire repository
`stdlib/` tree. Repository-only test helpers such as `std/fnTestLib.vj` are
excluded from every release archive, and the stage content contract rejects
any undeclared module file. Express's `testing.vj` remains because it is an
intentional public Express testing API.

## Required release gates

Each target creates a formal stage, packages it as an internal transport
archive, extracts that archive into a fresh directory, and then verifies:

- dependency closure and relative loader paths
- no build-machine dependency path
- stable CLI version and command smoke tests
- `vj run` and a native `vj build` plus execution with `PATH=/nonexistent`
- Linux target architecture and `GLIBC_2.35` maximum symbol requirement
- macOS code-signature validity; Developer ID authority in production mode

### Stable `vj` CLI contract

- `bin/vj` remains the stable primary CLI after the shared-core split; `libvj_core` changes implementation ownership, not the user command surface.
- Every extracted archive must preserve successful `vj --version`, `vj --help`, `vj run <program.vj>`, and `vj build <program.vj> -o <output>` behavior; an unknown command must still fail.
- Run `make check-release-vj-cli-contract` after editing `src/main.cpp`, the `vj` release wiring in `build.zig`, or portable CLI contract wording.
- The durable local workflow control-plane entrypoint is
  `vj workflow <state.sqlite> <now-unix-ms> <command>`; see
  Durable Workflow Standalone (unavailable retained target: `workflow-standalone.md`). It uses the bundled
  Orchestrator and SQLite/WAL state store without adding a separate public
  release executable.

The final package job only combines these already verified target stages. It
does not rebuild, restage, or execute a macOS artifact on Linux.

## Local package assembly

GitHub Actions is the preferred remote release-validation route, but it is not
the only way to assemble the final archive. A release maintainer may assemble
the current candidate package locally after its three target-native stage
directories have each passed the required gates on their respective native
validation hosts.

This is a packaging operation, not a cross-build or a substitute for native
validation. In particular, a macOS x86_64 stage must have been verified either
on a physical Intel Mac or by the manual `macos-15-intel` workflow job before
it is accepted here. Docker, Rosetta, and an ARM64 Mac cannot provide that
evidence.

On the packaging host, place the three already verified current-target stage
directories under one directory using their formal names:

```text
<stage-root>/vj-<VERSION>-linux-x86_64
<stage-root>/vj-<VERSION>-linux-aarch64
<stage-root>/vj-<VERSION>-macos-aarch64
```

Then assemble the formal archives without rebuilding or restaging:

```bash
VJ_RELEASE_SKIP_BUILD=1 \
VJ_RELEASE_USE_STAGED=1 \
VJ_RELEASE_CHANNEL=candidate \
VJ_RELEASE_STAGE_DIR=/absolute/path/to/stage-root \
VJ_RELEASE_OUTPUT_DIR=/absolute/path/to/dist/$(cat VERSION) \
bash scripts/build/release/package_artifacts.sh
```

`VJ_RELEASE_CHANNEL=candidate` selects exactly the three current candidate
targets and writes exactly those archives plus their matching `SHA256SUMS` to
`$VJ_RELEASE_OUTPUT_DIR/candidate`, keeping them physically separate from a
four-target production archive set. `VJ_RELEASE_CHANNEL=production` is the
default and requires all four targets,
including `macos-x86_64`. Retain the native-host validation evidence with all
candidate artifacts. The local assembly route does not satisfy signing or
notarization by itself; production publication still requires the documented
signing evidence.

## macOS native-build boundary

The portable bundle supports `vj run` without Xcode, Homebrew, global Zig, or
global LLVM. `vj build` uses the target-matched bundled LLD and on macOS
additionally needs an Apple macOS SDK because
Apple system-library link stubs such as `libz.tbd` are SDK inputs rather than
runtime files. VJ resolves this boundary in the following order:

1. `VJ_MACOS_SDK_ROOT`, when it names an installed SDK.
2. The standard Command Line Tools SDK location.
3. The standard Xcode SDK location and `/usr/bin/xcrun` discovery.

VJ never searches `PATH` for an SDK. If none is available, `vj build` fails
before linking with an instruction to run `xcode-select --install`. Do not copy
or redistribute Apple SDK content inside a VJ release archive. A future remote
native-build service is the path for users who need native compilation with no
local Apple SDK. When an SDK is found, VJ passes it as the native compile
sysroot and adds its `usr/lib` stub-library directory explicitly for LLD's
system-library resolution. Zig is used only to build VJ itself and is never
included in a formal VJ release archive.

## Linux native-build boundary

The Linux bundle includes its target-matched LLD and a private link sysroot:
CRT startup/end objects, static C++ and compiler runtimes, and the baseline
`c`, `m`, `dl`, and `z` link inputs. `vj build` resolves those inputs only from
the extracted bundle. `linux-x86_64` and `linux-aarch64` both target the
`GLIBC_2.35` ABI baseline, verified against native Ubuntu 22.04 clean-runtime
containers. A supported runtime at that baseline is still required to execute
the generated program, but no compiler, linker, headers, or development
packages are required to build it.

## Publication rule

Do not publish a candidate artifact, a raw `zig-out/` directory, an internal
`ci-native-*` transport archive, or an archive from a partially failed run.

Before publishing `vj-release-<VERSION>`, retain the manual workflow URL, the
four target-job results, package-job result, formal artifact list,
`SHA256SUMS`, and notarization output as the release evidence. The release is
not portable until those real target results exist.
