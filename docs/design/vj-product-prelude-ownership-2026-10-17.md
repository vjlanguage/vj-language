# Product prelude ownership

Date: 2026-10-17. Status: implemented and scoped qualification complete; full objective remains unproven.

## Baseline and root cause

Cohort: `docs/plan/evidence/product-prelude-20261017T142002Z/`.
Producer37a52aebf5f78fd41fbfe940a90a849b8651a3f7c76709c925bf78c3cc72b26e
is retained. The previous checkpoint proves global len passes check but cannot
execute: it has no checked declaration or compiler host identity. The current
registration block exposes40 function names: one supported Assert capability and
39 legacy declarations. This is a registration inventory, not proof that all39
have been independently executed or that every remaining language gap is known.

The selected product excludes legacy VM code. Retaining semantic declarations
from that VM therefore creates advertised callable values without an execution
owner. Giving those names ad hoc runtime fallbacks would recreate the retired
owner. The current Assert signature is also duplicated manually beside its exact
compiler-host contract.

Before changes, a public API fixture passes check and ordinary source run. It
uses typed array append/index/length, Unicode scalar/byte length, integer text
formatting, monotonic time, direct and first-class core Assert, and std.io output.
Its exact source and output are retained for equivalence verification.

## Mature designs and selected disposition

Rust documents distinct language and standard-library preludes with explicit
module membership: https://doc.rust-lang.org/reference/names/preludes.html
Go specifies predeclared identifiers and their universe scope:
https://go.dev/ref/spec#Predeclared_identifiers

Both make implicit names a defined language boundary rather than an accidental
collection of runtime export names. VJ selects a bounded product prelude: retain
existing primitive/generic type declarations, and generate callable core names
from the maintained core host contract. Currently that callable is
assert(bool,string)->void. Standard-library operations remain ordinary checked
imports over existing typed intrinsic contracts. Typed array operations remain
compiler-owned checked operations over the common value model.

Disposition: retire39 VM-only declarations from product publication, preserve
Assert using its exact shared host descriptor, and share the descriptor-to-symbol
publication mechanism with ordinary compiler-host declarations. Do not introduce
implicit std imports, Any dispatch, raw collection handles, a new execution
selector, a compatibility alias table, or an alternate runtime. The separate
legacy build scope remains historical evidence; it does not own the product
prelude. This does not claim complete collection/I/O/general-purpose acceptance.

## Boundaries and invariants before implementation

- Core prelude callable types, arity and host IDs come from one maintained host
  descriptor. No manually restated Assert ABI remains in product registration.
- A global function advertised by initial product registration must be a selected
  core contract, with a concrete type and exact authenticated host identity.
- VM-only names are absent as implicit declarations. A user's explicit source
  declaration/import may still use an ordinary legal spelling. Existing import
  shadowing clears prior host identity and remains required.
- No required application behavior is replaced by rejection: the unchanged public
  API fixture and representative Express/Blog applications must execute with the
  same validated results. Removed declarations are recorded compatibility impact;
  they do not count as implemented equivalent collection or console features.
- An unbound retired name in an uncalled static dependency is a semantic error
  before main, package publication, user stdout or other effects.
- Host symbol publication borrows an analyzer and its TypeContext/arena on one
  compiler thread. The publisher reuses one type resolver and parameter buffer;
  no new runtime allocation/root/GC/cancellation owner is added.
- Already declared names are not overwritten during later intrinsic publication.
  Missing required canonical types fail existing semantic diagnostics; publication
  must verify the resulting builtin symbol and type before assigning authority.
- Runtime tiers, package format, scheduler, ownership, lifecycle and deoptimization
  boundaries remain the existing shared contract. A rebuilt producer invalidates
  old checked packages through existing executable identity authentication.

## Implementation and acceptance order

1. Retain baseline source, producer and public API acquisition.
2. Add a guarded semantic registration test: inventory all39 retired names as
   absent, validate every published core function against its descriptor and
   verify the current selected Assert surface.
3. Introduce one shared host declaration publisher; make product registration
   return through the core contract boundary before legacy callable registration.
4. Retain existing explicit-import36 cases. Extend correctness acquisition with
   unchanged public API source/program/AOT and uncalled static dependency negatives
   for representative retired names under check/run/program build/AOT build.
5. Run fresh guarded Fast/Safe prelude/product/database/GC/scheduler/cost-profile
   suites, ordinary source-authority/promotion probes, and representative services.
6. Bind current producer/source/tool/evidence identities to a new fixed-v1 snapshot.
   Keep performance values and Node ratios unknown. No Node comparison is allowed.

Backend/automation benefit: predictable checking and executable dependency APIs.
Agent benefit: names either have a verifiable checked owner or fail before effects.
Placement: compiler prelude and host descriptor publication, not application or
runtime compatibility. Complexity: a shared publication builder and explicit
product/legacy registration separation; no extra runtime subsystem. Expected
numeric improvement is unknown. Full G1/G4 and the full objective remain unproven
until their complete acceptance scope is established.

## Publication-role correction before further implementation

The first new CLI acquisition passes78 checks, but the structural registration
gate rejects five core functions instead of the intended one. This is a real
publication design error in the first implementation, not a reason to weaken the
test: the old source_builtin=false flag conflates four compiler-private string
operations with the public Assert capability. Their native contracts are valid,
but compiler-private operation names must not become implicit source globals.
The failed Fast acquisition and diagnostic enumeration are retained.

Replace that ambiguous boolean with one explicit three-way publication role:
CompilerPrivate, SourceIntrinsic, or CorePrelude. Mark only Assert CorePrelude;
retain the four string operations as CompilerPrivate; existing source wrapper
contracts are SourceIntrinsic. One descriptor owns this role, signature and host
identity. Every old boolean consumer must translate its existing distinction
exactly: tests formerly requiring source_builtin match SourceIntrinsic; tests
formerly requiring its negation match both remaining roles. Only prelude
publication specifically selects CorePrelude. Do not add a compatibility field,
name-prefix heuristic, or parallel exposure table.

This is compiler metadata, not a tier/host-effect execution selector. Native
binding, value layouts and admission signatures must stay equivalent for the
same identities. Rebuild and reacquire all current evidence after this header
change; the first db80 producer and its78 passing CLI checks become historical.
The registration test must prove the four private helpers are absent from the
initial symbol table, while runtime string behavior remains covered by the
independent public API fixture and the full application gates.

## Qualification outcome

The final role-corrected producer79565248796a04a6699be9e07a8244475ed8bbfa835984bb66e2fa42e820d7fe
passes Fast/Safe prelude/product/database/GC/scheduler/cost-profile gates, CLI78,
source-authority10, ordinary promotion6, native dependency18 and representative
services240. The three independent public/Assert fixtures retain identical source
bytes across the baseline and final acquisitions. See the final-goal audit
`docs/plan/vj-final-goal-audit-2026-10-17-prelude.md` for scope and remaining gaps.
No Node comparison or full language/performance acceptance is claimed.
