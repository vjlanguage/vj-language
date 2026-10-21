# Canonical defining bindings for re-exported functions

Status at decision: proposed; implementation and acceptance pending. The preceding
source-initialization cohort is the current sealed baseline. Its expanded named
re-export source fixture fails before effects with missing sealed member binding.
No Node comparison is permitted before complete replacement correctness.

## Root cause and comparison

Package export records already preserve origin_module and the original declaration
across re-exports. Qualified function lookup builds an imported function type from
that declaration but asks the public facade's semantic table for the public name.
A body-free facade has no such local function. A rename also differs from the
actual defining name. The resulting member has a function type and no checked
binding; CFG correctly rejects it rather than guessing an operand or owner.

The official [ECMAScript ResolveExport contract](https://tc39.es/ecma262/2026/multipage/ecmascript-language-scripts-and-modules.html#sec-resolveexport)
separates the requested public export from the resolved defining module and local
binding. Apply this ownership principle to VJ's existing package catalog, without
adopting ECMAScript's cycle or asynchronous initialization rules. Reject scanning
module caches, reconstructing alias function owners, resolving by basename, adding
facade wrappers or weakening CFG topology admission.

## Boundary and invariants

Use the exact package export record to obtain its canonical origin path and the
session's already-admitted definition owner. Resolve the original function name
in that owner's semantic table and require the binding's declaration to be the
indexed function declaration, traversing only the actual overload chain. Build
the imported type in that same defining module context. A requested checked
binding must never be silently absent while a function type is returned.

Missing/unfinished owners, missing symbols and a declaration mismatch reject in
semantic checking before effects. Do not load a replacement source owner or invent
a fallback binding. Preserve existing direct function behavior, overload sets and
source nominal ownership. Semantic interface restoration retains its existing
admitted type/export contract; no second resolver or runtime selector is added.

The public facade and its ordered static edges remain initialization authority.
The function's defining module is callable/type authority. Do not replace a public
root with a function owner; unused facade side-effect dependencies still initialize
while factory-only dependencies remain dormant for the consumer.

## Lifetime, concurrency and failure

Export records and canonical declaration pointers are borrowed from the package
session. The admitted module owns its symbol table, declarations and types; existing
source generation ownership retains them for deferred lowering. No new AST, Symbol,
cache, runtime root, scheduler or host-effect owner is introduced. Lookup occurs in
the existing compiler transaction, with no post-publication mutation. Allocation or
lookup failure publishes no executable program and runs no initializer.

## Migration and acceptance

Replace the incorrect qualified function fast path in place. Rebuild installed
standard packages using the fresh producer. Old producer qualifications become
historical; no compatibility adapter or artifact wire change is required.

Require the original re-export control to pass Fast/Safe source, checked provider,
program and AOT lanes with exact values/effects, authenticated artifact loads and
no source fallback. Expand to renamed and transitive re-exports and public facade
side-effect dependencies. Requalify ordinary initialization/reachability/sibling,
shared provider/public-subpath, reference/invalidation, product/database Fast/Safe
and current Express/Blog service/cancellation gates. Keep every failed acquisition.
Do not infer complete package/template/tier/lifecycle acceptance from these cases.

Benefit: backend package facades preserve declaration ownership, type context and
observable initialization effects. Agents receive semantic ownership errors instead
of downstream missing CFG facts. Placement: existing core checked package/type
boundary. Complexity: bounded origin lookup and one real overload-chain traversal;
no new public platform feature. Performance improvement and remaining effort are
unknown until equivalent permitted measurements exist.

## Discovery invariant discovered during first acquisition

The first binding-only Fast/Safe build passes product tests but still fails the
real re-export source controls. Package discovery walks program.imports and never
visits static re-export targets. index_reexports silently skips an unindexed source,
so the defining declaration never reaches the package index. The later module
loader can return a function type without the package-owned binding. Fix both
owning boundaries together; the first acquisition is retained as insufficient.

Before further implementation: enumerate the source program's ordered top-level
static import/re-export declarations through semantic_static_module_specifier,
the same spelling boundary consumed by checked graph admission. Discover/admit
application providers through the existing exact canonical path and manifest logic.
Retain the reserved std/intrinsic owner exclusions. All application static targets
must be present before re-export indexing; a missing application target rejects
instead of silently skipping to a late loader owner. No second discovery pass or
resolver is introduced. Uncalled bodies in re-export targets must be checked before
effects. Preserve declared edge order, transitive module membership and cycle gates.

## Checked namespace qualification boundary

After static discovery is fixed, named/renamed/transitive/effect source controls
pass, but checked-provider member resolution rejects a public facade as a foreign
source owner. The namespace guard assumes every admitted application owner has a
source analyzer. This contradicts the package's existing admitted external typed
module scope. Before changing the guard, require exact session definition-map
identity plus a finalized authenticated external executable owner; arbitrary
interface-only modules remain rejected. Keep the full source analyzer/type-context
checks for source owners. This is the same package owner boundary, not a filesystem
or hydration fallback. Requalify both source and checked controls after the change.
The newly expanded overload control remains a separate failed semantic control.

## Canonical export binding projection

After namespace owner qualification is corrected, packed facades lack a local
semantic function/declaration even though their export record retains the defining
module path and linkage name. Before implementation: publish a borrowed
checked_binding on the existing VJModuleSymbol export record. Source export sealing
sets it from the real checked Symbol; forwarding copies that record. Restore it
only after all packed modules and collision witnesses are checked, choosing an
already-cached canonical owner when its complete context/source/manifest/interface
witnesses match, otherwise the decoded owner. The definition's existing Symbol and
type remain the authority. Missing/foreign/nonfunction origin bindings reject before
cache publication. Do not synthesize facade function symbols or copy runtime bodies.

Qualified restored function lookup consumes this bound export fact directly. No
pointer is serialized and no wire version changes: the authenticated origin path
and linkage name already carry the required identities. Existing source indexed
lookup remains tied to original declaration identity and module context. Public
facade initialization remains graph-owned. Reconnection borrows loader-arena-owned
modules/symbols and introduces no post-publication mutation or additional GC root.
Exact owner-map reads used by noexcept admission guards must not allocate.

## One function-export lookup and complete definition catalogs

The named case now passes the full source/provider/program/AOT and uncalled-body
control. A reserved std.string re-export still fails the source lane because the
function lookup ignores its already-published binding when no application declaration
index record exists. Before implementation, replace the parallel source type-rebuild
and restored signature paths with the checked export record's real binding/type for
both inputs. Source admission already enforces the shared package TypeContext;
restored providers publish their admitted type graph into that same context. A
function without a checked export binding rejects. Remove superseded function-only
fallbacks instead of retaining another compatibility resolver.

A forwarding export whose origin is in a separate installed standard package must
also retain that defining module's authenticated witness/symbol record in its
semantic package catalog. Include standard records only when explicitly named as a
forwarded function origin. Do not accept an arbitrary cached module when a defining
record is missing. Existing full collision checks select the canonical identical
owner rather than publishing a second standard-library owner. This extends semantic
catalog completeness using the existing wire fields; runtime unit ownership and
initialization reachability remain checked by the same program graph.


## Exported overload candidate authorization

The V5 ordinary controls pass five variants; an exported overload family fails
because lexical visibility is evaluated in the importing module. Before changing
selection, distinguish module export authority from caller lexical scope. Source
export sealing publishes the existing SYMBOL_FLAG_EXPORTED on exactly exported
function declarations. An explicit local named export exports its named binding's
whole overload family; declaration exports authorize only their declaration. These
facts are collected once per module into declaration/name sets; forwarding never
widens the defining family's export authorization. Lexical visibility stays unchanged.

A checked imported-module member call selects only candidates with this sealed
export flag. Other calls retain the lexical visibility predicate. Filter both the
candidate count and probing pass identically. Keep the actual defining Symbol and
overload ordinal as lowering identity; no facade wrappers or cloned functions.
The existing semantic pack flags field retains per-candidate authorization. Restore
declarations for exported functions, including non-head overloads, before publication;
otherwise later checked lowering has a type without its defining declaration.
No new wire field, runtime ownership, scheduler, or concurrent mutation is introduced.
Source sealing occurs within the owning compilation generation; restored declarations
live in its loader arena. Missing eligibility/declaration rejects at checking/load.
Existing input fingerprints invalidate older producer packages. There is no fallback
to arbitrary cached symbols or to all members of a family.

Acceptance requires the original six variants, source/checked/program/AOT equivalence,
private overload rejection before effects in source and checked-provider lanes, and
ordinary local named-export family coverage. Qualified results remain scoped until
Fast/Safe regression and representative service qualification are renewed.

Design comparison: removing lexical filtering would expose private overloads;
changing visibility to public would change unrelated lexical behavior; cloning a
public overload chain would create a second semantic owner. Reusing explicit export
metadata preserves one owner. The C# specification separates accessible member lookup
from overload selection; apply that separation without importing C# type semantics:
https://learn.microsoft.com/en-us/dotnet/csharp/language-reference/language-specification/expressions#125-member-lookup


The reviewer identified the parallel scope-access call branch. A fresh V6 control
confirms module::overload still fails with the same empty candidate set while
module.overload passes. Apply the same authenticated imported-module candidate
policy to both syntax forms and qualify public and private controls in both.


The maintained checker is engine/cpp/tests/reexport_definition_binding_test.py.
Its fixed scenario set is named, renamed, transitive, effects, overloaded, reserved,
localNamed, privateOverload, and privateFirst. Each uses member or scope-access
syntax. The latter private scenario puts the private candidate before the exported
one, ensuring chain-head position cannot authorize it. Each scenario executes eight
positive commands plus one uncalled-body negative command; each private scenario
adds two negative calls (source and checked provider). These are scoped acquisition
counts, not final-goal completion units.


The first scope branch policy change still fails the ordinary control: unlike member
checking, scope checking never publishes its authenticated namespace Symbol on the
identifier object. Before the next change, publish/reset that checked namespace
binding at scope checking itself, symmetrically with member checking. Call selection
then consumes the existing checked fact without a second textual resolver or an
additional AST field. Preserve the failed V7 acquisition as evidence.
