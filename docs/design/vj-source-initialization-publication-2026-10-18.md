# Source and provider initialization graph publication

Status at decision: proposed; implementation and acceptance pending. The previous
sealed artifact-graph cohort remains the baseline. Ordinary source/checked order
and consumer reachability fail in both builds. No Node comparison is permitted.

## Root cause and compared designs

The compiler merges whole provider factory schedules and prepends them to local
initializers. This loses source import interleaving and executes factory-only
modules outside the consumer closure. Complete VCU4/VJLK10 graph transport now
exists, but ordinary compiler publication does not construct or consume it.

The official [ECMAScript module evaluation algorithm](https://tc39.es/ecma262/multipage/ecmascript-language-scripts-and-modules.html#sec-innermoduleevaluation)
traverses requested module records; [Go initialization](https://go.dev/ref/spec#Program_initialization)
initializes dependencies once with its distinct package ordering and sequential
initialization contract. Reuse the module-record principle, preserving VJ's checked
source import declaration order, dependency postorder and cycle rejection. Do not
adopt ECMAScript cycles/async evaluation or Go import-path sorting implicitly.

Reject flattening factory schedules, moving a whole list to the first import,
restoring provider source analyzers, guessing public roots from function owners,
stripping retained graph capabilities, or eagerly materializing source bodies to
create storage units. Those alternatives preserve the diagnosed defect or harm
the ordinary cold path before any performance evidence is available.

## Selected authority boundaries

The private source ConstructionCatalog captures owned module witnesses, ordered
static import/re-export edges and per-module initializer IDs from the exact sealed
PackageTypedProduct and checked instance catalog. It retains body-free modules.
Local initializer authority comes from sealed initializer declarations; external
initializer authority comes from the already-admitted retained provider binding.
The launch root is the entry module, independently of exported function owners.

External module resolution uses its canonical physical path and exact sealed
checked context, matched to an admitted provider graph row. Namespace/generation
conflicts reject before effects. External outgoing rows come from the exact paired
provider graph. Source rows overlapping that graph must agree in ownership and
ordered edges; they cannot overwrite provider initialization facts. The caller's
flat order is not semantic authority.

A source publication transaction validates every lowered unit against its sealed
construction catalog, module, retained instance owner, semantic binding rows and
initializer declaration membership. Add full module/package witnesses to root
metadata, require exact graph/module/body catalogs, and create one immutable
binding only after actual lowered initializer rows match checked declaration IDs.
This path does not require eager source CFG or runtime plan construction.

Provider composition unions admitted graph rows, rejects conflicts and derives a
schedule through the existing graph scheduler. Complete units still establish body,
data and initializer ownership and deduplicate shared owners. A temporary provider
root is a callable-placement owner only; final consumer initialization is derived
from the consumer graph root, never from that provider factory's list.

## Retained composition invariant

A selected root table is not its complete raw initializer inventory. For an input
with an admitted graph binding, validate its retained layout/binding and require
the new graph to include every old row with identical ordered edges, initializers
and witnesses. Use that capability's complete initializer membership as input
ownership. For raw source units without a binding, use their actual initializer
rows. The complete membership union must equal the new graph exactly, with no
missing or duplicate declarations. Only then select the new root schedule from
existing body IDs. No permissive subset order or graph-free adapter is added.

Retained source normalization may flatten provenance, but must not discard the
previous graph proof before validating graph extension. Body-free module witnesses
belong to the admitted root graph and do not require a fabricated executable unit.
Real body bindings and module witnesses remain checked against retained owners.

## Lifetimes, concurrency, failure and migration

Mutable graph staging dies on failure. Published graph values own all data and
have no analyzer/AST pointers. Existing source lowering owners retain source arenas
for deferred bodies; artifacts retain complete immutable units. Runtime scheduler,
GC roots, host effects, cancellation and terminal initialization failure ownership
remain unchanged. No second initializer executor or restart fallback is introduced.

Admission occurs before user-visible effects. Missing providers, stale generations,
conflicting edges, unknown public roots, catalog mutation and OOM publish no runnable
program. Retained inputs and old immutable bindings remain unchanged on failure.

Remove provider flat-list merging and compiler list concatenation together with
ordinary source graph publication. Ordinary providers must carry graph authority;
producer identities invalidate prior graph-free product generations. Explicit
anonymous embedding remains its separately validated API, never a product fallback.

Capture a graph-bound source program through its retained construction leaves and
complete provider catalogs, then re-admit actual complete units against the same
graph during artifact encoding. Keep standalone table copies without canonical or
source provenance rejected. VCU4/VJLK10/artifact23 remain the transport contract;
change its version only if actual wire representation changes.

## Acceptance and product disposition

Require original order and factory-only reachability probes to pass with exact
provider admission traces. Expand controls to sibling order, body-free re-exports,
multiple public roots and shared providers; compare source/program/AOT effects.
Verify dormant bodies stay retained while dormant initialization does not execute.
Reject mutated source plans/initializer membership, graph-row changes/drops, stale
external contexts and stripped retained layouts. Exercise failure injection and
requalify product/database Fast/Safe plus current Express/Blog service/cancellation
controls. Keep source body deferral intact. No performance improvement is assumed.

Benefit: correct backend import effects and reproducible source-free composition;
agents can attribute a failure to a precise checked module and generation.
Placement: checked compiler/construction/publication contract. Complexity: one
owned graph and exact membership/projection checks over existing owners. No runtime
selector, compatibility adapter, duplicated runtime or new public platform feature.
B2 also requires portable templates and the complete composition/invalidation
matrix; B1 and all independent performance gates remain open until proven.
