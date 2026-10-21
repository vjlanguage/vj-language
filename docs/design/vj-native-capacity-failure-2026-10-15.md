# Native code allocation failure boundary

Status: Implemented and scoped verified. Full replacement correctness and performance acceptance remain incomplete.

## Root cause and placement

Direct native admission converts AsmJit statuses, including its explicit
OutOfMemory, into error strings. Baseline/optimizing/image initialization and
encoding do the same. The coordinator therefore settles these failures as
structural rejection instead of using its existing allocation retry outcome.
Label creation can also report an original failure through an error handler
before later encoding reports an invalid label.

This is runtime-core availability for backend and automation services. One typed
boundary makes failures easier to verify and repair without a new language API,
selector, package adapter or separate runtime.

## Design comparison and invariants

Convert only AsmJit's explicit OutOfMemory status to the existing bad_alloc
contract, without constructing diagnostic strings. Preserve structural/native
qualification errors as ordinary rejection. Do not guess retry policy from text.
A single internal status helper serves encoding, CodeHolder initialization,
flatten/fixup/copy, direct executable allocation/write and serialized admission.

Attach a local ErrorHandler to the native assembler before attaching it to its
CodeHolder, and check attachment. The handler records first structural rejection
or immediately propagates OOM, including label paths that do not return an Error.
It outlives the assembler and borrows the caller's error string; it does not
attach a dangling callback to the longer-lived CodeHolder. AsmJit's official
[error-handling contract](https://asmjit.com/) supports throwing handlers; the
vendored error_handler.h documents transactional encoding and safe unwinding.
This follows the existing C++ allocation/fallback contract rather than adding
another compiler-result type that every tier must translate separately.

All native construction remains private until complete executable allocation,
relocation, protected copy, unwind metadata and entry publication. Existing RAII
allocation ownership rolls back partial mappings. Generated code, canonical
slots/cursor, checked identities, GC roots, host effects and shutdown are
unchanged. Failure classification performs no user effects. Structural/no-profit
rejection remains terminal; OOM reaches existing baseline/JIT/trace/AOT recovery.
No new locks or worker lifetime are introduced.

## Verification and limits

Use always-active tests to check Ok, OOM and structural status distinctions.
Exercise a real AsmJit emitter's report_error callback with the installed handler
and verify OOM throws while structural error remains a returned rejection.
Retain existing worker/catalog/emitter allocation sweeps and private-publication,
retirement, terminal suppression and fallback tests. This tests deterministic
status injection, not actual operating-system exhaustion or a benchmark selector.
Do not exhaust host memory or infer coverage of every OS mapping error.

Run Fast/Safe product, guarded build and ordinary owner/compiler-owner/middleware/
Blog GA checks. Reacquire current multi-round Blog and separate source/artifact
startup plus the long GC-policy workload with exact producer identities. The
source audit identifies every current AsmJit status boundary; operating-system
resource failures mapped to other statuses and deferred-body recovery remain
unverified. Full correctness and independent performance acceptance remain
incomplete; no new Node comparisons.

## Acquired evidence

Evidence: `docs/plan/evidence/native-capacity-error-20261014T161714Z/`. Legacy
status classification was extracted into the shared helper without OOM typing
for the red test; that exact stage is retained. The always-active regression
failed typed OOM classification. Final Fast/Safe verify status/callback semantics,
prior diagnostic retention and existing worker/AOT allocation recovery, fallback,
image and retirement checks. Guarded build, final-binary owner/compiler-owner/
middleware and full Blog GA pass. Scoped C++ review found no unresolved findings;
static analyzers unavailable. New five-round Blog, long GC-policy and independent
source/artifact startup acquisitions authenticate the final GA-produced binary,
separately from the pre-GA build. Actual OS exhaustion is not claimed.
