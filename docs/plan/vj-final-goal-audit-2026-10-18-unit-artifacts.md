# VJ final-goal audit: complete-unit artifacts and provider composition

Observation: 2026-10-18 Asia/Singapore. **RED**. Goal active/unproven.
Zero complete original final conditions; two known blockers remain open.

## Identity and evidence scope

Producer SHA-256: `faeabc613ba60e5e93286741c678cfb24677c89ff257dfc454e8007a80627dcf`. Cohort: `docs/plan/evidence/unit-artifact-20261017T200322Z`.
Fast/Safe final commands agree on all 13 edited/related input identities.
The checkpoint observes 3854 input identities without drift. The payload
manifest authenticates 2063 selected records, raw outputs and retained
failures. These are provenance counts, not progress percentages. CPP-BUILD-final
binds installed runtime files; formalReleaseAccepted and sourceProvenanceAccepted
remain false. No formal release provenance is claimed.

## Confirmed root cause and implemented decision

Flat v16 images retained merged execution placement without independently reusable
complete units. Repeated transitive providers therefore could not share data and
initialization ownership safely. Artifact v17 now persists bounded VCU1 catalogs
containing full immutable VSU2 units, export definitions and an independent primary
package. Execution tables and linked projections are derived and checked through
the common unit linker and existing checked optimizer, not treated as construction
authority. Decode rejects disagreement before exposing execution. Restored programs
retain canonical units for later composition. All graph provider populations use
the same whole-unit selection. The flat chooser/overlap-only owner is removed; old
artifact versions reject without a compatibility adapter.

The ordinary runtime still consumes one checked component and its established
scheduler/value/root/effect contracts. Optional AOT preserves canonical construction
while checking the optimized execution derivation. Decode replay and extra validation
costs are unmeasured; no startup or performance benefit is claimed.

## Current verification

- Final Fast/Safe prelude, product, database, GC, scheduler and cost-profile pass.
- Catalog roundtrip, optimized derivation, old-version rejection, 80 short catalogs,
  limits, duplicate/generation conflict, and rehashed execution substitutions pass.
- Independent export definitions reject same-signature target substitution;
  independent construction primary rejects a valid alternate execution projection.
- Four restored candidates select two owners, four globals and two initializers;
  execution observes 101/102/101/103 with independent state and no initializer replay.
- Complete package CLI reaches its end: 54 accepted cases, exactly 48 successful
  commands and six validated expected rejections, on the producer above.
- Manifest/version/missing-owner/stale-interface rejection passes. Adjacent artifact
  invalidation rejects two source mutations; explicit old artifact stays immutable.
  Raw invalidation traces and logs are retained rather than removed by its trap.
- Dependency29/import78/initializer30/authority10 and product owner checks pass.
- Ordinary services240 and independent diagnostic services240 validated responses
  pass. Computation cancellation/shutdown nine cases/42 responses and six actual
  native/JIT/trace promotion checks pass. Reporter oracle tests pass.
- Review found no remaining scoped codec/fixture finding after the extent guard.
  No clang-tidy/cppcheck run is claimed.

## Shared-provider closure audit

The earlier interface-source failure now passes, but this is insufficient for B2.
The current CLI admits one application semantic pack plus the standard pack.
Imported modules reuse already hydrated declarations or read source; manifests have
no admitted per-package checked-provider declaration. Thus ordinary execution cannot
yet admit two independently owned user artifacts sharing one mutable user dependency.
The stateful lower-boundary C++ test does not prove that missing product path.
This is the same dependency-export-identity blocker, not a new counted defect.

Required next acceptance: a manifest-owned diamond with providers A and B sharing C,
single C initialization, and interleaved shared counter updates through source,
program and AOT. Admit exact artifacts before effects and preserve source freshness,
package identity, conflict rejection and failed-admission rollback. Do not substitute
one aggregate, repurpose the std pack or add another environment selector.

## Original eight final conditions

| Condition | State | Required evidence |
|---|---|---|
| 1. Legacy ordinary ownership retired | Unproven | Full current transitive owner inventory and replacement qualification |
| 2. Express/Blog unified contract | Scoped integration only | Full input/error/effect equivalence |
| 3. Five coordinated tiers | Unproven | Full transitions, failure, fallback and representative coverage |
| 4. Packages/artifacts/invalidation | Incomplete, B2 open | Manifest-owned independent user providers and complete package acceptance |
| 5. Lifecycle/cancellation/GC/shutdown | Historical failure unresolved, B1 open | Original reset attribution and full lifecycle matrix |
| 6. Source-cold/artifact startup | Unproven | Separate current repeated equivalent acquisitions |
| 7. Throughput/p95/CPU/memory | Unproven | Each independent original threshold |
| 8. Reproducible equivalent current evidence | Unproven | Requirement-wide provenance and equivalence |

## Next required exit

Implement the ordinary manifest-owned provider admission boundary and its true
stateful diamond. Preserve the current shared linker rather than adding selectors
or permanent adapters. Attribute the original reset acknowledgement failure; passing
retries do not close B1. All six performance metrics and Node ratios remain unknown;
no new Node comparisons ran. Shared env work remains independent. Expected performance
improvement, overall completion percentage, remaining effort and duration are unknown.
