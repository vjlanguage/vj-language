# Mainstream representative baseline

Date: 2026-10-09
Status: Acquisition preparation; no new performance result.

## Objective and scope

Retain the full mainstream-language goal. Establish equivalent ordinary-product evidence for backend services and automation before selecting the next architecture replacement. C++ is the current implementation scope; Rust is unchanged. Complete transitive static checking precedes user-visible effects.

## Current-state audit

The working tree was clean at entry. The October 5 retirement record supersedes the October 2 legacy-default source snapshot. Current build options select cpp-native-baseline by default. No zig-out product directory is present, so fresh build provenance and binary identities are required. The previous mixed-workload completion report exists, but its linked raw acquisition directory is absent from this checkout. Its recorded results remain historical; they cannot qualify the new generation.

## Workload matrix

| Workload | Candidate | Evidence status | Next action |
| --- | --- | --- | --- |
| HTTP JSON aggregation | Existing VJ/Node telemetry applications | Current ratios unknown | Validate complete response/error contract, then acquire sustained paired measurements |
| Database backend | Existing VJBlog mixed application | Historical scoped acceptance only | Reacquire exact-generation regression after baseline qualification |
| Automation CLI | File-based data transformation | Contract and implementation not yet selected | Select representative public-API task with equivalent input, output, errors, and cleanup |

## Acquisition boundaries

Measure no-valid-artifact source launch separately from verified artifact launch. Filesystem page-cache state is a separate disclosure; removing an application artifact does not prove cold pages. Record launch-to-first-valid-response outside report-writing I/O. Independent application-ready instrumentation must be symmetric and excluded from scored uninstrumented comparisons unless a validated product-neutral boundary is available.

Qualify status, decoded body, required headers, invalid inputs, and termination before counting responses. Freeze application/data/concurrency before scores. Run at least ten paired rounds, alternate order, publish every absolute value, range, and paired ratio. Time, CPU per valid result, and peak RSS must independently remain within 2x Node; throughput must independently remain at least 0.5x. No advantage offsets a failure.

The existing telemetry diagnostic driver hardcodes an obsolete October 3 five-policy product prefix. It is historical diagnostic infrastructure, not a valid current-generation acceptance entry. Do not recreate that prefix or fabricate five build records to bypass admission. Establish a current-generation acquisition owner before measuring.

## Decision discipline

Select architecture changes only after measured costs explain a failing metric. Study official mature implementation mechanisms for that confirmed owner, document invariants and alternatives, implement, verify correctness, and remeasure. Application simplification and benchmark-specific runtime paths are forbidden. Backend and automation utility, agent verification cost, and core/library/package placement must be recorded for functional changes.

## Storage acceptance

Follow [the experiment storage lifecycle](../design/vj-experiment-storage-lifecycle-2026-10-09.md). The replacement acquisition owner must use bounded/streamed raw records, record a storage budget, and close both successful and failed experiments. End-of-experiment acceptance includes verified lossless evidence retention, process retirement, explicit product lease release, generated-prefix cleanup, and measured bytes recovered. This is pending implementation; no automatic cleanup is claimed for the currently running build.

## Current-generation telemetry qualification

The fresh native-baseline ReleaseFast product (SHA-256 `5fa4779e215356d479e42800c61db2eb2324614d7c28a4d9cf85ed19c35471ad`) and ordinary Node v24.14.1 application each passed all 26 fixed contract cases. Both exited normally with owned process groups retired. Build-source pins and application/collector/Node identities were unchanged. This is correctness qualification only; startup, sustained throughput, p95, CPU, and RSS ratios remain unknown.

The current qualifier retains complete requests/responses in a verified compressed record: 123,345 original bytes became 4,669 bytes. Source identity metadata was losslessly reduced from 11,719,434 bytes to 4,055,810 bytes; archive and restored-byte identities plus the extraction command are retained. A failed earlier collector round-trip check is archived separately and is not a product failure or performance score.

Request deadlines, incomplete response retention, bounded drained logs, controlled cancellation, and process-group retirement were reviewed. The slow-response deadline boundary was checked separately. Full experiment closeout and product-prefix deletion remain pending; the product is still leased for sustained qualification.

## Short-load cost diagnostic and next owner

An uninstrumented 10,000-request pair at concurrency 16 exposed CPU 4.1167x and p95 4.2419x Node, with throughput 0.2373x. First-valid-health startup was 0.5057x and RSS 0.1610x. These are single short-load diagnostics, not sustained acceptance or independently measured listen readiness. Exact values and authenticated source generations are retained in `telemetry-short-load-summary.json` and the compressed acquisitions. Sustained ratios remain unknown.

Separate sample and execution-census acquisitions locate repeated compiled-to-runtime invocation, frame preparation and ABI dispatch. The census records 6,503,471 managed call-boundary attempts over load/startup/qualification, including repeated string wrapper chains. This is structural evidence; overlapping sample stacks and timed diagnostic scopes do not establish an exclusive causal fraction of the Node-relative difference.

[The checked call boundary investigation](../design/vj-checked-call-boundary-investigation-2026-10-09.md) compares bounded checked-CFG inlining, admitted native call/frame ABI, and library aliases against mature implementations. The next implementation candidate is a generic checked transformation with copy/root/error semantics preserved, after inspecting its exact input tables. Do not restore the old generic IR optimizer or special-case module/function names. Full sustained acquisition and experiment closeout remain required.

## Transparent host-delegate candidate

The generic checked table transformation is implemented in the source/artifact publication owner, with full admission before and after changes. It has no module-name selector. Fresh product `8116f9710336339f0cee7da5459edcdd815edfa892febbdf9ac4d60f920c8678` passed guarded build, complete checked frontend regression, sanitizer structural tests, both source/artifact 26-case telemetry qualifications, and focused predecessor/candidate Unicode/first-class/error differentials. The 512-frame guard remains a physical resource limit; eliminating frames intentionally changes resource-exhaustion timing.

Evidence: `evidence/checked-forwarding-candidate-1791514984731894000/`. Instrumented boundary attempts fell 76.6%, but candidate short-load CPU remains 3.33x Node and throughput 0.2793x. These remain diagnostic observations, not sustained acceptance or an established multi-round causal gain. Investigate residual costs and complete repeated ordinary-product controls before accepting the optimization or releasing predecessor/candidate product leases.
