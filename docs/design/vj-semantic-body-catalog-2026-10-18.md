# Ordinary semantic package body catalogue

Status: implementation in progress; no portable-consumer acceptance.

## Evidence and decision

The body-image checkpoint qualifies capture and bounded transport, but all six
ordinary portable generic consumers still fail authenticated external-callable
admission. Semantic pack v18 persists global signatures and loses complete body
declaration and binding references. Appending body bytes without those references
would not establish executable ownership.

Rust metadata combines compiler/dependency identity, item information and encoded
MIR needed for code generation:
<https://rustc-dev-guide.rust-lang.org/backend/libs-and-metadata.html>.
VJ will extend its ordinary semantic package with an owned, indexed catalogue;
it will not reopen source, synthesize execution ASTs, or select another runtime.
An interface remains insufficient for execution until checked body and reference
admission succeeds. Existing concrete program exports remain checked code, not
an invented implementation of a generic template.

## Boundaries and invariants

The compiler/package layer owns the image codec and capture interfaces. These
headers must be accessible to the ordinary semantic writer, independent of the
component runtime's private include path. There will be one implementation and
no forwarding compatibility headers at the retired location.

The catalogue records declaration ownership, ordered binder environments and
symbol/type references before publishing any body. Declaration generation keys
must use the existing checked-declaration/v2 domain and canonical module/context,
kind and source-offset inputs. A reader must not guess an owner by callable name.
Local declarations have an explicit enclosing body owner. External declarations
must resolve against the declared checked dependency closure; scope ambiguity,
missing references or conflicting keys reject before effects.

The image reference universe is frozen only after complete table discovery.
Every body uses that exact final universe. Per-body snapshots of a growing table
are not valid package publication. The existing type table remains the sole type
wire authority; body discovery adds all required roots before it is encoded.

The reader validates bounds, row uniqueness, declaration and binder relationships,
body ownership and the image graph before exposing the catalogue. Type/symbol
materialization must include body-only roots. A matching checksum or image header
does not replace semantic admission. Decoded records contain no source pointers.

## Lifetime, concurrency and failure

Source discovery is one compiler-owned transaction. Temporary pointer maps are
discarded after serialization. Published tables and images are immutable. Decode
constructs owned RAII storage privately and publishes only complete validated
state. A module arena cannot silently own a nontrivial vector or shared pointer;
the loader/module destructor protocol must explicitly retire catalogue owners.
Borrowed module views may share the canonical owner, never destroy it twice.

No executing task observes a partially built catalogue. Compiler workers may
read an admitted immutable catalogue. Package reload creates a new generation;
it cannot mutate references retained by earlier code. Publication failure leaves
the previous accepted generation intact or rejects the compile. Invalid images
never fall back to source. Allocation budgets remain bounded; recoverable system
OOM is unqualified until its own checks pass.

Cancellation, GC roots, host effects and shutdown remain contracts of the single
runtime. A catalogue cannot grant a host capability merely by naming it. A decoded
template must enter the existing instance/type admission and tier transition
machinery before execution; transport alone closes no lifecycle or performance
condition.

## Implementation and acceptance order

1. Establish shared compiler/package ownership of capture and codec interfaces.
2. Publish complete declaration/binder/symbol references and body type roots from
   the checked generation, using one frozen universe and existing declaration keys.
3. Extend normal package write/index/read and explicit loader-owned retention;
   reject missing/foreign/duplicate/cyclic references before publication.
4. Make existing instance discovery and indexed lowering consume admitted decoded
   bodies; remove the replaced source-object execution dependency.
5. Require all six direct/facade/phantom consumers, ordinary program/AOT replays,
   composition, identity and invalidation controls, plus applicable product,
   service and lifecycle regressions. No extra selector or benchmark path.

These are dependencies, not equally sized progress units. The known blocker stays
open until its exit criteria pass. Expected speedup, remaining effort and all
Node.js comparison metrics are unknown. Backend and automation packages benefit
from portable generic code; the feature belongs in compiler/package infrastructure
and introduces no new public VJ syntax or platform feature.

## Owning-design review and transport implementation

The unchanged six failing consumers across preceding checkpoints require an
owning-design review, not another local execution optimization. The missing
boundary is publication/admission of complete body reference tables in the
ordinary semantic pack. The existing signature table and concrete executable
exports cannot serve as a generic template body catalogue. The selected design
keeps the ordinary pack's type table, adds explicit indexed declaration/symbol
rows and admits decoded bodies into the existing instance/lowering owner.
No performance or final-condition closure follows from this transport step.

The initial catalogue codec now serializes local module generation, declaration
keys, parent/binder environments, immutable symbol facts and body images. External
references are one-based; body-local references keep their separate null/index
convention. All bodies must match the final frozen universe exactly. Parent rows
precede children and carry the exact outer binder prefix; body entries must match
the declaration owner, signature and environment. Duplicate keys/body owners,
foreign local generations and out-of-range references reject before publication.
Nominal declarations may have their own generic binders; the transport does not
restrict binders to functions.

The nested image reader shares the enclosing catalogue's allocation and element
counters, including Image vector storage. It reserves validation scratch once;
per-image adjacency/DFS scratch and catalogue uniqueness scratch have disjoint
lifetimes. Resource rejection applies to the whole decoded catalogue even when
all independent image decodes would fit. The wire remains bounded to 64 MiB,
aggregate elements to 1,048,576 and accounted decoded storage plus validation
reserve to 128 MiB. These are format admission limits, not an operating-system
OOM recovery guarantee.

The codec validates transport structure only. It does not prove canonical type
variable meaning, dependency admission, export authorization, host capabilities
or executable ownership. In particular, declaration-key bytes are checked for
shape and uniqueness, not accepted as cryptographic authentication. The ordinary
pack loader must authenticate their admitted producer generation and bind the
sole materialized type table before exposing executable instances. Source-free
fixture tables are never a substitute for that admission.

Required controls include complete nested truncations, malformed parent/binder/
owner rows, universe changes, aggregate element/allocation exhaustion, independent
v2 declaration-hash vectors, and four captured real bodies sharing a frozen
universe after source-owner destruction. Test results belong in the acquisition
cohort; this design text does not assert their acceptance. Normal writer/reader
integration and decoded executable lowering remain open.

## Ordinary package integration transaction

Semantic-pack v19 adds a bounded body-catalogue field to every module record and
an exact catalogue SymbolRef to each global symbol record. Source publication
uses checked declaration/body catalogues; external rows retain their admitted
producer keys. Source pointers are temporary lookup keys only. Body-only type
roots enter the existing TypeGraph before its wire table is emitted. All module
catalogues are frozen after discovery against that final global type count.
Re-emitting a decoded module remaps its TypeRefs through the same TypeGraph and
its logical module identities through the admitted resolver; it never hydrates
source or renumbers declaration generation keys.

The scanner decodes bounded catalogues before module publication and includes
all their TypeRefs in selected-type closure materialization. After materializing
types, it checks canonical binder variables and named function binder suffixes.
A shared per-pack binding generation pins the type-table view and logical module
resolution map for the lifetime of the owning loader. Each module borrows its
immutable decoded store; loader-owned RAII storage retires before arena teardown.
Read-only loader views borrow canonical modules and do not free that storage.
The type pointers retain the same TypeContext/loader lifetime requirement as the
existing semantic symbol table; the normalized catalogue itself owns no pointers.

Decode stores stay private until the complete ordinary pack passes its existing
source/manifest/type/export/collision admission and the new catalogue checks.
Failure destroys unpublished stores. No fallback to source, compatibility reader
or synthetic execution AST is added. Interface declaration stubs remain metadata
for static binding and cannot be interpreted as checked executable bodies.
Transport/admission success alone does not qualify decoded instance execution.

Acceptance must use the ordinary writer/reader, real generic/phantom/initializer
bodies, owner destruction, body-only type materialization and semantic-key/binder
mutations under a valid package envelope. Normal product/database/application
regressions and the six original consumers remain required; body retention does
not close their still-missing executable instantiation gate.


## Compiler-owned host references

Host symbols and checked source declarations have distinct owners. A published
intrinsic wrapper has already been replaced by its compiler host contract; its
parsed declaration is diagnostic provenance, not an executable template. The
ordinary body publisher must retain its host identity and signature without
inventing a source declaration key or reopening wrapper source. It verifies the
canonical cached intrinsic owner, registry export identity, exact declaration
pointer, signature and effects before omitting that diagnostic declaration edge.
Core/compiler-private builtins without declarations must match the registered
contract name and source-owner identity. Names alone never confer a capability.

Decoded host rows remain inert metadata. Existing executable host admission still
owns capability authorization and signature validation; reading a body catalogue
does not set a semantic Symbol's host identity. Unknown identities, mismatched
owners or mismatched checked facts reject publication without source fallback.
No scheduler, GC root, cancellation or runtime host lifetime changes are made.
The acceptance boundary is ordinary standard-library pack production plus real
intrinsic-reference round trips and negative provenance controls, followed by
product regressions. Until those pass this integration remains unaccepted.


Providers importing nominal types currently retain checked diagnostic wrappers,
whose local symbol can still carry `None` while an imported reference carries the
registry's host identity. Publication must not accept this state by name alone.
It additionally requires byte-for-byte registered provider source, the compiler-published private host binding matching the canonical wrapper's
signature and effects. The registry owns the exported ABI in both representations;
no wrapper execution or source fallback is introduced. Canonical lookups use the
global scope explicitly, never the analyzer's incidental current lexical scope.


The diagnostic acquisition identified `loadSigningKey` with exact registered
source and matching private host ID/signature/effects, but a deferred wrapper
body. Host publication therefore does not require checking that diagnostic body:
the registered provider and already-published compiler host ABI are the owner,
not the migration wrapper's executable body. It still requires exact canonical
declaration-pointer provenance and matching imported facts. This exemption is
limited to byte-identical compiler providers and does not apply to ordinary
source functions or grant decoded metadata executable authority.
