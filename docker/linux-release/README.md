# Linux Native Release Container

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory is the reproducible local counterpart of the Linux jobs in
`.github/workflows/native-llvm-release-manual.yml`.

It provides Ubuntu 22.04, Zig 0.16, LLVM/LLD 18, `patchelf`, and the Linux
native-runtime build dependencies. Zig is available only to build VJ itself.
The formal bundle must contain bundled LLD/link inputs, never a Zig executable.
The published `linux-x86_64` and `linux-aarch64` bundles target `GLIBC_2.35`;
Ubuntu 22.04 is the native clean-baseline runtime proof for both architectures.

## Start the native host container

```bash
VJ_HOST_UID="$(id -u)" VJ_HOST_GID="$(id -g)" \
docker compose -f docker/linux-release/compose.yml up --build -d
```

Apple Silicon Docker Desktop defaults to `linux/arm64`. To build and verify the
Linux x86_64 lane on an x86_64 Docker host, set `VJ_LINUX_PLATFORM=linux/amd64`.
Do not use emulation as native release evidence.

## Run the Linux ARM64 release lane

```bash
docker compose -f docker/linux-release/compose.yml exec release bash -lc '
  VJ_NATIVE_PIPELINE_JOBS=8 bash scripts/build/release/build_vendor_archives.sh linux-aarch64 &&
  zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-aarch64 install-vj-release &&
  VJ_LLVM_BINDIR="$("$LLVM_CONFIG" --bindir)" bash scripts/build/release/stage_linker.sh linux-aarch64
'
```

The compose service mounts the checkout at `/workspace`. Container caches live
under `.docker-cache/`, which is ignored by Git. Run the stage closure and
clean-PATH smoke commands only after the release-linker contract is complete:

```bash
docker compose -f docker/linux-release/compose.yml exec release bash -lc '
  VJ_RELEASE_STAGE_DIR=/tmp/vj-release-stage bash scripts/build/release/stage_artifacts.sh linux-aarch64 &&
  bash scripts/checks/release/check_release_stage_dependency_closure.sh /tmp/vj-release-stage/vj-v1.0.0-beta.1-linux-aarch64 &&
  bash scripts/checks/release/check_release_linux_glibc_baseline.sh /tmp/vj-release-stage/vj-v1.0.0-beta.1-linux-aarch64 linux-aarch64 &&
bash scripts/checks/release/check_release_stage_tool_smoke.sh /tmp/vj-release-stage/vj-v1.0.0-beta.1-linux-aarch64
'
```

## Run a clean-runtime archive proof

This service is intentionally separate from the build image. It mounts only
`dist/` and the archive verifier, not the repository checkout, and does not
install Zig, LLVM, Clang, or LLD. It extracts the formal archive and proves
`vj run` plus native `vj build` with `PATH=/nonexistent`.

```bash
VJ_LINUX_PLATFORM=linux/arm64 \
docker compose -f docker/linux-release/compose.yml up -d runtime
docker compose -f docker/linux-release/compose.yml exec runtime \
  bash /verify/runtime-clean-host.sh "$(cat VERSION)" linux-aarch64
docker compose -f docker/linux-release/compose.yml down
```

For Linux x86_64, replace `linux/arm64` and `linux-aarch64` with
`linux/amd64` and `linux-x86_64` respectively.

## Stop the environment

```bash
docker compose -f docker/linux-release/compose.yml down
```
