# Bounded ARM native stack attribution

## Evidence and decision

The accepted current program/c16 public-read diagnostic localizes sampled caller-thread CPU to native calls and response/metadata construction. Its inclusive phase timers cannot separate admission, publication and aggregate operations. No exclusive root cause or speedup has been established. The existing producer retains ELF symbols, debug information and unwind data, so a read-only external stack observer can discriminate C++ paths without a product rebuild or another runtime.

This belongs in verification tooling. It benefits backend optimization and lets agents review actual native addresses against an immutable producer. It changes no language, core, standard-library, host-effect or scheduler contract.

## Mature implementation references

V8's [sampler](https://chromium.googlesource.com/v8/v8/+/cb29f9cdbceace4e8ea3a9701e421acea3ff9c6d/src/profiler/sampler.cc) captures register state and delegates bounded stack inspection. VJ will likewise retain real control addresses and reject unsupported frames rather than inventing a complete stack. The mechanism here is external Linux tracing, not V8's in-process signal handler.

The official [Linux ptrace documentation](https://www.man7.org/linux/man-pages/man2/ptrace.2.html) specifies per-thread seizure, interruption, register reads and detach, including signal-delivery stops. The [ARM64 Linux UAPI](https://raw.githubusercontent.com/torvalds/linux/master/arch/arm64/include/uapi/asm/ptrace.h) defines 31 general registers followed by SP, PC and PSTATE.

## Boundaries and invariants

Only the VJ child created by the owned diagnostic Node client may be observed. Validate its actual parent, process group, executable inode and process birth before attachment and each sampling stop. Retain a pidfd. The container has read-only source/package/SDK mounts, no network and only its diagnostic evidence directory writable. SYS_PTRACE is scoped to this private container; no host PID namespace or Docker socket is mounted.

Seize only the main thread. Interrupt it, consume the actual wait status, read NT_PRSTATUS and at most 32 frame-pointer pairs, then resume. Never write registers or target memory. Persist PC/SP/FP and executable return addresses only, not raw registers, stack contents, environment or user values. Require 16-byte alignment, strictly increasing frame pointers inside the stack mapping, and executable return addresses. Missing or unsupported frames remain truncated/unknown. File symbolization uses the exact producer SHA and ELF load bias; anonymous JIT code remains unknown unless independently mapped.

Sampler cleanup must detach a stopped tracee or interrupt a running tracee before detaching. Real signal-delivery stops are forwarded rather than swallowed. A seized group-stop is a distinct state: do not CONT or DETACH it into execution. It fails this disposable experiment; cleanup retires the exact owned process through its pidfd and observes termination. External group-stops are never counted as accepted samples or transparent continuation. Exceptions and deadlines fail the acquisition; the established owned group/container retirement remains the final cleanup boundary. No observed pause can become a performance score.

The observer takes at most 128 wall-time samples during the same full 8,192-request,16-client public-read workload. Wall-time samples and pre-stop R/S states do not establish exclusive CPU percentages. Main-thread observations exclude database worker stacks. All response bodies, headers, descriptors and the actual closed database remain mandatory. A diagnostic handshake bounds observation to the load window without changing business logic or request dispatch. Sampling uses the current ordinary checked package and no tier threshold override.

## Acceptance and storage

Before VJ execution, test the ARM register ABI and detach/resume behavior on a disposable owned child, plus pure negative controls for invalid/cyclic/out-of-range frame chains and foreign process identities. Confirm the current full correctness gate and immutable inputs before and after a real acquisition. Require clean application/collector retirement and independent raw replay. All results remain diagnostic, with no new Node business comparison.

Raw stack metadata is bounded to 128 KiB, full response evidence to 512 KiB and actual database evidence to 16 KiB. Use a complete declared storage reserve within the unchanged 512 MiB global evidence cap. Do not copy packages, create build caches or rebuild LLVM for this observer. Preserve failed acquisitions separately.

## Dispatch-window classification

The client atomically publishes Linux monotonic start and end timestamps around the full dispatcher. The observer waits for the start marker and records each actual ptrace stop timestamp. Only address samples with stop timestamps inside the half-open dispatch interval are classified as load observations. Edge samples remain retained and excluded. This includes genuine network and scheduler waits inside dispatch; it is not an exclusive CPU profile. An actual ARM Python-before / Node-hrtime / Python-after bracket control verifies the clock relationship before workload acquisition. The current observer also passes actual normal, exceptional, signal-delivery and external group-stop smoke controls.
