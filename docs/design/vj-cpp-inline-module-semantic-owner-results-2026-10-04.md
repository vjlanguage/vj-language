# C++ lexical declaration owner results

## Implemented boundary

The C++ frontend now retains a canonical declaration catalogue and lexical
namespace scopes through collection, signature resolution, complete body
checking, and checked-source admission. Function overloads retain individual
declaration identities and body scopes. Qualified lookup and call/activity
selection apply private/public accessibility per declaration. The former
flattened module registration, independent nested registration, and shallow
signature repair paths were removed. Rust/Cargo code was not changed.

## Qualified evidence

Evidence directory: `docs/plan/evidence/cpp-lexical-module-products-2026-10-04/`.

| Gate | Evidence | Result |
| --- | --- | --- |
| Four frontend syntax commands | commands.json | Passed |
| Five actual ReleaseFast product builds | commands.json and five build identities | Passed |
| Seven positive ordinary source cases per strategy | commands.json | 35 passed |
| Five rejection-before-effects cases per strategy | commands.json and logs | 25 passed |
| Release and ASan/UBSan component tests | component-authentication.json | Eight prior executions authenticated for unchanged compiler sources |
| Source hashes and inventory | source-after.json | Unchanged |
| Rust/Cargo source files | source-after.json and source pin lists | 3,429 unchanged |
| Retained C++ source archive | source-archive-authentication.json | 7,093 files verified |
| Command retirement | Per-command ownership receipts | All completed commands reaped; process groups exited |

Positive fixtures cover imported and inline nominal types, enum payloads,
qualified methods, forward references, lexical shadowing, function values,
integer/boolean overloads, mixed-visibility declaration orders, database writes,
and recursive JSON execution. The JSON CLI fixture verifies successful execution,
not main return-value propagation. Negative fixtures cover top-level and inline
uncalled invalid functions, private scoped access, and private overload calls in
both declaration orders. Qualified overload negatives require the expected
argument/overload diagnostic as well as no effect marker.

## Retained failures and corrections

The prior module-owner capture rejected a receiverless struct method correctly.
A subsequent scoped fixture used unsupported qualified record-literal syntax.
Both failures and original fixtures remain in their acquisition directories.
The final fixture constructs the same record through a module factory and calls
the method externally with an explicit receiver. No business assertion was
removed. Source review also found public-head/private-tail overload exposure;
individual candidate visibility checking and both declaration-order regressions
now qualify that correction.

## Remaining boundaries

This is fixed-fixture source admission evidence. Restricted visibility modes,
all imported/re-exported fallback identities, retained-session rollback, untyped
qualified callback contextual inference, full platform/release coverage, and
complete product cutover remain unqualified. This gate does not establish a
performance improvement or whole-language correctness.

## Performance acquisition

`cpp-lexical-module-node-retained-2026-10-04` is prepared for ten paired cohorts: full public
reads and persisted category edits for each of the five actual product flags.
Each cohort uses ten VJ/Node pairs at concurrency 16, ordinary cache-cold source
startup, fixed response/data contracts, and the equivalent rollback-full SQLite
profile. Sources, actual product identities, comparator, fixture migrator, and
resource observer are pinned. The migrator is outside measured application
startup and is explicitly identified as a preexisting fixture provisioner.

The initial acquisition was withdrawn during its first cohort after review found
missing final-database retention and incomplete helper guards. Its owner was
terminated and reaped, and its process group exited. No performance result is
accepted from that capture. The revised driver preserves roots under the evidence
directory, disables automatic pruning, and revalidates external helpers and LLVM
around every cohort. Current-generation Node startup, throughput, p95,
CPU/response, and memory ratios are unknown. Other SQLite profiles and valid
artifact hot startup require separate evidence. Earlier measurements do not
transfer to this compiler generation.

## Historical provisional acquisition checkpoint

The retained acquisition has completed Native, Typed, Tiered, and Trace public-read
cohorts. Each has ten VJ/Node pairs at 120,000 requests per process run. The
post-acquisition verifier is reviewed but has not run during measurement.
`producer-checkpoint.json` retains absolute medians, paired ratios, ranges and
confidence intervals; these are producer summaries awaiting replay.

The Native public-read producer reports 49.514 ms versus 67.593 ms median time
to first valid health response, and 20,644.970 versus 17,657.186 requests/second.
The median paired ratios are 0.724 for startup, 1.170 for throughput, 0.979 for
p95, 1.131 for CPU/response and 0.426 for peak RSS through load. These values
apply to the fixed 19-route workload and this product generation only. They
do not prove whole-application parity, valid-artifact hot startup, persisted
write performance or completion of the goal. The remaining cohorts were live at this historical checkpoint; all ten have since completed and passed replay.

## Completed current-generation comparison

The retained acquisition completed ten cohorts, 100 alternating VJ/Node pairs and
13 million validated responses. Post-acquisition replay passed, including raw task
CPU and peak memory, deterministic paired statistics, process retirement, and
independent final database reads. The complete absolute values, run ranges,
confidence intervals and individual failures are in
[vj-cpp-lexical-owner-five-strategy-performance-2026-10-04.md](vj-cpp-lexical-owner-five-strategy-performance-2026-10-04.md).

Native, Typed and Trace have no individual threshold failures in this fixed matrix.
Tiered write pair 10 fails throughput and p95; AOT write pairs 3 and 4 fail p95.
Passing median intervals do not qualify those unstable pairs. Native is the next
product integration candidate. C++ effectiveness is established within the fixed
workload scope; this does not justify activating the Rust fallback.

Default routing remains legacy. Full product cutover, broader semantics, artifact
hot startup and the cause of the write-tail failures remain incomplete. No matched
before/after experiment attributes these performance results to this semantic fix.
