# WF-POSTGA-010 Linux arm64 Container Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Cell:** `WF-POSTGA-010`  
**Evidence class:** reproducible Linux arm64 container clean-profile run  
**Date:** 2026-08-16  
**Repository revision:** `255151526397dce68cada5014ba21116c37ac9d5`

## Environment

```text
host:   Linux
machine: aarch64
kernel: 6.12.76-linuxkit
zig:    0.16.0
llvm:   18.1.8
compose lane: docker/linux-release
```

The compose lane mounts the checkout but uses separate tmpfs filesystems for
`/workspace/zig-out` and `/workspace/.zig-cache`. The build therefore cannot
reuse the macOS host's generated product or cache.

## Command

```text
VJ_ZIG=/opt/zig/zig bash scripts/workflow/gates/check_post_ga_010.sh
```

## Results

```text
native grammar ownership: PASS
17 accepted heads / 16 AST owners
test-workflow-contextual-lowering: 21/21
test-workflow-native-contextual-controls dynamic: 44/44
test-workflow-native-contextual-controls static: 49/49
WF-POSTGA-010 focused gate: PASS
```

The dynamic namespace was:

```text
/workspace/zig-out/targets/aarch64-linux.6.12.76...6.12.76-gnu.2.35/Debug-llvm-dynamic-none-linux-compiler-c58f599bafcb297
```

The static namespace was:

```text
/workspace/zig-out/targets/aarch64-linux.6.12.76...6.12.76-gnu.2.35/Debug-llvm-static-none-linux-compiler-c328faca17016311
```

## Acceptance boundary

This closes the reproducible Linux arm64 container evidence lane. It does not
claim hosted Linux-machine evidence. The post-GA matrix must retain the cell
open until the hosted `ubuntu-22.04-arm` execution is available, because the
container and hosted runner have different trust and environment boundaries.
