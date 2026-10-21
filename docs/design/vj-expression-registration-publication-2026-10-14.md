# Expression identity registration and semantic publication

Date: 2026-10-14. Status: implemented; scoped gates pass; five-round attribution retained.

The current VJ Blog source-cold cohort has dependency admission median 18.250 ms.
The current 1 ms profiler includes six publication samples. Source inspection
confirms that ordinary and contextual checking publish a complete provisional
fact/structure before recursion, then refresh it after checking. The initial
copy cannot authenticate a completed type, call arguments, captures or conversion.
Stable visit identity is needed before recursion; provisional payload copying is
not needed for that identity.

## Comparison and decision

[Rust HIR](https://rustc-dev-guide.rust-lang.org/hir.html) uses an owner and local
identity for nodes. [LLVM's control-flow tutorial](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/LangImpl05.html)
creates branch block identities before filling their instructions. These are
mechanism comparisons, not claims of equivalent compiler coverage. Separate
VJ's identity allocation from publication of completed semantic payloads in the
same body owner. Do not create a second cache, body format or compiler pipeline.

Keeping a provisional fact flag would still copy payloads and preserve two
semantic states for consumers. Register only expression identity/order and an
empty structure slot before checking. Publish the completed fact and structure
after checking into that slot; retain contextual refresh when a later accepted
use adds conversion evidence.

## Invariants and boundaries

- Registration preserves first-visit preorder and allocates the matching
  expression-order and structure positions together. Repeated registration
  returns the same body-local position. Global initializer root IDs continue
  indexing both tables at the same position.
- Registration creates no fact storage, roots, captures, conversion vectors or
  literal/name strings. Its structure is incomplete and cannot authorize execution.
- Completed publication fills the registered slot. Publisher-only paths also
  register identity before filling it, retaining their existing coverage.
- Final facts may be recorded in completion order. Sealing must continue to
  translate expression identities using its existing maps rather than infer
  fact order from source preorder.
- Contextual refresh remains indexed and preserves accepted call/conversion
  decisions. No type policy, checking schedule or uncalled-body gate changes.
- The source owner is the only writer, before admission. No vector reference
  survives recursive checking; only a stable position is retained. Rechecking
  replaces the summary/storage as before, and source generations pin pointers.
- Failed/abandoned checks can leave identity slots incomplete. They receive no
  executable authority; typed sealing rejects missing facts/incomplete structures.
  Allocation failure follows existing admission failure handling. No new rollback
  protocol, concurrent writer, runtime fallback or host effect is introduced.

## Acceptance and migration

Replace both pre-check full publications with identity registration, preserving
both post-check publications. Fill the first completed structure at its stable
position instead of appending it. Remove provisional copying from those paths;
do not retain a selector for it.

Test stable preorder IDs across duplicate registration, no provisional fact
storage, and seal rejection of incomplete registration. Run both component
configurations, compiler owner/conversion contracts, captured HTTP middleware,
global conversion plus forward inference, and complete Blog GA. Reacquire
VJ-only startup only after compilation finishes. Keep source generation and
all failures separate; no Node comparison is eligible yet.

This compiler-core change benefits backend/automation startup and gives agents
one explicit identity/publication contract. It removes redundant snapshots at
the cost of a small registration method in the existing owner. Expected effects
are fewer provisional allocations/copies; quantitative benefit remains unknown.

## Verified checkpoint

ReleaseFast/ReleaseSafe component, compiler owner, middleware, combined global
conversion/forward inference and complete Blog GA gates pass. Scoped C++ review
found no issues; static analyzers were unavailable. The current five-round
dependency admission median is 16.628 ms (15.884–16.803; sample SD 0.379 ms),
versus historical 18.250 ms. Sequential cohorts support a lower observed median,
not a controlled causal speedup or Node-class acceptance. See the continuation
record for full source/artifact identities, values and remaining gaps.
