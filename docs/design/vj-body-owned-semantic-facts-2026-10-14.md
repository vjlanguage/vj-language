# Body-owned semantic facts

Date: 2026-10-14. Status: implemented; scoped gates pass; performance benefit unconfirmed.

## Owning defect

After expression refresh indexing, source-cold dependency admission still costs
about 24 ms in the retained five-round diagnostic cohort. Source inspection
finds a separate representation defect: function checking calls
`clear_checked_function_publication`, which copies all other functions' facts
out of one module-wide vector and rebuilds module-wide indexes. This happens
even on first admission. Function completion scans that vector again, and typed
body sealing copies the selected records into another temporary vector.

The body summary is already the authenticated semantic publication owner. Facts
must belong to that owner rather than a parallel module-wide storage universe.

## Comparison and decision

[Rust HIR](https://rustc-dev-guide.rust-lang.org/hir.html) associates executable
bodies and their nodes with an owner. Apply that ownership boundary to VJ's
existing summaries: each function or global-initializer summary owns a fact
vector and its key-to-position map. Preserve source-generation identities and
the existing typed-body seal. This is not a new artifact format or runtime.

A conditional skip for first-time checking would reduce one copy but retain
cross-body compaction and lowering gather copies. A second cache would preserve
two owners. Replace the flat vector and owner-position tables entirely.

## Invariants and lifecycle

- Each semantic body owns its facts, uniqueness map, roots and structure records.
  Function facts retain their function identity; global facts retain their
  source-expression/declaration identity in the global summary.
- Registration and final refresh address positions in the active summary only.
  No reference into a fact vector is held across recursion or publication.
- Rechecking replaces one function summary and invalidates its certificate.
  It cannot compact, copy, invalidate or change another body's fact records.
- Global initializer rechecking replaces the corresponding global summary.
  Module/analyzer reset clears summary owners; there is no flat store to reset.
- Analysis is single-threaded per analyzer. This change adds no concurrent
  mutation or cross-generation reuse. Lowering borrows facts only after complete
  source validation while its graph retains the analyzer/source generation.
- Typed sealing remains a validating copy into immutable execution metadata.
  It reads the owner's fact span directly, without a temporary gather vector.
- Execution summaries also publish instance-local callable references. Retain
  their separate structure metadata, but share the completed semantic fact
  storage instead of deep-copying it with every summary. Rechecking replaces
  storage, allowing an existing snapshot to retain its previous records. No
  consumer is authorized to mutate shared facts after admission completes.
- Allocation failure aborts admission through existing failure handling.
  Incomplete summaries do not receive certificates and cannot be published.
- External target discovery visits both function and global owners, preserving
  namespace-import and intrinsic ownership behavior.

## Migration and acceptance

Move facts/indexes into `CheckedBodySummary`; remove the analyzer flat vector,
global fact index and owner-position table. Update checker wiring, reset,
rechecking, finalization, typed sealing and external target discovery together.
Remove the old setter signature rather than retaining an adapter.

Test owner isolation across clear/republication, indexed refresh and typed seal
rejection. Run compiler-owned module contracts, HTTP source/program middleware,
both component configurations and complete VJ Blog GA. Reacquire VJ-only startup
after builds finish, preserving baseline identity, commands, all rounds and
failed acquisitions. Do not run a Node.js comparison.

This compiler-core representation benefits backend/automation compilation and
agent verification through one explicit body boundary. It removes module-wide
fact/owner indexes and gather copies, at the cost of a fact vector/index in each
existing summary. Expected effects are bounded body-local reset/finalization
and lower publication copying; end-to-end improvement is unquantified.

## Additional correctness finding and repair contract

The source probe `let rootValue: float = 1` reaches CFG admission but is
rejected. Integer and floating literal globals without conversion pass, as do
forward inferred-return calls. The lowering emits the existing `IntToFloat`
opcode (33); structural admission excludes it from its extended scalar opcode
list even though the subsequent operand/type check handles it. This is a CFG
admission defect, separate from fact ownership.

Admit that existing scalar conversion in both scalar-only and product modes.
Keep its existing Int operand and Float result checks, SSA dominance, reserved
field, range and unknown-opcode rejection. No runtime selector, format change,
new conversion or fallback is needed. Admission remains a pure validating copy
with no host effects; a rejected conversion cannot execute. Add positive and
malformed conversion tests, rerun the ordinary global source probe and scoped
product gates before accepting the repair. The generic diagnostic's rejection
must not be treated as a parser failure merely because the CLI also prints a
parse-error summary.
