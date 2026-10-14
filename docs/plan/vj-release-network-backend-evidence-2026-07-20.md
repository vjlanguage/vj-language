# VJ Release Network Backend Evidence - 2026-07-20

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

This evidence closes `MOD-004` in the authoritative
[`VJ Release Binary Modularization Plan`](vj-release-binary-modularization-plan-2026-07-20.md).
The baseline identified `libnet_backend.a` as an independently owned,
on-demand network subsystem. The release boundary is now:

```text
lib/libvj_core                 VM, language/runtime graph, network proxies
lib/vj/libvj_network_backend  real std/net implementation and service state
libexec/vj-linker/sysroot/lib/libnet_backend.a
                               private static input for vj build output only
```

The static archive remains mandatory for a native executable produced by
`vj build`, which does not link `libvj_core`. It is not a public runtime
library and it is not a fallback for the dynamic network plugin.

## ABI and ownership

- `src/vm/network_backend_abi.hpp` defines ABI version `1`, a fixed dispatch
  table of 45 existing VJ native names, and only fixed-layout C data/function
  pointers.
- `src/vm/network_backend_loader.cpp` is compiled into `libvj_core`. It
  registers stable proxies and lazily opens exactly
  `lib/vj/libvj_network_backend.{dylib,so}` relative to the running VJ binary.
- `src/vm/vm_stdlib_net.cpp`, libhv, uWebSockets, zlib, and network state are
  compiled only into `libvj_network_backend` at runtime.
- The loader has no PATH lookup, current-directory lookup, system-library
  discovery, or static fallback.
- The portable runtime uses the process libc allocator across core and loaded
  modules. The private native-link archive retains its allocator closure only
  for produced native applications; it is not loaded as a second runtime
  allocator.

## macOS aarch64 evidence

Native macOS aarch64 release build and staging commands:

```bash
zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-aarch64 install-vj-release
VJ_LLVM_BINDIR="$(/opt/homebrew/opt/llvm@18/bin/llvm-config --bindir)" \
  bash scripts/build/release/stage_linker.sh macos-aarch64
VJ_RELEASE_STAGE_DIR=dist/mod004-network-stage \
  bash scripts/build/release/stage_artifacts.sh macos-aarch64
bash scripts/checks/release/check_release_stage_tool_smoke.sh \
  dist/mod004-network-stage/vj-v0.2.0-beta.3-macos-aarch64
```

Observed result: build, stage, CLI-boundary gate, linker-dedup gate, and
clean-PATH stable-tool smoke all passed. The smoke includes a normal `vj run`,
a traced `std.net` call, and `vj build`; the latter linked successfully using
the archive at the private sysroot path.

Observed staged layout and sizes:

| Artifact | Bytes | Observation |
| --- | ---: | --- |
| `lib/libvj_core.dylib` | 8,427,008 | No direct network-plugin dependency. |
| `lib/vj/libvj_network_backend.dylib` | 2,071,856 | Depends on `libvj_core` through the staged `@loader_path/..` rpath. |
| `libexec/vj-linker/sysroot/lib/libnet_backend.a` | 16,743,076 | Present only as private native-link input. |

The stage check proved `lib/libnet_backend.a` is absent. `otool -L` showed no
`vj_network_backend` dependency in `libvj_core`, while the plugin depends only
on `@rpath/libvj_core.dylib` and baseline system libraries.

Runtime checks used real staged artifacts:

- A normal `vj run` with `VJ_NETWORK_BACKEND_TRACE_FILE` created no trace.
- Calling `net.lastError()` created one `backend.load.complete` trace entry.
- Temporarily removing the staged plugin returned the explicit diagnostic
  `VJ network backend is missing: expected .../lib/vj/libvj_network_backend.dylib`.
- Replacing it only for the probe process with a temporary ABI-999 module
  returned `VJ network backend ABI mismatch: expected version 1 and 45
  bindings, got version 999 and 0 bindings`. The real staged plugin was
  restored immediately after each negative probe.

## Linux candidate evidence

The target build/stage/smoke sequence was run through the checked-in Docker
Compose environment:

```bash
VJ_LINUX_PLATFORM=linux/arm64 docker compose -f docker/linux-release/compose.yml ...
# build_release_vendor_archives linux-aarch64
# zig build -Dtarget=aarch64-linux-gnu -Drelease_subpath=linux-aarch64 install-vj-release
# stage_release_linker, stage_release_artifacts, and check_release_stage_tool_smoke

VJ_LINUX_PLATFORM=linux/amd64 docker compose -f docker/linux-release/compose.yml ...
# equivalent linux-x86_64 sequence
```

For both staged bundles the smoke asserted the network plugin under `lib/vj/`,
the private `libnet_backend.a` under the linker sysroot, and the absence of
the old public archive path. Both target sequences returned success from the
container build, staging gates, and clean-PATH smoke.

`linux-aarch64` is native ARM64 Docker Compose evidence. `linux-x86_64` ran
under QEMU on this ARM64 host, so it is structural/emulated evidence only and
does not replace a future native x86_64 host acceptance run.

## Remaining release work

`MOD-004` changes no whole-package success claim: the native static archive
remains required, and package/archive/startup deltas are reserved for
`MOD-007`. The next task is `MOD-005`, which remains conditional on a stable
local Workflow Platform runtime contract.
