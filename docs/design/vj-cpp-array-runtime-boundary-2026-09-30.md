# C++ checked array runtime boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Ownership and operations

Compiler-private module identity 4 owns array construction, read, write, copy, length and append operations. The supplied layout must be a registered checked array layout. Source names cannot manufacture the compiler-private identity. Product runtime dispatch uses the same invocation-owned value store as records and strings; all five execution strategies use this boundary.

Construction validates all elements and fixed extent before publishing an initialized array. Other operations validate argument count, live owner and exact array layout before reading or mutating storage. Indices must be canonical nonnegative language integers and fit the platform index range. Length must fit the language integer range. Writes and appends return canonical Null; failures preserve the caller's result slot.

Array copying and aggregate reads use the value store's existing copy-on-write headers. A write detaches shared storage before changing elements. Fixed arrays reject append. Nested mutation still requires the compiler to write changed aggregates back to their parent; this runtime boundary alone does not implement that lowering.

## Integration and acceptance

The product runtime recognizes the private array module. Checked CFG source lowering does not yet emit these calls. Acceptance for that integration requires complete array literal operands, indexed read/write, length, copying across parameters/stores/returns, nested parent writeback, and equivalent behavior across all five backends through ordinary source execution.

This increment validates helper signatures, copy isolation, wrong layouts, negative indices, length, fixed-array append rejection and invalid operations. The backend suites and source hashes are recorded in `docs/plan/evidence/cpp-array-runtime-boundary-2026-09-30.json`. No complete application benchmark is claimed. No Rust files or Rust build configuration were changed.
