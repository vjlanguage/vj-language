# Native LLVM Release Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

The manual `Native LLVM Release` workflow packages three targets for GitHub Releases:

- `macos-aarch64`
- `linux-x86_64`
- `linux-aarch64`

The workflow does not run on push, pull request, merge, or tag creation.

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

Production mode requires all three target jobs and archive extraction gates.
GitHub Release distributes the macOS ARM64 archive with ad-hoc signatures.

1. Open **Actions** and select **Native LLVM Release**.
2. Choose **Run workflow**.
3. Set `release_channel` to `production`.
4. Select the verified release tag and set `expected_source_commit` to the
   full commit SHA recorded in the frozen release handoff.
5. Start the workflow and wait for all three native jobs and the package job.

Production dispatch verifies that the tag matches the source `VERSION` and
that its event commit matches `expected_source_commit` before allocating the build matrix. The packaged
`SOURCE-COMMIT` record identifies the source used for every transported target.

Only a successful production run uploads `vj-release-<VERSION>`. Its
`SHA256SUMS` file covers the three formal archives.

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
- `vj run` and a checked-program `vj build` plus execution through `vj run` with `PATH=/nonexistent`
- Linux target architecture and `GLIBC_2.35` maximum symbol requirement
- macOS ad-hoc code-signature validity

### Stable `vj` CLI contract

- `bin/vj` is the sole stable primary CLI and owns the unified checked-program runtime.
- Every extracted archive must preserve successful `vj --version`, `vj --help`, `vj run <program.vj>`, and `vj build <program.vj> -o <output>` behavior. The build output is a checked `VJCP` program package and is executed with `vj run <output>`; an unknown command must still fail.
- The first line of `vj --version` must identify the release declared by the archive's `VERSION` file.
- Run `make check-release-vj-cli-contract` after editing `src/main.cpp`, the `vj` release wiring in `build.zig`, or portable CLI contract wording.
- The GA archive gate covers the shipped `vj` command, ordinary source execution, and checked `VJCP` build/run. Workflow-control and optional network-plugin selectors are not part of this package contract; they must not be represented as shipped archive capabilities until they have a current unified-runtime implementation and dedicated evidence.

The final package job only combines these already verified target stages. It
does not rebuild, restage, or execute a macOS artifact on Linux.

## Local package assembly

GitHub Actions is the preferred remote release-validation route, but it is not
the only way to assemble the final archive. A release maintainer may assemble
the current candidate package locally after its three target-native stage
directories have each passed the required gates on their respective native
validation hosts.

Each stage must pass the correctness checks for its own architecture.
Linux x86_64 validation is limited to basic correctness in Docker.
Performance qualification uses native ARM64.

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

`VJ_RELEASE_CHANNEL=candidate` writes the three archives and their
`SHA256SUMS` to `$VJ_RELEASE_OUTPUT_DIR/candidate`. The production channel
uses the same target set and requires the documented macOS signing and
notarization evidence.

## Checked-program build boundary

The portable bundle supports `vj run` and `vj build` without Xcode, Homebrew,
global Zig, or global LLVM. `vj build <entry.vj> -o <output>` emits a portable
checked `VJCP` package. It is loaded and executed with `vj run <output>`, so
the release path has one runtime and one value/scheduler contract on every
target. Zig remains a build-time dependency of VJ itself and is never included
in a formal release archive.

Linux target stages still carry their documented ABI evidence, including the
`GLIBC_2.35` baseline, while macOS stages carry their platform dependency and
signature evidence. Those target checks qualify the shipped `vj` executable;
they do not introduce a second native-program runtime.

## Publication rule

Do not publish a candidate artifact, a raw `zig-out/` directory, an internal
`ci-native-*` transport archive, or an archive from a partially failed run.

Before publishing `vj-release-<VERSION>`, retain the manual workflow URL, the
four target-job results, package-job result, formal artifact list,
`SHA256SUMS`, and notarization output as the release evidence. The release is
not portable until those real target results exist.
