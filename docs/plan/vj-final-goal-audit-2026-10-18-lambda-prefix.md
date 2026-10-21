# VJ final-goal audit: lazy lambda environment prefix

Observation: 2026-10-18 Asia/Singapore. Status: RED; full goal active/unproven.
This is a scoped correctness checkpoint, not complete replacement acceptance.

## Producer and reproducibility

Producer SHA-256: `0a972ae6d3e0573f9f640dc2eb7ac0586b317a545fa1f6ec2c2267fd94c535b3`.
Cohort: `docs/plan/evidence/dependency-binding-20261017T173624Z/`.
`prefix-source-v10.json` retains current implementation identities and copied
sources. `prefix-evidence-v10.json` authenticates acquisition records and payloads;
`prefix-final-fast-v10.*` and `prefix-final-safe-v10.*` retain full guarded build
commands and output. `producer-final` retains the exact executable independently
of generated product storage. Earlier failures and intermediate producers remain.

## Verified change

A complete parent could publish MAKE_CLOSURE while its target lambda retained a
parameter-only lazy declaration. The strict capture check then rejected a valid
slot. The compiler now publishes parameters plus all ordered checked capture
indices before executable body lowering; globals retain zero-root holes, and
concrete capture types use the instance's canonical type graph. Materialized
bodies cannot shrink that prefix. Common program admission reconstructs lazy
scalar storage from canonical prefix roots before strict closure validation.
It does not waive bounds, type or constructor consistency checks.

The original deterministic regression moves from failure to partial-link result42.
Forged source/target slots reject; malformed extent, invalid/Void roots and
parameter conflicts reject. Concrete Int/String generic captures and an explicit
global hole pass. The original nested test passes eight publication races in
both build profiles. This finite schedule evidence does not prove all concurrency.
Scoped C++ review has no remaining findings; the supplemental rejection fixture's
missing Void root was corrected with a real global initializer, retaining its
failure record. No implementation owner, runtime selector or eligibility cache
was added. Compiler declaration publication and common admission own this change.

## Current supporting qualification

- Guarded Fast and Safe prelude/product/database/GC/scheduler/cost-profile suites pass.
- Dependency export matrix: 29 CLI acquisitions pass, including transitive source-context changes.
- Import ownership78, initializer30, source authority10 and actual promotion6 checks pass.
- Ordinary Express/Blog source/program/AOT: 240 validated responses; separate diagnostic acquisition240.
- HTTP computation cancellation/shutdown: nine cases and42 validated responses.
- Generic and global-hole closures: five ordinary source/program/AOT acquisitions pass.
- Product-owner architecture check passes. Application/source identities remain stable within acquisitions.

These populations overlap. They are neither a project-size denominator nor CPU,
startup, memory, latency or throughput measurements. Expected numeric improvement,
all six performance values and all Node ratios remain unknown; no Node comparison
was run. Source-cold and artifact startup performance remain separately unproven.

## Original final conditions

| Condition | State | Remaining proof |
|---|---|---|
| 1. Legacy ownership retired | Unproven | Exhaustive ordinary/transitive execution-owner inventory and replacement qualification |
| 2. Express/Blog unified model | Scoped integration pass only | Complete workload/error/effect equivalence; no requirement-wide acceptance claimed |
| 3. Five coordinated mechanisms | Unproven | Complete transitions, failure, fallback, invalidation and workload matrix |
| 4. Semantic packages and artifacts | Failed | Current valid cross-package source runs OLD but ordinary build rejects function-reference authority; manifest-only invalidation remains untested |
| 5. Lifecycle/cancellation/GC/shutdown | Unresolved failed historical acquisition | Uniquely attribute original missing reset acknowledgement and complete lifecycle matrix |
| 6. Source-cold/artifact startup | Unproven | Independent equivalent current acquisitions after complete correctness |
| 7. Throughput/p95/CPU/memory | Unproven | Every original independent threshold with repeated equivalent measurements |
| 8. Reproducible equivalent evidence | Unproven | Requirement-wide current provenance and equivalence, beyond these scoped identities |

## Blocking observations and next boundary

Close `lazy-lambda-environment-prefix` for the identified declaration/admission
failure, with the tests and representative qualification above. Two known blockers
remain open: original reset attribution and dependency/package correctness. No
original final condition newly passes. Versus the preceding incremental observation,
known blockers move3 to2. Versus the last complete busy-cancel checkpoint, two were
opened and one closed, a net increase1; preserve both comparisons.

Current cross-package failure is retained in
`manifest-probe-v6b/ordinary-build-prefix-v10.*`; the source control succeeds.
Malformed-manifest and alias setup failures are retained separately. The ordinary
artifact writer pre-materializes source bodies without the component publisher's
logical reference rows. Scoped review confirms the alternate publication path;
the encoder already requests component materialization. AOT optimized publication
also rebuilds metadata without copying canonical exports. Next: unify artifact
body publication, preserve canonical exports/IDs through optimization, then rerun
manifest-only invalidation and equivalent correctness checks. Do not relax the
strict reference admission or treat the unexecuted manifest probe as acceptance.
