# C++ WAL Equivalent Application Comparison

Status: next-stage design; no measurements or comparator changes are claimed.

## Product prerequisites

Use the five newly retained ReleaseFast C++ products from the product-profile
stage. Each passed ordinary-source and storage-profile qualification. Keep their
files immutable. Explicit WAL runs use the normal leading
`--sqlite-profile=wal-full-local` option; disclose that plain auto/default still
selects RollbackFull. These results cannot qualify a future default policy.

## Comparator ownership

Current Node Express source opens a direct database, or a worker pool plus a
separate authentication database. Its worker source opens SQLite without an
explicit storage contract. Before comparison, give the normal Node application
one validated storage configuration and apply WAL + FULL, 100 ms busy timeout
and 1,000-page automatic checkpoint configuration to every connection it opens.
Read back and retain effective settings; failed setup rejects startup. Preserve
the existing worker count, response/transaction behavior and shutdown contract.
Do not change authentication or query work to force a favorable result.

The Node application must settle accepted jobs and close both worker and
authentication connections, with operational close failures visible. Test
configuration propagation and normal persisted state before acquisition.
The Python component validator is not the Node performance comparator; use the
pinned Node 24.21.0/SQLite 3.53.4 product and prove those identities again.

## Measurement and evidence

Create a fresh workload/provenance stage. Separate immutable C++ compiled-input
identity from the changed Node application and harness inputs; no old source
manifest may silently bless new comparator code. Verify each retained C++
product hash and all compiled inputs, and freeze the new comparison inputs.
Preserve the sealed DELETE matrices and journals.

First qualify the same fixed VJBlog dataset and full response/persistence/lifecycle
contracts under WAL for both applications. Acquire cold-source startup, long
public reads and persisted category edits for all five strategies, retaining all
ten alternating pairs per cohort at the existing concurrency and request counts.
Disable diagnostic observers and reusable compilation artifacts for the cold
source comparison. No result may be dropped for p95 failure or long elapsed time.

Independently replay status/body/header validity, persisted data, shutdown and
resource windows, identities, absolute measurements, ranges and paired ratios.
Inspect per-round p95 as well as medians; a single unresolved gate failure
remains visible. Publish one new generation table after terminal acquisition and
replay. Compare only equivalent WAL profiles; older DELETE results remain their
own evidence and cannot establish a causal speedup. If waiting persists, obtain
request/job-correlated ownership evidence before selecting the next redesign.
