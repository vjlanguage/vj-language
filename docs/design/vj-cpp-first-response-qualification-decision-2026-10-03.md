# C++ First Qualified Response Measurement Owner

Status: implemented and independently qualified on five unchanged C++ products: 38 passed tests, 100 exact first-response proofs, 100,000 valid follow-on responses, 100 normal exits and twenty passed startup gates. This is a measurement-owner correction and scoped acceptance evidence, not an engine speed improvement. No C++ product, language rule, Rust or Cargo change is selected.

## Root cause

The readiness loop accepts HTTP 200 and top-level JSON status=ok. Populated fixture headers and complete health predicates are checked later on another request. Therefore the current first-ready wall time and CPU snapshots do not establish the first fully qualified response. A later response cannot validate an earlier boundary. Existing sealed evidence remains immutable and is interpreted at its actual predicate scope.

## Contract and data flow

The readiness owner must distinguish retryable connection failures or incomplete readiness from an invalid successful fixture response. A complete response satisfying the preliminary predicate is checked against the existing status, header and body oracle before readiness returns. An invalid successful response fails acquisition immediately; it is not retried until a different response happens to qualify. The successful response's status, raw headers, body, latency and explicit contract identifier are retained in the row. Capture response completion in the HTTP callback before promise continuation and client-side qualification. Publish that completion as the first-response wall boundary only after the same response qualifies. Retain the separate qualification-completion time. CPU observation follows qualification; its response-to-query lag remains explicit and is not subtracted.

The migration-only workload retains its explicit predicate contract. It must not claim populated-fixture qualification. This distinction is workload metadata, not an alternate product execution path. Application launch remains ordinary vj run or the equivalent Node command, with complete static checking and no source-cache reuse.

## Lifetime and failures

The HTTP request owns its response until it completes; the readiness result then owns an immutable copy of the evidence. Transport failures remain retryable up to the existing deadline. Fixture failures propagate through the acquisition owner, which retains diagnostics, closes agents, and stops the child. No partial paired scores are admitted.

## Validation and acquisition

Qualify the exact helper used by readiness with complete health, missing/duplicate/wrong headers, incomplete health predicates and non-ready bodies. Review the actual loop ordering and failure propagation. After the preceding live cohort and independent replay become terminal, retain its exact source and seal it before modifying benchmark inputs.

Acquire a fresh startup-focused cohort on the unchanged five products: ten alternating VJ/Node pairs per policy, all nineteen populated public routes, concurrency sixteen and one thousand subsequent validated responses per process. This is a real application startup comparison, not a microbenchmark. Only first-qualified and all-routes-ready wall/CPU metrics qualify startup acceptance. Its short post-ready load does not qualify sustained throughput, request CPU or long-load peak RSS, and cannot replace the separately disclosed 120,000-response cohort. Revalidate raw first-response proofs and reproduce startup paired statistics independently. Record request/query lag and all generation identities.

## Scope

Fixing this measurement owner is required for trustworthy performance conclusions; it is not a VJ speed improvement. The old 75 ms generic-IR observation is historical: current ordinary C++ execution already consumes the checked graph through direct typed CFG lowering. Further compiler rewrites require current removable-cost evidence and must preserve complete checking.
