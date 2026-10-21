# Native direct-call publication and resolution

Date: 2026-10-14. Status: implemented and verified by scoped product/workload gates.

The ordinary Blog diagnostic records 1,964 target-plan admission rejects.
Source inspection confirms that the native helper bounds-checks and materializes
the instruction's logical target before consulting its authenticated DirectSite.
External symbols are not component frame indices. Native execution also reads
the site without crossing its lazy publication gate. The measured rejects are
not yet individually attributed to these two conditions.

[.NET MethodDesc](https://github.com/dotnet/runtime/blob/main/docs/design/coreclr/botr/method-descriptor.md)
separates stable method identity from lazily allocated execution entry state.
This is a historical mechanism reference, not performance evidence. Apply that
separation at VJ's existing boundary: authenticate the current checked instruction,
publish its immutable semantic site on demand, then materialize the resolved
component target. Do not eagerly prepare all callees at caller admission.

## Invariants and acceptance

- The running frame retains the exact checked generation and body. Native input
  must name its current CALL_DIRECT instruction and that instruction's logical
  target. Only the published site's resolved target indexes component plans.
- Publication uses the existing per-caller mutex and acquire/release mask. It
  completes before any consumer reads site fields; there is no in-place native
  capability mutation, new cache, runtime handle or background root owner.
- Target plans are demanded only when the call is reached. Metadata allocation
  exceptions propagate through the existing native exception boundary. Failed
  admission falls back at the uncommitted call cursor; no callee effect executes
  before authentication and no committed caller prefix is replayed.
- Async, managed activation, borrowed-call proofs, GC exclusion during a borrow,
  cancellation and shutdown retain their current contracts. No artifact schema
  or emitted ABI changes are needed: emitted input is still the body target.
- Verify source calls after promotion, lazy catalog publication, committed
  globals followed by unsupported scalar continuation, cross-package Blog
  health/posts bodies and database effects, artifact execution, and shutdown.
  Run Fast/Safe product tests, owner/compiler gates and Blog correctness gates.
  Reacquire an ordinary diagnostic before attributing improvement. All Node
  ratios and full performance acceptance remain unknown.

This runtime-core correction benefits backend/automation calls and gives agents
one authenticated resolution order. Complexity is bounded to the existing call
boundary. It does not solve source-only Managed classification: immutable
generation-owned promotion metadata needs a separate design and verification.

## Managed activation attribution

The resolution-only product diagnostic retains six direct handoffs in the
converted counter. All six now reach Managed dispatch and fail reason ten.
Inspection identifies a separate admission error: `enter_call_impl` receives
the direct target in its optional `indirect_target` argument. That branch
requires an IndirectCall boundary, while the helper publishes ManagedCall.
It therefore rejects every intended direct managed activation.

Remove the indirect argument for a direct call. The existing direct branch
authenticates the pending site, resolved target object and checked body before
transferring arguments. Preserve the indirect branch for genuine indirect calls.
No new entry path, authority bypass or borrowed proof is needed. Successful
entry returns CallActivation and the same scheduler advances its deepest owned
frame. Test the committed-global/conversion counter and require actual native
managed activations in diagnostics rather than presence of a descriptor. Repeat
the representative Blog oracle and retain both diagnostic generations.

## Verified scope

Fast/Safe product tests, compiler/product-owner gates, middleware and complete
Blog GA pass. C++ review finds no scoped issues; clang-tidy/cppcheck are
unavailable. The conversion counter publishes its previously absent site on
first promoted use and completes six owned managed activations with zero direct
fallbacks, while twelve unsupported scalar continuations preserve global commits.

The new ordinary Blog diagnostic validates 65 responses, complete health/post
bodies, required headers, unchanged logical database and SIGTERM exit zero.
It retains 13,879 native runs, records 5,160 managed frame activations, and
reduces direct fallbacks from the historical 5,206 to 46. Reason-two rejects
are absent. Both fixes were acquired together, so their separate shares are
not claimed. NativeSynchronous dispatch remains zero: this is a successful
owned-frame entry, not proof of borrowed native completion or performance parity.
Instrumented overlapping CPU times are excluded from acceptance scores.

Five separate source-cold and five explicit artifact startup rounds pass with
fresh identities. Internal listener medians are 46.977 ms and 11.336 ms,
respectively, with sample standard deviations 1.234 ms and 0.530 ms. These
internal phases do not establish full application-ready or first-response
acceptance. No Node comparisons were run; all independent acceptance gaps stay
open. Evidence is under `docs/plan/evidence/native-call-resolution-*`.
