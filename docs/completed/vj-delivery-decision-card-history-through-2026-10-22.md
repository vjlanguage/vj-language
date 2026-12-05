# Historical metrics board snapshot

This is historical context, superseded by the current metrics board. None of the
statements below establish current producer, correctness, performance or release
acceptance. The original dated content follows.

# VJ delivery decision card

**RED: known upload-cancellation defect; new Node comparison admission suspended.** See [current evidence](CURRENT.md) (unavailable).

| Indicator | Current |
|---|---|
| VJ upload cancellation | Two cases leave an orphan file despite database rollback |
| Node baseline controls | Two cases remove the owned file after rollback |
| Required checked async cleanup | Defer fixture rejected before effects; missing CFG/runtime support |
| Runtime fix | Not implemented |
| Comparison admission | Suspended; historical passed gate cannot override current revocation |
| Prior positive API/worker/drain populations | Retained historical evidence, not complete correctness acceptance |
| Final goal conditions newly closed | Zero |
| Performance | Six absolute values and ratios unknown |
| Goal | Active and incomplete |

Next: implement general joined cleanup in the unified checked runtime, validate the real counterexample and late-commit case, then requalify before restoring comparison admission. No completion percentage or effort estimate is inferred.
