# Native worker cost attribution

Status: diagnostic design. This is not an engine speedup or a performance score.

## Current problem

The current ordinary C++ source path has retired generic IR construction. Its
separate startup traces attribute approximately 17.5 ms to complete semantic
admission and 5 ms to checked lowering. The preceding controlled replacement
removed LLVM IR from synchronous continuation compilation, reducing the same
ten bodies from 27.222--29.939 ms to 3.547--4.416 ms in diagnostic processes.
The scalar background compiler still consumes 107.995--158.134 ms of thread CPU
in six short read acquisitions. Three individual early-load metric failures
remain in the scored predecessor evidence.

Source inspection establishes that `NativeCodegenProgram::compile_impl` validates
every function and prepares every root map before determining which bodies are
already installed. It also emits wrappers and declarations for the entire
subset and uses LLVM instruction selection even under the fast policy. Their
individual costs are unknown. An overlap with every measured request cannot
establish that worker contention causes the failed p95 round.

## Mature mechanisms and competing changes

| Mechanism | Problem addressed | Cost and VJ decision |
| --- | --- | --- |
| [V8 Sparkplug](https://v8.dev/blog/sparkplug) | A fast first native tier reuses bytecode work and directly emits machine code | Target-specific emitters and limited optimization. Already applicable to the continuation owner; a scalar replacement requires a checked ABI and frame design, not reuse by assertion. |
| [LLVM ORC](https://llvm.org/docs/ORCv2.html) | Materialization, symbol ownership and executable lifetime | Lookup can include compilation and linking. Measure that inclusive boundary and its nested backend before blaming lookup overhead. |
| Immutable checked metadata owned by one compilation session | Repeated type and root-map analysis | Valid only if owner lifetime, source identity, ABI and remapped function identities are explicit. Do not skip validation of unauthenticated program views. |

Select the next implementation only after costs distinguish repeated checking,
root analysis, frontend IR construction, target code generation and publication.
No threshold, queue, cancellation, compilation policy or business work changes
are authorized by this diagnostic design alone.

## Observation contract

Add a private, stack-owned numeric observation to the scalar compiler. The
opt-in `VJ_CPP_NATIVE_COMPILATION_PROFILE_FILE` controls observation only. Disabled
observations read no clocks, allocate no diagnostic storage and write no files.
The observer has a fixed phase table. Wall and thread CPU durations are disjoint
within each record. Record transaction wait, validation, root preparation,
owner/target setup, IR construction, verification, explicit object generation,
materialization and commit. Count supplied/emitted functions, checked/LLVM
instructions and supplied/emitted checked instructions.

The shared-session `ModulePolicyCompiler` emits a separate nested record for
target-machine creation and actual LLVM object generation. Its time is included
in its parent's materialization phase. Never add nested and parent CPU totals.
Numeric process/record identities and monotonic intervals authenticate nesting;
the existing outer worker timeline authenticates which process and job own the
parent. Nested output overhead is included in parent materialization and outer
worker time. Parent-minus-child residual is not pure linking cost. A missing,
incomplete or ambiguous record rejects attribution. The acquisition requires
one serialized compiler worker per process and an exclusive fresh output path;
the observer does not promise concurrent same-path logging. Reject observer
output-failure stderr, require one complete parent for every successful worker
job and one contained backend child for every LLVM parent, and retain all rows.

The compilation session continues to own the transaction lock, LLJIT, stubs and
resource trackers. The observer borrows no compiler data after return and does
not alter publication or rollback. Its output occurs after its last measured
phase; the outer worker includes output overhead. Output errors invalidate
diagnostics and never turn a failed compilation into success.

Use fresh products, complete-static-checking fixtures, native owner tests and
six serialized ordinary-source public-read processes. Validate every response,
exact first health, normal shutdown, pinned inputs/products/dependencies and
phase nesting before publishing cost attribution. Instrumented latencies are
not comparative scores. The old scored failures remain unresolved until a
controlled uninstrumented acquisition explains or remedies them. Rust is unchanged.
