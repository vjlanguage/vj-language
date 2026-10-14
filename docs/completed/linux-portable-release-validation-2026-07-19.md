# Linux Portable Release Validation - 2026-07-19

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

Validated the `linux-aarch64` formal VJ release bundle using the repository-owned
Docker Compose environment at `docker/linux-release/compose.yml`.

The release contract is:

- Zig builds VJ during development and release construction only.
- The shipped release contains bundled LLVM/LLD link inputs, not a Zig toolchain.
- `vj build` works from an extracted release with no Zig executable available on
  `PATH`.

## Verified Result

The following sequence completed successfully inside the Compose `release`
service on Ubuntu 22.04 ARM64:

```bash
VJ_NATIVE_PIPELINE_JOBS=8 zig build -Doptimize=ReleaseFast \
  -Drelease_subpath=linux-aarch64 install-vj-release
VJ_LLVM_BINDIR="$(llvm-config-18 --bindir)" \
  bash scripts/build/release/stage_linker.sh linux-aarch64
VJ_RELEASE_STAGE_DIR=/tmp/vj-linux-aarch64-release-stage \
  bash scripts/build/release/stage_artifacts.sh linux-aarch64
VJ_RELEASE_STAGE_DIR=/tmp/vj-linux-aarch64-release-stage \
  bash scripts/checks/release/check_release_stage_dependency_closure.sh linux-aarch64
bash scripts/checks/release/check_release_stage_tool_smoke.sh \
  /tmp/vj-linux-aarch64-release-stage/vj-v0.2.0-beta.3-linux-aarch64
```

The stable-tool smoke test passed. It invokes the packaged `vj`, `vjc`,
`vjbuild`, `vjfmt`, and `vjdoc` with `PATH=/nonexistent`, then uses packaged
`vj build` to create and execute a native application. The bundle therefore
does not rely on a developer-installed Zig toolchain at runtime.

## Link Inputs Confirmed

The Linux bundle stages target-native LLD, Zig-compatible static C++ runtime
archives, GCC/CRT support archives, VJ-owned third-party archives, and the
baseline system ABI link inputs. The dependency-closure check passed before the
tool smoke test.

## macOS ARM64 Follow-up

The same current-source release sequence also passed on macOS ARM64 on
2026-07-19. It rebuilt the `macos-aarch64` release tools, staged bundled
`ld64.lld`, completed the release dependency-closure check, and passed the
clean-PATH stable-tool smoke including packaged `vj build` and execution of the
produced native application.

The local Linux Compose definition renders both `build.platforms` and the
service `platform` from `VJ_LINUX_PLATFORM`. This prevents an ARM64 host image
from being reused when explicitly creating an `linux/amd64` release container.
At the time of the platform-contract change, Linux x86_64 remained pending
until its first emulated image initialization could complete. Its completed
result is recorded below.

## Linux x86_64 Follow-up

The local Compose image was rebuilt with both `build.platforms` and service
`platform` set to `linux/amd64`; the resulting image reported `amd64` and the
running service reported `x86_64`.

Within that service, the `linux-x86_64` vendor archives and release tools built
successfully. The formal staged bundle then passed both:

```bash
bash scripts/checks/release/check_release_stage_dependency_closure.sh \
  /tmp/vj-linux-x86_64-release-stage/vj-v0.2.0-beta.3-linux-x86_64
bash scripts/checks/release/check_release_stage_tool_smoke.sh \
  /tmp/vj-linux-x86_64-release-stage/vj-v0.2.0-beta.3-linux-x86_64
```

The second check uses `PATH=/nonexistent`, builds a native executable through
the packaged `vj build`, and runs that executable. Linux x86_64 is therefore no
longer a pending local portable-release validation item.
