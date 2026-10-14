# VJ Debugger and Profiler Release Acceptance Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-20  
**Scope:** DBP-008 for the current portable-release candidate targets.

## Evidence matrix

| Target | Execution environment | Result |
| --- | --- | --- |
| `macos-aarch64` | Native Apple Silicon host | Formal stage content, dependency closure, dependency inventory, rejection, clean-PATH tools, optional-backend negatives, archive, and SPDX SBOM passed. |
| `linux-aarch64` | Native ARM64 Docker Compose release and clean-host containers | Formal stage gates, optional-backend negatives, archive, SPDX SBOM, and extracted clean-host `vj run` / `vj build` smoke passed. |
| `linux-x86_64` | Docker `linux/amd64` under QEMU on the ARM64 host | Formal stage gates, optional-backend negatives, archive, SPDX SBOM, and extracted clean-host smoke passed. This is structural portability evidence only, not native x86_64 performance acceptance. |

`macos-x86_64` remains outside this candidate scope and still requires native
Intel acceptance when that target resumes.

## Boundary and integrity checks

Each formal stage contained `lib/vj/libvj_debug_backend` and
`lib/vj/libvj_profiler_backend`. The stage generated `MODULES.sha256`; content
and dependency gates rejected corrupt module metadata and invalid dependencies.
The optional-backend gate verified missing-module, wrong-symbol, ABI-mismatch,
and hash-corruption diagnostics for both modules.

The debug backend implementation exports private `vj_debug_backend_*` symbols.
This prevents ELF/Mach-O symbol interposition from routing a backend call back
through the public core loader facade. A real newline-delimited DAP
`disconnect` request now exits normally after a single package-relative,
integrity-checked debug backend load.

## Linux aarch64 measured result

The checked-in machine-readable reports are:

- `evidence/vj-debug-profiler-dbp008-2026-07-20/linux-aarch64-bloat.json`
- `evidence/vj-debug-profiler-dbp008-2026-07-20/linux-aarch64-startup.json`

The archive is 95,973,616 bytes and the unpacked bundle is 329,762,871 bytes.
The debug and profiler backend payloads are respectively 2,747,784 and
1,726,408 bytes. Against the `MOD-007` Linux aarch64 baseline, median cold
startup improved from 1.271 ms to 1.043 ms; steady startup was 0.920 ms versus
0.908 ms. The normal `run`, workflow, and native `build` trace caused neither
diagnostic backend to load. Explicit `debug` and `profile` each loaded only
their matching backend once.

## macOS aarch64 measured result

The checked-in machine-readable reports are:

- `evidence/vj-debug-profiler-dbp008-2026-07-20/macos-aarch64-bloat.json`
- `evidence/vj-debug-profiler-dbp008-2026-07-20/macos-aarch64-startup.json`

The archive is 58,487,252 bytes and the unpacked bundle is 190,213,709 bytes.
Against the `MOD-007` macOS aarch64 baseline, median cold startup improved
from 13.617 ms to 10.961 ms and steady startup remained effectively flat at
10.055 ms versus 10.090 ms. Loader traces again show no diagnostic module for
normal work and exactly one matching module for explicit debug/profile work.

## Deliberate limits

This evidence does not claim a four-target production release, macOS Intel
acceptance, Developer ID signing, or Apple notarization. Those remain owned by
the release-distribution plan rather than this debugger/profiler boundary plan.
