# VJ Language Introspection Security Review

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Review status:** Accepted for schema v13 and profiles `minimal`, `standard`,
and `full`.

**L5 status:** Not accepted for production. The L5 capability/artifact slice
has focused executable evidence, but this review does not approve in-process
runtime evaluation or code generation until the L5 proposal's independent
security, fuzz, signing, native-parity, and clean-host gates pass.

## Threat model

Reflection input may contain untrusted names, type IDs, function IDs, receiver
objects, argument arrays, module names, source ranges, and metadata artifacts.
The design assumes an attacker can forge integers and malformed serialized
metadata, but cannot be given raw native pointers or an implicit capability.

## Controls

- Metadata is compiler-owned, versioned, length-bounded, and rejected on
  malformed, stale, or newer schema input; invalid metadata is never published.
- Public lookup and calls are export/visibility gated. Authorized private
  descriptor reads derive authority from the defining-module frame, not from a
  caller-supplied module string.
- Field reads, construction, overload selection, and invocation validate the
  receiver, type, arity, defaults, and conversions before mutation or call.
- Source spans and embedded snapshots are bounded artifact-owned data;
  reflection never opens paths, follows symlinks, evaluates source, or
  generates code at runtime.
- Profiles trim data deliberately. Debugger locals, captures, and profiler
  counters require `full`; absent data is unavailable/zero rather than guessed.
- VM and native paths share the canonical registry and structured failure
  codes. Native handles remain opaque and no raw pointer or function-pointer
  operation is public; no raw pointer or function-pointer operation is public.
- L5 capability operations hold a lifecycle lease. Revocation is immediate,
  while capability destruction marks the capability revoked and waits for
  active compile/execute operations to drain before freeing it.

## Required machine checks

Run `python3 scripts/checks/language/check_vj_introspection_security.py` and the contract,
budget, release, and LSP gates. The security gate checks this review, the
fail-closed API markers, the full-profile-only profiler boundary, and the
negative product fixtures.

For the accepted L0-L4 introspection surface, residual non-goals are
deliberate: arbitrary source evaluation, unsafe pointer access, GC graph
exposure, visibility bypass, and runtime code generation.

## L5 provisional boundary

 The current L5 implementation is VM-first and explicitly denies async,
 IO, process, unhosted imports, and dynamic module effects; native execution is
 available only through the bounded, worker-isolated adapter. It adds source,
instruction, memory, wall-time, and output quotas, capability revocation,
  artifact structural validation, SHA-256 integrity verification, allocation-count
  accounting, cooperative cancellation, active-artifact lease draining, and
  in-memory generation rollback. Compile-phase parse, semantic, IR, optimizer,
  and bundled-module boundaries also enforce the capability wall-time budget.
  These are implementation controls, not an
  independent security approval. The local L5 matrix now has 98 rows, every row
  is checked for an executable evidence target and an explicit ownership marker;
  the POSIX malicious-worker fixture also rejects a forged typed-struct result
  whose identity is correct but whose field schema is not,
  and the standalone LSan smoke
  lane covers 200 compile/execute cycles without a VJ-owned leak report.
  General native L5 code generation, complex native ABI, VM-equivalent
  cross-platform cancellation semantics,
  long-duration/independent sanitizer coverage and independent adversarial
  sandbox review remain release blockers. Windows runtime execution is retained
  as optional portability evidence, not a standard L5 blocker. The
  reproducible Linux/aarch64 L5
  TSAN gate covers 10000 deterministic fuzz inputs, and the focused macOS gate
  completes the same corpus with the explicitly supplied LLVM 22 runtime. The
  default LLVM 18 runtime crashes in `sanitizer_procmaps_mac.cpp` while
  initializing against macOS 26.5.2 dyld, before test startup. Neither
  sanitizer gate substitutes for independent security review. A narrowly scoped
  isolated pure-native lane is implemented behind explicit `allow_native` opt-in
  and a deployed LLVM backend path. Its worker image carries only the minimal
  budget/cancellation and bounded value-wire conversion ABI; it never shares
  host-process runtime pointers or capabilities. Artifact signatures retain the bounded
  scalar parameter types and reject mismatched or null typed arguments before
  worker spawn. The lane accepts only scalar expressions and bounded
  scalar/string/array/object pure module adapters, and is loaded only by the
  separately installed worker process. Every image carries only the minimal
  worker budget/cancellation ABI required for its isolated execution; it does
  not share host-process pointers or capabilities. Native compilation checks capability
  revocation before and after compilation and charges compiler elapsed time
  against the native wall-time budget;
  native admission symbolically resolves bounded named calls, rejects recursive
  graphs and unresolved/native/interface/closure dispatch, and allows only
  acyclic direct helpers;
  native execution uses an isolated translated-IR tick budget and publishes the
  completed tick count; budget exhaustion aborts the worker before a result is
  published rather than exposing an unmeasured machine-instruction claim;
  missing worker configuration fails closed. macOS
  native memory is enforced by parent-side RSS monitoring because the host
  rejects lowering RLIMIT_RSS; low-memory termination is covered by the matrix.
  It is not approval for general native module execution. The L5
  dependency boundary now requires a complete host-supplied in-memory graph and
  rejects filesystem fallback, duplicate identities, and missing dependencies.
  Execution-result owners retain the artifact-store execution lease until the
  result is released, preventing published module destruction from racing a
  live VM owner. Length-delimited L5 source rejects embedded NUL bytes before
  the C-string compiler boundary.
  Concurrent L5 VM callers are currently protected by a runtime gate because
  VM object/GC bookkeeping is process-wide; this prevents observed corruption
  but is safe serialization, not parallel realm-local GC isolation.
Ed25519
verification now includes a host-owned persistent trust store with explicit
registration, revocation, rotation, atomic save/load, and corrupt-file
rejection. POSIX persistence enforces owner-only `0600`; Windows persistence
creates and validates a protected owner/SYSTEM DACL and rejects reparse points
or unknown principals. Trust-root deployment policy, independent key custody,
and adversarial review remain required.
