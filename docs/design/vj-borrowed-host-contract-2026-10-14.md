# Borrowed host capability and canonical call diagnostics

Date: 2026-10-14. Status: implemented and verified by scoped gates.

The current ordinary Blog diagnostic records 129 borrowed host declines inside
175 direct fallbacks. The transitive proof admits CALL_HOST when an inline host
exists, but borrowed machine/linear helpers execute only admitted nonallocating,
reference-free kernels. They never invoke the general inline host. Presence is
therefore not the capability being proved. Per-target completion maps also use
the body's external logical ordinal instead of the resolved component slot;
aggregate counts are valid but target attribution is incomplete.

[LLVM statepoints](https://www.llvm.org/docs/Statepoints.html) distinguish calls
that can reach collector safepoints from leaf calls that cannot. This is a
boundary model reference, not performance evidence. VJ keeps collection at its
scheduler boundary and checked roots rather than importing LLVM relocation IR.
The borrowed proof must describe the helper's actual leaf capability. Widening
borrowed execution to general host effects would require a durable callee cursor,
effect commit protocol and collection transition; the existing rooted child
already supplies that contract. Select that owned child before executing a
borrowed prefix when the host kernel cannot stay in the leaf contract.

## Invariants and migration

- Add one stateless operation capability predicate for nonallocating kernels
  with reference-free results. It is descriptive, not authority: exact checked
  operation/frame/program binding and execution checks remain unchanged.
  Use it in the transitive proof and borrowed machine/linear kernel consumers.
  Rooted helpers retain their separate per-instruction cursor and host behavior.
- A boundary CALL_HOST fails the borrowed proof regardless of inline-host
  presence. Proven kernels remain eligible without a general host adapter.
  Remove the unused inline-host field from borrowed machine context. No new
  whole-body cache, selector, adapter, runtime or host contract is introduced.
- Borrowed activation lifetimes, roots, recursive proof, async rejection,
  budgets, native exceptions, fallback, cancellation and shutdown stay owned by
  their existing checked generation/runtime/scheduler. No host effect executes
  inside a borrowed body before a possible replay. Allocation failures continue
  to propagate through the producer's typed exception boundary.
- Return the authenticated resolved component target from the direct helper
  alongside its status. Record completion/activation/handoff targets using that
  slot, while the native input is still verified as the checked logical symbol.
  Diagnostic identity grants no execution permission and changes no ABI image.
  Invalid or unpublished targets remain unattributed; do not invent an index.
- Handoff attribution is tied to the current native cursor. Helpers overwrite
  the retained target for each direct call, including failure. Never reuse a
  previous call's target for a different unsupported instruction.
- Metadata stays immutable and thread publication is unchanged. Diagnostic
  counters stay on the serialized runtime thread; background compilers receive
  no host state, roots or diagnostic mutation authority.

## Acceptance

Use an admitted Clock host boundary with a deterministic counting adapter and
promoted parent/child. Verify one effect per call, scalar results, owned native
child behavior and zero borrowed-host declines. Keep the pure scalar native
positive and reference/allocation fallback regressions. Reacquire real Blog
requests and require target maps to sum to their aggregate completions/owned
activations; preserve invalid-target limitations. Run Fast/Safe product,
scheduler/GC, compiler/product owners, middleware and Blog GA, then separate
source/artifact startup rounds with fresh identities. No Node performance
comparisons until complete replacement correctness passes. Full performance
metrics and ratios remain unknown; expected sustained improvement is unquantified.

This runtime-core correction benefits backend/automation host calls and makes
agent diagnosis reproducible. Complexity is one shared predicate and one
call-local resolved identity; no additional dynamic capability owner exists.

## Verified scope

Fast/Safe counting Clock tests execute nine promoted parent/child calls with one
host effect and result 77 each. Diagnostics record nine owned activations, zero
direct fallbacks, zero borrowed linear rejects, and one cached leaf-proof
rejection of the Clock boundary. Pure scalar and real application kernel calls
retain native execution. Scheduler/GC, compiler/product owner, middleware and
complete Blog GA pass; C++ review has no scoped findings. Static analyzers are
unavailable. Initial test failures used the wrong completion enum spelling or
omitted explicit Return completion in the isolated scheduler; retain both.

The ordinary Blog diagnostic validates 65 complete responses/headers/bodies,
unchanged logical database and exit zero. Borrowed host declines fall from the
historical 129 to zero, direct fallbacks from 175 to 46, while 1,281 direct native
completions remain. Canonical per-target completion and managed-activation sums
are exactly 1,281 and 3,165, matching their aggregate counters. No old incomplete
target maps are presented as current attribution. Root native runs remain 9,889;
total handoffs are 3,592. Instrumented overlapping CPU phases are not acceptance
scores and no causal throughput/CPU improvement is claimed.

Five independent source-cold and five fresh artifact rounds pass health/shutdown
validation. Internal listener medians are 44.126 ms and 10.436 ms, with sample
standard deviations 1.269 ms and 0.255 ms. Full ready/first response, throughput,
p95, CPU, memory, optional AOT and all Node ratios remain unknown.

The remaining root host profile includes module 12 operations Construct and
Copy: 477 and 1,234 handoffs respectively. Module 12 is the checked variant
runtime. Rooted host kernel entry still rejects reference-bearing results even
though rooted synchronous/batch kernels already permit them through the same
checked slots. Variant Copy is nonallocating; this is a separate confirmed
rooted-helper capability mismatch. It must be addressed with rooted reference
publication/lifetime/GC tests, without widening this borrowed contract.
