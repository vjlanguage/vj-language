# Blog application diagnostic equivalence qualification

Current evidence root: `docs/plan/evidence/blog-equivalence-20261019T065257Z`. This acquisition uses the existing qualified VJ Fast/Safe products and the ordinary source application path. No performance comparison, VJ product build, release, commit or push was performed.

## Current results

| Population | Fast | Safe |
|---|---|---|
| Blog diagnostic requests per runtime | 72 matched; zero differences | 72 matched; zero differences |
| Current registered Blog route patterns | All 42 covered by validated requests on each runtime | All 42 covered by validated requests on each runtime |
| Express HTTP requests per runtime after shared transport extraction | 53 matched; zero differences | 53 matched; zero differences |
| Current migration/API process exits | Five clean exits including Express pair | Five clean exits including Express pair |

The current population totals 250 matching pairs / 500 response records. Each Blog step compares the full validated canonical response and required headers, complete logical application tables, and runtime file inventory. Uploads bind response metadata to database rows and actual bytes; deletion proves file removal. Authentication verifies signatures and claims before normalizing access tokens, preserves refresh-token hashes and family relationships, and checks rotation/replay/logout effects. Generated timestamps must satisfy declared UTC windows; fixed seed/workload dates remain literal.

The 64 MiB plus one-byte body-limit request sends all bytes through the ordinary product path on a persistent connection. Its retained content-addressed input is shared between the two runtimes within each acquisition. Both return the exact transport rejection and physically close the socket. This is a correctness boundary test, not a throughput or startup measurement.

The final Node suite has 69 passing tests, with no failures/skips/cancellations. Ten adversarial Python oracle tests pass, including JWT reuse/tampering, unknown timestamps, unexpected data-directory files, orphan media files, refresh-family/link constraints, large-input target preservation and prelaunch failure ownership. Scoped JavaScript and Python reviews report no remaining findings in their final deltas.

## Confirmed causes and implemented decisions

The initial Node process could not start from the same migrated seed because it did not create content/media directories. The reference now owns directory preparation, and its application test starts with only the data directory.

After that repair, the 71-case baseline had 48 matching pairs and 23 differing case records. These are not 23 independent bugs: later complete-state mismatches descend from one missed refresh-family revocation. The owning changes are:

- Reuse one identity-coding transport middleware in both Node reference applications.
- Collect the declared bounded raw body before API policy admission; decode strict application JSON after policies and let business handlers own malformed-body errors. Multipart consumes the same raw buffer through Busboy, replacing the alternate request pipe.
- Use explicit case-sensitive/strict route registration with one path owner for HEAD, method errors and misses; retain normal Express business dispatch.
- Apply request/correlation identity, configured/development origins, CORS/preflight, production security and rate policies before business errors.
- Move refresh rotation, replay-family revocation and inactive-user checks into one exclusive writer transaction. Remove the active-token precheck that bypassed replay handling; verify concurrent refresh replacement/revocation.

The new checker's first large-input implementation accidentally reused the HTTP path variable for an evidence filename. That oversized case is explicitly invalidated in `expanded-fast-invalidation.json`. Its earlier pass is not current acceptance. The fixed code retains bytes inside the unique acquisition, preserves the HTTP target, and rehashes them at completion. The complete 72-case population was then reacquired on both products. All initial failures, intermediate results and the invalidation remain retained.

## Remaining goal boundary

Covering all 42 currently registered route patterns does not cover all possible input/error/state combinations or establish complete Blog acceptance. Background publication parity and actual pending database/file/computation cancellation plus shutdown equivalence are still open. Current signal exits establish clean ordinary shutdown only. Independent Node cancellation tests and the prior VJ correctness gate are not a substitute for that complete paired workload.

G1-G5 remain accepted within the existing declared VJ macOS/arm64 contract; zero additional final goal conditions are closed. Source-cold, artifact-start, baseline, promoted, optional AOT and steady-state acquisitions remain separate and unmeasured here. All six performance absolute values and Node ratios remain unknown. The generic diagnostic report's remaining-mismatch category does not assert that the final fixed 72-case set still contains a mismatch; it records the broader qualification boundary.
