# Standalone entry result and process status

Status: implementation contract recorded before changes. The current CLI checks retained result presence and discards the integer value on four source/artifact execution branches. A Blog worker returning one for missing schema therefore exits zero. This impairs backend deployment and automation failure handling.

## Comparison and decision

[C# entry methods](https://learn.microsoft.com/en-us/dotnet/csharp/fundamentals/program-structure/main-command-line) distinguish void/int and their asynchronous equivalents. [Rust Termination](https://doc.rust-lang.org/std/process/trait.Termination.html) supports typed termination; its [exit guidance](https://doc.rust-lang.org/std/process/fn.exit.html) favors returning after resource cleanup. Adopt a small explicit standalone process contract, using existing VJ checked completion types and retained results. Do not add a termination trait, boxed ABI, alternate executor, or force-exit primitive for this defect.

- A standalone entry must complete with void or int. This applies to synchronous and asynchronous entry methods; the checked program already stores the unwrapped asynchronous completion type. Reject other completion shapes before creating a runtime or executing module initializers/user effects. Embedding sessions retain their existing general typed result contract.
- Void means process status zero. Integers in the portable range 0 through 255 are preserved exactly. Reject negative and larger values with a diagnostic and status one; never truncate or wrap them into success. Value range can only be checked after evaluation; the value is not a compile-time type error.
- A successful nonzero application result is not an engine failure. Preserve the application's diagnostics and do not print a spurious engine error for a valid nonzero status. Admission, execution, result-access, invalid-status and shutdown failures produce a diagnostic and status one.
- All ordinary source, authenticated adjacent checked-program, explicit checked-program and AOT package paths use one standalone entry/status boundary over the existing component runner. Build/check and embedding remain general checked-program operations; their valid result types do not imply a program is a valid standalone process.

## Ownership and failure invariants

Check entry completion from authenticated source tables before runtime creation. Do not derive it from frontend pointers, unchecked declarations or a second eligibility cache. Interpret only the canonical retained scalar after the existing runner has settled and acknowledged session shutdown. The owner remains alive on its owning thread during scalar access, then releases roots normally. No runtime value representation crosses into the CLI. No scheduler, GC, tier, cancellation or host-effect implementation changes.

The process facade delegates execution exactly once. Execution/shutdown failures retain their current combined diagnostics and cannot be overwritten by an application status. Invalid metadata is rejected defensively. Failure to access a canonical retained result is an engine error, never success. Signal cancellation retains the existing execution/shutdown protocol and is tested through the real Blog worker.

## Migration and acceptance

The lexical signature inventory locates non-int/void historical fixtures; verify actual consumers before changing any. Embedded typed-result fixtures remain valid. Standalone fixtures returning computed values must explicitly validate their behavior and return the intended process status; do not mask failures with blanket expected-zero edits. No compatibility selector is introduced.

Retain old producer snapshots and demonstrate the baseline integer loss. Add ordinary product tests for void, zero, positive nonzero and 255, negative/out-of-range values, synchronous/asynchronous completion, and non-int completion rejection before initializer/entry effects. Exercise source-cold, adjacent artifact, explicit program and AOT lanes. Test missing-schema Blog exit one and no schema creation. Run guarded Fast/Safe builds, relevant product/runtime suites and the maintained replacement qualification population. Any changed host producer invalidates previous current runtime measurements. No new Node comparison is permitted while the full replacement prerequisite is incomplete.

This belongs at the standalone CLI/engine process boundary. It improves agent-visible failure diagnosis without widening language/runtime scope. Complexity cost: a small process facade, a shared CLI call site, and meaningful product checks; existing embedding result ownership remains authoritative. Performance magnitude is unknown.
