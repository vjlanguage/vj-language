# Semantic Standard-Library Cost Boundary

## Finding

The source-cold startup trace alone reports `semantic.analysis`, but the
semantic diagnostic for the same VJ Blog async route shows where that time goes:
loading and checking compiler-provided standard-library modules and their
intrinsic dependencies dominates the entry program.

Observed values from the diagnostic acquisition:

| Boundary | Time |
| --- | ---: |
| `std.env` import chain | 7.936 ms |
| `std.httpRouter` import chain | 12.704 ms |
| Entry module semantic validation | 0.295 ms |

These intervals are loader diagnostics and must not be added together as a
benchmark score; the nested import records overlap the outer module load. They
do establish the ownership boundary: the application is not the main semantic
cost.

## Root cause

Compiler-provided facilities are represented as VJ source modules and are
parsed, assigned a module analyzer, and semantically checked through the normal
source loader on each process. Their host contracts are already compiler-owned,
but the module loader does not have an authenticated, body-complete executable
owner for those intrinsic modules.

The existing semantic pack cannot be treated as the fix. It stores declarations,
types, imports, and fingerprints, but not executable declaration bodies. The
checked graph therefore promotes a packed interface back to a source owner
before lowering. Using that pack to skip body checking would violate the full
static-checking rule.

## Required redesign

1. Define compiler-owned semantic contracts for intrinsic modules from the same
   host identities and type layouts used by checked lowering.
2. Publish a body-complete checked executable package for those contracts, or
   compile their bodies through the canonical checked program once per process
   owner. The package must carry source/compiler/ABI fingerprints.
3. Attach the resulting functions to the same checked program and
   `ComponentExecutionTiers` owner as application code.
4. Reject stale or incomplete intrinsic packages and fall back to canonical
   source checking; never silently accept declaration-only data.
5. Reacquire source-cold startup evidence only after the correctness gate proves
   that every intrinsic body remains statically validated or is covered by an
   authenticated body-complete package.

No performance parity claim follows from this diagnostic. The raw command and
observations are retained in `docs/plan/evidence/semantic-stdlib-cost-20261011/`.

## Semantic-pack promotion experiment

An authenticated semantic pack was produced and consumed through the ordinary
`vj run` path with `VJ_SEMANTIC_PACK_PROFILE_DETAIL=1` and
`VJ_SOURCE_INTERFACE_PROFILE=1`. Pack decoding, declaration synthesis, and
publication took 0.068 ms, 0.010 ms, and 0.012 ms in a one-module fixture. The
consumer still reparsed and fully checked the authenticated source owner before
execution: 0.060 ms setup, 0.501 ms semantic analysis, and 0.592 ms total.

This is not a benchmark score. It proves the current pack is an interface
cache, not an executable package. Extending its declaration format or selecting
it earlier cannot remove the body-checking boundary. The next implementation
must publish body-complete checked execution state, or replace these intrinsic
source modules with compiler-owned contracts that carry the same checked
function, host-identity, type, ABI, and invalidation facts.
