# One native catalog with published optimizing versions

Date: 2026-10-14. Status: implemented, reviewed and verified for the scoped code-version boundary; full replacement acceptance remains incomplete.

Ordinary Blog attribution records 36 repeated baseline emissions. JIT currently
owns a second executable-memory manager/catalog and uses the same emitter.
Replace it with function code versions in the existing checked-generation catalog.

Compare a second whole-program catalog, aliasing baseline while calling it JIT,
and real optimizing versions within one catalog. Select real versions. V8's
[Maglev register allocation](https://v8.dev/blog/maglev) reuses live scalar values;
[LLVM statepoint rules](https://llvm.org/docs/Statepoints.html) require explicit
root visibility at collection boundaries. Initial optimization retains the last
scalar result in x9 across adjacent native scalar operations, while still committing
every result and cursor into the existing typed frame.

## Boundaries and invariants

- One checked generation owns one native catalog/memory manager. Baseline and
  optimizing functions share checked body, operations, frame/roots and ABI.
  Remove compile_jit and jit_catalog; no alias adapter or duplicate compiler owner.
- A worker compiles a private immutable version. It owns executable allocation,
  function/generation identity and an actual removed-load count. A retained unique
  identity token prevents catalog-address reuse; the version pins its checked program. Only the existing
  publication mutex can commit it after retirement recheck. Atomic shared-pointer
  snapshots pin executable versions throughout calls. No published allocation
  moves or changes; old entries remain valid until their snapshots release.
- Read latest version without the compiler/storage lock. Baseline remains the
  fallback; compilation/OOM/no profitable lowering does not change execution.
  Publish JIT eligibility only after a real version with removed scalar loads.
- x9 reuse applies only to the preceding scalar producer within one basic block.
  Helpers, batches, copies, references and control-flow boundaries invalidate it.
  Scalar result slots and initialization flags remain committed per instruction.
  Keep operand initialization checks and ordinary arithmetic overflow behavior.
- Each instruction has a resume entry that reloads any expected cached scalar
  from its committed slot; sequential execution enters its fast body. Quantum
  exhaustion, suspension and handoff resume at the exact checked instruction.
  The cache never holds roots or crosses a collecting/helper call. No new root
  model, deoptimization owner, replay or skipped language operation.
- Compilation remains bounded worker work. Catalog creation uses existing baseline
  admission. Preparation and scheduling keep the existing lifecycle drain and
  external-owner lifetime rule. Artifact image layout/emitter remain baseline;
  optimizing versions are runtime code, never serialized as unchanged baseline.
- Trace integration remains a subsequent required code-version step. Do not claim
  full five-tier completion merely because the JIT now performs real lowering.

## Acceptance and migration

Add always-active checks for one catalog identity, nonzero removed loads,
no-profitable-version decline, baseline/promoted exact scalar/global behavior,
small-quantum resumes, retirement and paused-worker execution. Update lifecycle
fixtures to pause optimizing emission and preserve their meaningful concurrency
assertions. Run Fast/Safe, scheduler/GC, owner/compiler-owner/middleware/Blog GA,
and fresh ordinary source, long GC-policy and independent startup acquisitions.
Record current source/artifact/binary identities and failures. No Node comparison.

Runtime-core placement removes an obsolete code owner and improves backend and
agent repair clarity. Cost: immutable per-function code-version publication and
resume labels; overall performance and memory improvement remain unknown until
representative evidence. These are the first optimizing lowering rules, not a
substitute for trace, full optimizer or quantitative acceptance.


The rooted entry counters now describe requested tier routing in the single
catalog, not separate catalog identities. A baseline-routed call may see a newly
published optimizing version. A JIT-routed call requires that version's completed
publication. Borrowed calls use the same latest-version catalog without adding
independent feedback or execution owners. Do not attribute every baseline-routed
entry to baseline machine bytes after publication.


## Verified checkpoint

Evidence: `../plan/evidence/unified-native-versions-20261014T141911Z/`.
Fast/Safe product, scheduler/GC, owner/compiler-owner/middleware and full Blog GA
pass. Strengthened Fast/Safe differential tests verify baseline/optimizing scalar
result42, quantum-one reconstruction, and typed101 -> baseline102 -> optimizing
103..114 global commits through conversion/direct/managed fallback. Same-catalog
identity, unprofitable decline, pinned execution after retirement and paused
worker execution pass. C++ review findings and fixture failures are retained.

Five ordinary 65-response rounds each have 37 unique baseline emissions, no
repeated baseline function, and one compiled/published optimizing version. A long
2,049-response GC-policy run has 37 unique baseline emissions, no repeats, and
11 compiled/published optimizing versions with 133,885 JIT-routed rooted entries.
All SQL/status/body/header/shutdown oracles pass. Trace instructions remain zero
and trace/native integration is still required. Baseline routing may execute the
latest version, so routing counts are not independent code-tier timing results.

Canonical state is still materialized after every operation. Removed-load sites
are static lowering facts, not measured runtime load savings, overall speed or
memory acceptance. Resume labels and immutable versions add code/lifetime cost.
Previous producer cohorts are historical; quantitative thresholds and all Node
ratios remain unknown. AOT artifact/image emitter format is unchanged; recovery
now fills the existing catalog. Wider AOT/five-tier correctness remains incomplete.
