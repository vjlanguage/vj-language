# Native LLVM Release

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

The `Native LLVM Release` workflow is manual-only and has two explicit scopes.

The current candidate scope builds:

- `macos-aarch64`
- `linux-x86_64`
- `linux-aarch64`

Production additionally requires `macos-x86_64` from a native Intel validation
route. Windows is outside both published release scopes. The workflow builds
target-matched vendor archives, produces the native LLVM executable for each
selected target, and packages candidate artifacts into `dist/<VERSION>/candidate`.

For the current local release, do not run the deferred production path:
`NATIVE-PLATFORM-002`, `RLS-001`, and `RLS-007` are scheduled for August 2026.

## Release boundary

This workflow creates the candidate package; it does not by itself certify a
portable public release. Promotion requires the dependency-closure, relocation,
clean-host execution, checksum/SBOM, and signing gates in
[`docs/plan/vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md).
Source-checkout instructions that mention `zig`, `LLVM_CONFIG`, Homebrew, or
APT are developer-build guidance and must never be presented as requirements
for a downloaded formal archive.

## Trigger policy

The workflow is deliberately manual-only. Pushing commits, tags, or pull
requests does not start a release build. The only GitHub Actions trigger is
`workflow_dispatch`.

GitHub only exposes the **Run workflow** control after the workflow definition
is present on the repository default branch. Merge the workflow change first;
then select the branch or tag whose source should be released.

## Trigger from GitHub

1. Open the repository's **Actions** tab.
2. Select **Native LLVM Release**.
3. Select **Run workflow**.
4. Choose the release branch or tag.
5. Set `release_channel` to `candidate` for the current three-target package,
   or `production` only when native Intel evidence and signing requirements are
   available.
6. Select **Run workflow** to start the selected target builds and final package job.
7. After all jobs pass, download the `vj-release-candidate-<VERSION>` or
   `vj-release-<VERSION>` artifact from the
   workflow summary.

## Trigger from the command line

After the workflow is on the default branch and `gh auth status` confirms the
correct GitHub account:

```bash
gh workflow run native-llvm-release-manual.yml --ref main
```

Replace `main` with the intended release branch or tag. Watch the most recent
run with:

```bash
gh run watch
```

## Local host build

Build only the target that matches the current host and installed SDK/toolchain:

```bash
VJ_NATIVE_PIPELINE_JOBS=8 bash scripts/build/release/build_vendor_archives.sh macos-aarch64
zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-aarch64 install-vj-release
```

Replace `macos-aarch64` with the matching target name from the list above. The
release binary and standard library are written below `zig-out/<target>/`.
That directory is a build output, not a user-facing portable package: it has
not yet passed dependency-closure or clean-host verification.

The GitHub workflow is the supported way to produce release artifacts because
each job runs on a matching operating system and CPU architecture.

## Download the release package

The `ci-native-<target>` artifacts are intermediate CI inputs for the package
job, not user-facing downloads. After all selected build jobs pass, download
only the final `vj-release-candidate-<VERSION>` or `vj-release-<VERSION>`
artifact. It remains a release candidate until the portable-release gates
succeed. A promoted formal archive contains `bin/vj`, `bin/vjc`,
`bin/vjbuild`, `bin/vjfmt`, `bin/vjdoc`, only public standard-library assets,
the dependency-closed LLVM runtime, documentation, and release metadata.
