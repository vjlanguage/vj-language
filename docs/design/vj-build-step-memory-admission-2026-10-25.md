# Admit heavyweight compiler steps by memory

## Observed verification failure

The global-transfer full build killed the native cursor clang process with
SIGKILL. Container memory.events reported oom_kill=1; kernel logs were unavailable,
so attribution to that event is inferred. Two simultaneous compiler processes
alone held about2.1GiB and2.7GiB, alongside other compile jobs. The VM exposes
8,124,516KiB total memory. Reusing the same target/cache with-j1 then passed all
cursor/product tests and the CLI build in47.25seconds, with no source change.

## Owning design

The installed official Zig0.16.0 build runner accounts only steps with nonzero
max_rss. Its default budget is process.totalSystemMemory; it subtracts claims
before starting a step and returns them after completion. The VJ CLI, product
test and native cursor compilations currently declare zero and can overlap
without a memory claim. See installed lib/std/Build.zig ExecutableOptions and
lib/compiler/build_runner.zig resource scheduling; no toolchain source is changed.

Declare a4GiB scheduling claim for the CLI and cursor compiler steps, and6GiB
for the product test, through the existing Zig API. The first trace-aggregate
product compile measured4,901,756,928bytes and exceeded its original4GiB claim.
The6GiB claim provides headroom for that measured owner. Zig also checks the
observed compile peak against this declared upper bound; it can fail a completed
compile whose peak exceeds the claim. A cached pass does not prove that a future
source recompile fits. These are build admission claims, not measured runtime
RSS or OS-enforced memory limits. On this7.75GiB VM, no two heavy claims can
overlap; larger build hosts retain parallelism. CMake already uses
one worker. Keep existing target/cache/toolchain partitioning and code flags.
Constrained containers with lower quotas must supply an appropriate--maxrss
budget; the default runner physical-memory budget is not a cgroup quota detector.

## Invariants and acceptance

Only build graph scheduling changes. Compiler commands, product semantics,
runtime memory, source/checked/AOT modes, cancellation and release targets remain
unchanged. The guard must fail before work when a step claim exceeds an explicit
budget; never use--skip-oom-steps to claim verification. Resource options do not
create another experiment cache or native product path.

Exercise a deliberately undersized--maxrss admission and retain the expected
failure, then rerun the ordinary default-concurrency guarded full graph with the
same target/cache. Verify all required tests actually ran and passed, no new OOM
event appeared, and record exact binary identity rather than assuming it survived
the rebuild unchanged. No Node comparison or runtime performance claim is involved.
