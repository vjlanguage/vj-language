# VJ Stage Five — Clean-Environment Installation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner tasks:** `VJLANG-LT-039.1` … `VJLANG-LT-039.5`  
**Status:** Supported targets, staging/archive checks, clean-host product
evidence, and unavailable-target records locked for Stage Five foundation.

## 039.1 Supported targets and prerequisites

| Target | Candidate status | Prerequisites |
|---|---|---|
| `linux-x86_64` | Candidate | glibc ≥ 2.35 host for native validation; bundled LLVM/LLD in stage |
| `linux-aarch64` | Candidate | Same as linux-x86_64 |
| `macos-aarch64` | Candidate | Apple CLT/Xcode SDK for native `vj build` smoke |
| `macos-x86_64` | Deferred (not current candidate package) | Native Intel validation deferred until August 2026 |

Authority: `docs/guides/native-release.md`,
`docs/plan/vj-product-direction-2026-07-18.md`,
`scripts/build/release/stage_manifest.sh`.

Formal public production claims remain owned by the release plans (`RLS-*`).
This Stage Five gate proves **host-local** clean-install evidence only.

## 039.2 Dependency-closed archive from explicit staging

Build path (native host):

```text
zig build -Doptimize=ReleaseFast \
  -Drelease_subpath=<host-subpath> \
  [-Dtarget=<zig-target>] \
  install-vj-release
```

Then archive the staged tree under `zig-out/<subpath>/` into a transport
tarball and extract into a fresh directory (never publish raw `zig-out` as the
user-facing root without this extract step).

## 039.3 Extraction, relocation, version, PATH

After extract:

1. Relocate the extracted root to a second path.
2. Run `bin/vj --version` and `bin/vj --help` with
   `/usr/bin/env -i` + `PATH=/nonexistent`.
3. Reject presence of `bin/vjpm` in the stage (developer-only).

## 039.4 Product fixtures on clean host

Using the relocated stage `bin/vj`, run:

- `tests/misc/testStageFourServerProduct.vj` (+ `stageFourServerRoutes.vj`)
- `tests/misc/testStageFourGameProduct.vj`
- `tests/misc/testStageFourToolProduct.vj` (+ `stageFourToolScan.vj`)

under clean `PATH`. Observable markers must match Stage Four contracts.

## 039.5 Unavailable targets

Targets not validated on the current host must be recorded as
`unavailable / unverified` without claiming completion. Never invent archives.

## Forbidden

1. Claiming multi-target candidate package completion from one host.
2. Publishing raw `zig-out` without extract/relocate proof.
3. Shipping `vjpm` in the stage.
4. Inventing archives for unavailable targets.

## Verification

```text
make check-vj-stage-five-clean-install
```
