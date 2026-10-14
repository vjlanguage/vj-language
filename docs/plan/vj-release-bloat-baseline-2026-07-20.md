# VJ Release Bloat Baseline

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-20  
Task: `MOD-001`  
Source artifacts: current `v0.2.0-beta.3` candidate archives under `dist/`,
extracted before inspection.

## Reproducible collector

The checked-in collector is
[`scripts/distribution/write_release_bloat_report.py`](../../scripts/distribution/write_release_bloat_report.py).
It writes a target-indexed JSON report containing every staged file and hash,
category totals, duplicate-file groups, largest files, binary segment/symbol
output, dynamic dependencies, the release dependency inventory, and loader
trace results.

The checked-in raw reports are:

- [macos-aarch64.json](evidence/vj-release-bloat-baseline-2026-07-20/macos-aarch64.json)
- [linux-aarch64.json](evidence/vj-release-bloat-baseline-2026-07-20/linux-aarch64.json)
- [linux-x86_64.json](evidence/vj-release-bloat-baseline-2026-07-20/linux-x86_64.json)

For macOS, extract the archive and run:

```bash
python3 scripts/distribution/write_release_bloat_report.py \
  --bundle <extracted>/vj-v0.2.0-beta.3-macos-aarch64 \
  --target macos-aarch64 \
  --archive dist/v0.2.0-beta.3/candidate/vj-v0.2.0-beta.3-macos-aarch64.tar.gz \
  --output /tmp/vj-mod001-macos-aarch64.json \
  --capture-loader-traces
```

For Linux, run the same command through
`docker/linux-release/compose.yml` on the target-native architecture. The
current ARM64 result used the native ARM64 service. The `linux/amd64` result
was collected through the `linux/amd64` Compose environment for structural and
behavior comparison only; it is not native x86_64 release acceptance on this
ARM host.

## Whole-package measurements

| Target | Archive bytes | Unpacked bytes | Core | LLVM runtime | Private linker | Network static input | Exact duplicate bytes |
|---|---:|---:|---:|---:|---:|---:|---:|
| macos-aarch64 | 70,460,134 | 247,738,535 | 53,715,328 | 126,559,728 | 15,632,488 | 19,574,524 | 649,648 |
| linux-aarch64 | 142,981,034 | 465,776,672 | 57,707,768 | 147,939,040 | 191,817,310 | 19,823,048 | 154,543,576 |
| linux-x86_64 | 149,820,015 | 482,913,004 | 58,108,768 | 155,082,592 | 203,239,190 | 19,439,472 | 161,618,136 |

`Core`, `LLVM runtime`, `Private linker`, and `Network static input` are
exclusive file-category totals, not estimates of process resident memory.
Their purpose is to identify package ownership before any module extraction.

## Observed root cause

The dominant current package waste is not `bin/vj` and not an argument for
splitting parser, semantics, IR, VM, or GC.

On both Linux targets, the same `libLLVM-18.so.18.1` and ICU libraries are
present in the public `lib/` runtime and copied again under
`libexec/vj-linker/lib/`. The file hashes in the JSON reports prove the copies
are byte-identical. This accounts for most of the measured exact duplicate
bytes: `154,543,576` on aarch64 and `161,618,136` on x86_64.

The next extraction decision must therefore first normalize the private linker
to reuse the bundle's canonical LLVM/ICU runtime through a package-relative
loader path. Moving compiler-core code into more libraries would not remove
these duplicated bytes and would violate the one-core object-ownership rule.

`libnet_backend.a` is about 19 MB on each target, but it is recorded as a
static native-link input, not as proof that ordinary `vj run` loads a network
backend. Workflow code is currently owned by `libvj_core`; whether it warrants
an on-demand module remains a later, measured decision after the duplicate
linker payload is corrected.

## Loader-trace results

For all three target archives, the collector ran with `PATH=/nonexistent`, a
nonexistent Zig path/cache, and a bundle-relative VJ executable:

| Command path | macos-aarch64 | linux-aarch64 | linux-x86_64 Compose baseline |
|---|---|---|---|
| `vj run app.vj` | success; no LLVM/backend load | success; no LLVM/backend load | success; no LLVM/backend load |
| `vj run --workflow release workflow.vj` | success; no LLVM/backend load | success; no LLVM/backend load | success; no LLVM/backend load |
| `vj build app.vj -o native-app` | success; LLVM/backend loaded | success; LLVM/backend loaded | success; LLVM/backend loaded |
| Debug/profiler release tool | not shipped | not shipped | not shipped |

This proves the current lazy native-codegen boundary for the measured archives.
It does not supersede the separate clean-host, signing, notarization, or
native-Intel acceptance requirements in the release plan.

## Stable CLI boundary gate

`scripts/checks/release/check_release_cli_module_boundary.py` is now called by
`scripts/build/release/stage_artifacts.sh` for every target. It passed on the three
extracted candidate archives. The gate requires `vj`, `vjc`, `vjbuild`,
`vjfmt`, and `vjdoc` to directly require only `libvj_core` plus approved
system libraries; Linux binaries must also use `$ORIGIN/../lib`. It rejects a
direct dependency on LLVM, `libvj_llvm_backend`, the private linker, network,
Workflow, debug, profiler, or observability implementation libraries.

## Next task

`MOD-003`: normalize the native-build backend and private-linker boundary so
the bundle's canonical LLVM/ICU runtime is not copied into the private linker
payload.
