# Optional Linux musl GA output

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-25 -->
> Applicability: Accepted release-planning scope for an optional future output.
> Implementation, device compatibility, and release qualification are pending.
> This record does not reactivate historical release queues or certify a target.

## Accepted scope

Record Linux musl as an opt-in output for a future GA release. Its absence must
not block the base GA release. When selected for publication, it must pass its
own acceptance checks before being advertised as supported.

The initial target is `aarch64-linux-musl`, motivated by GL.iNet-class ARM64
OpenWrt routers and Linux edge gateways. This is not blanket support for every
GL.iNet model or firmware. An x86_64 musl output may be evaluated separately;
it is not part of this initial commitment. Bare-metal, RTOS, MIPS, and 32-bit ARM
are outside this scope.

Keep the existing GNU/Linux outputs. The musl output is a separate target and
ABI, not a switch that silently replaces them. Its eventual release name and
CLI/build option must be defined during implementation; no such command or
release target is implemented by this record.

## Product review and placement

- Backend and automation benefit: deploy lightweight management APIs, scheduled
  jobs, and network automation on OpenWrt-class devices.
- Agent benefit: explicit target identities, dependency manifests, diagnostics,
  and reproducible device checks make deployment failures easier to identify
  and repair.
- Placement: release/build tooling, target-specific dependency builds, packaging,
  and host integration. Preserve the shared language and checked-program
  contracts; do not introduce a separate embedded language or execution owner.
- Disposition: add an optional release-planning item; defer implementation and
  support claims until target-specific qualification.
- Complexity cost: a musl toolchain/dependency lane, isolated caches and outputs,
  artifact compatibility rules, and ongoing OpenWrt device validation.

## Required implementation and qualification

1. Define the exact target triple, CPU baseline, libc/toolchain versions, minimum
   kernel, firmware, and dependency identities. Build every bundled native
   dependency for that identity. Decide and document static/dynamic linkage and
   all remaining device dependencies; musl alone does not imply a standalone
   executable or universal firmware compatibility.
2. Produce the target-compatible launcher/runtime and the application artifact
   forms supported by that producer, including AOT. Validate producer binding
   and reject incompatible artifacts. Do not reuse macOS, GNU/Linux, or x86
   generated products as ARM64 musl inputs or acceptance evidence.
3. Keep toolchains, local/global caches, artifact roots, and evidence isolated
   by complete target/configuration identity, following repository storage and
   guarded-build rules. Declare acquisition budgets before building.
4. Validate target-native execution with Hello World and a representative
   management HTTP service plus a scheduled automation task. Cover applicable
   DNS/TLS, files, timers, failures, cancellation, resource cleanup, and clean
   shutdown without weakening the ordinary runtime contract.
5. Run the representative workloads on at least one explicitly identified
   physical ARM64 OpenWrt device. Record model, CPU, firmware, kernel, libc,
   available RAM/storage, producer and artifact hashes, commands, and results.
   Measure startup, peak RSS, installed size, and sustained-operation memory
   under a declared duration and load; define acceptance budgets before testing
   and leave capacity for routing and other existing services.
6. Publish only a qualified optional output with checksums, dependency and
   compatibility information, installation/removal instructions, and retained
   target-specific evidence. Add it to the supported release matrix only when
   its release graph and acceptance evidence agree.

## Current evidence boundary

The inspected [release graph](../../build/release.zig) declares GNU/Linux ARM64
and x86_64 outputs, not a musl release output. The retained
[release matrix](../project/RELEASE.md#supported-ga-platform-matrix) is not
evidence of OpenWrt device qualification. Existing macOS Hello World results
must not be used as Linux musl performance or memory guarantees.

This planning decision makes no build, runtime, performance, or shipped-support
claim. Implementation starts only when this optional output is explicitly
selected for work.
