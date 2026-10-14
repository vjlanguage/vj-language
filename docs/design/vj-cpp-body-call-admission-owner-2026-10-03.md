# C++ checked body and call admission owner

Date: 2026-10-03. Status: shared C++ admission implemented and reviewed; scoped red/green tests pass; complete build/source qualification passes; performance unmeasured. C++ only; Rust/Cargo remain unchanged.

## Root finding

Initial program admission validates cross-function direct/indirect calls, function/host identities and global operations. Lazy body installation performs function-local validation and checks its registered signature, then publishes the body without the same cross-program validation. Runtime checks currently catch some invalid calls later. Therefore admission proofs cannot safely replace runtime checks until every body publication shares the same validation owner.

## Boundary and invariants

Extract the existing cross-program body validation into one internal function accepting an immutable program table and a fully copied candidate Function. Eager admission and lazy installation both invoke it. All target signatures, globals, function identities and call arguments resolve against that program; no source-name lookup or alternate execution path is added. Parameter slots remain unique. Candidate captures match local types and avoid parameter collisions; closure constructors match already registered target layouts without mutating those targets.

Lazy installation is transactional: copy, local validation, exact registered-signature comparison, inherited capture/closure ownership, cross-program validation, then privately construct the new execution owner, preserve its registered completion-type identity, and publish through statically verified nonthrowing move assignment. Any failure leaves the declaration unmaterialized and retryable. The program function table is not resized; the serialized owner remains responsible for publication and execution. Validation may allocate and reports failure without publishing partial state.

The extracted rules preserve existing eager diagnostics and policy. Dynamic callable identities, runtime values, host results, task state and roots retain execution checks. This stage does not remove runtime signature checks, claim a call plan is complete, or make lazy checking an exception to complete static source checking. The body materializer remains checked-program executable admission after source semantics have already been validated.

## Migration and acceptance

1. Add an assertion-active test showing malformed lazy direct targets, argument count and scalar type are rejected at installation, including successful retry with a valid body.
2. Reproduce failure before production refactoring.
3. Extract the existing eager cross-program rules; invoke before lazy publication.
4. Run the typed component, existing lazy/direct/indirect/async/closure tests and frontend checks, then require C++ review.
5. Rebuild and qualify each flagged product. Fresh equivalent performance comparisons are required for this production generation; prior scores remain historical until qualification. No startup or runtime gain is predicted from this correctness refactoring.

The existing eager capture-layout registration precedes shared validation. Lazy installation may consume an established layout; creating new cross-function capture declarations through that installation API is not introduced. Complete captured-body API coverage and full action-ABI/call-plan integration remain separately audited obligations. Only after one body admission owner proves immutable call signatures may the following stage measure and replace repeated runtime proof checks.

## Verified implementation checkpoint

The four malformed lazy candidates cover direct argument count, scalar argument type, function-target identity and missing registered closure layout. Installation rejects each before publication. Execution then confirms the declaration is still unmaterialized; a valid retry installs and returns Int(7). Before the owner refactoring, the first installation assertion aborted.

Review found a second publication defect: replacing TypedSlotFunction reset its registered result_type_index to zero. Extending the existing nested async fixture with a lazily materialized leaf reproduced failure across actual await settlement. The corrected candidate preserves the registered identity; eager and lazy variants return Int(99), with exactly one lazy materialization. This is a correctness result, not a CPU saving.

Two independently retained red failures and subsequent green typed-component runs establish the scoped corrections. Review approves the final publication transaction. The final Debug typed suite passes 58/58 with assertions enabled. The assertion-active frontend, all five ReleaseFast products, fifteen route smoke checks and 155 ordinary-source gates also pass. Qualification is retained in `zig-out/performance/cpp-body-call-admission-owner-2026-10-03`. No current-generation comparative result is claimed until qualification and equivalent measurements complete.

[Archived regression, review, source snapshots, identities and qualification logs](../plan/evidence/cpp-body-call-admission-owner-2026-10-03/README.md). Fresh equivalent comparisons are the next active step.

## Partial current-generation performance acquisition

The native-baseline 19-path public-read acquisition has completed ten alternating VJ/Node pairs and 2,400,000 valid responses, with all bodies/headers, equivalence and graceful child exits checked. Every individual paired metric and paired-median/interval gate meets the initial two-times threshold. Four read policies and all persisted-mutation policies are still running or pending; no whole-sweep acceptance is claimed.

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.481500 (39.109875–46.109375) | 60.540770 (58.835709–117.304709) | 0.678152 [0.646672, 0.741334] |
| All sampled routes ready, ms | 50.336167 (44.571792–57.956833) | 68.614271 (66.721125–125.659542) | 0.677815 [0.652895, 0.739164] |
| Throughput, responses/s | 20506.477959 (19302.544251–21706.321252) | 16624.400910 (16422.797157–16777.482228) | 1.231744 [1.215424, 1.242280] |
| p95, ms | 1.552354 (1.520292–1.575083) | 1.696105 (1.680583–1.718583) | 0.914408 [0.906220, 0.922118] |
| CPU per valid response, ms | 0.065542 (0.061917–0.067833) | 0.061958 (0.061417–0.062667) | 1.060689 [1.050788, 1.071483] |
| End RSS, bytes | 85073920.000000 (84312064.000000–85852160.000000) | 114581504.000000 (114163712.000000–114933760.000000) | 0.742547 [0.737304, 0.747638] |

Intervals use 10,000 seeded paired-median bootstrap draws; startup means a fresh process without a valid VJ source artifact, not OS cache purging. Concurrency 16 is a closed-loop load, and end RSS is not peak memory. Node startup includes an observed 117.305 ms first-response outlier; all rounds are retained. Independent medians must not be divided to reproduce paired ratios.

These scores qualify this native policy against Node on this read contract. They do not measure an old/new effect of the correctness refactoring, and no performance gain from that refactoring is claimed. Full AOT coverage, artifact startup, broader semantics/workloads/platforms and complete five-policy results remain open.

## Completed generation qualification

The final five-policy read and persisted-mutation comparison validates 13,000,000 responses and 200 graceful child exits. All 600 individual paired metric gates and 60 median/interval gates pass for the disclosed workloads. Frozen sources/products/resources match. No controlled refactoring speedup is claimed. [Complete absolute values, uncertainty, commands and remaining architecture gates](vj-cpp-body-call-admission-five-policy-results-2026-10-03.md).
