# Checked compiler host bindings

## Baseline and root cause

An ordinary checked provider containing an exported generic function that calls
core assert passes source execution and provider production, then fails consumer
execution with an unresolved admitted reference. The failing source, manifests,
producer and raw commands are retained in compiler-host-capabilities-20261018T122112Z.
The materializer deliberately drops every host-ID row because serialized IDs do
not authenticate capabilities. This correctly rejects forged hosts but also
rejects legitimate declaration-free compiler bindings. A special case for assert
would leave the architectural gap intact.

## Design comparison and decision

Do not synthesize an executable Symbol from a serialized host ID, authorize by
name/flags/signature alone, or reopen provider source. Extend the existing semantic
declaration catalogue with compiler-published host bindings. Only
CompilerHostDeclarationPublisher can publish these entries; imported/wire symbol
rows cannot populate the authority. Each record borrows the exact compiler-created
Symbol and signature, and snapshots ID, owner and effects. Both core prelude and
source intrinsics use that same publication boundary. Compiler-private operations
remain internal and are not granted by package rows.

The immutable CheckedPackageReferenceScope admits these existing capabilities from
checked source analyzers in its graph. It authenticates current binding membership,
canonical name/owner/publication, exact signature and effects against the published
record. Package host resolution selects an already admitted capability and requires
its full row contract; it never constructs a host Symbol. Unused unresolved rows
remain harmless; referenced unavailable or mismatched capabilities reject.
The existing materializer cache is scoped to the same reference scope.

WebAssembly's official module execution specification instantiates imports from
external values and requires their types to match the module's imports:
https://webassembly.github.io/spec/core/exec/modules.html
That supports separating a serialized reference from an actual supplied capability.
VJ's compiler catalogue and exact binding proof are its own design inference.

## Invariants, lifetimes and concurrency

The catalogue is the existing analyzer's semantic authority, not a second runtime
host registry. Publication occurs during compiler-owned builtin construction;
entries are not copyable capabilities and cannot be authored by a wire reader.
The checked source analyzer and its TypeContext own all borrowed bindings through
compilation/lowering. Source and package call sites use the same host contract and
runtime effects. A host scope cannot cross compiler owners or generations.

Analyzer reset retains builtin symbols and therefore retains their published
capabilities for that same analyzer lifetime; declaration entries still reset.
A changed binding cannot silently refresh its certificate. Re-publication must be
identical. Scope admission and resolution reject retargeted binding, signature,
effects, kind, linkage or owner. No global mutable cache, source fallback, runtime
allocation, scheduler, GC, cancellation or shutdown protocol is added. Existing
compiler locking/lifetimes apply; immutable scopes are read-only during deferred
lowering. Unsupported/compiler-private host rows fail closed. Publication failure
is a semantic error and prevents executable publication. No system-OOM recovery
claim is made.

## Migration and acceptance

Record capabilities at the existing publisher, admit them through the existing
reference scope, and resolve host rows through that scope in the existing package
materializer. Remove only its unconditional host-drop assumption. Keep public
host APIs and package wire format unchanged.

Require the original core-assert fixture through source, checked source, program
and AOT; assert failure must retain its error and suppress later effects in every
lane. Require source-intrinsic capability composition and independent missing,
retargeted-ID/name/type/effect/owner/linkage, copied-symbol and cross-scope controls.
Existing forged-host rejection tests must remain valid. Qualify Fast/Safe and the
applicable package, semantic, service and cancellation gates on frozen inputs.
Further failures remain required failures, not smaller accepted subsets. This
compiler boundary enables backend/automation packages to use the same checked
assertions and host effects as source programs. Complexity adds bounded semantic
capability membership and reference lookup. Performance improvement is unknown;
full package/invalidation, lifecycle, tier and quantitative acceptance remain open.

## Private source-intrinsic authority and type closure

The first bound-host build gets past materialization but a checked assert call
then fails CFG target/signature admission. The canonical host signature belongs
to the current compiler context and must join the body's discovery roots before
instance freezing; the decoded signature alone does not register that pointer.
Retain both views with their checked equality proof, without reopening a frozen
resolver or weakening call checks.

A diagnostic direct call to _vjStringByteLength is correctly rejected by the
source private-builtin rule. It is not a new product defect. Use the public
std.string.byteLen API for application composition and preserve the private
rejection. Binding a SourceIntrinsic row merely because its host ID was published
would bypass this source rule. CorePrelude capabilities are universal; private
SourceIntrinsic capabilities require the canonical owning compiler module.

Share a frontend helper that identifies a compiler intrinsic owner only from its
registry path and exact compiler-retained source bytes. Source checking additionally
requires the actual cached module AST being checked. Checked-package resolution
requires its calling definition to match the exact source declaration identity,
module generation, path and signature already admitted by CheckedPackageReferenceScope,
whose module passed that registry-source proof. The private host then comes from
that canonical owner's publisher catalogue, not the application's prelude catalogue.
A same-spelling filename or an arbitrary wire module label cannot grant ownership.
Retire suffix-based access for known product SourceIntrinsic contracts through
this same helper; keep unrelated legacy compiler scope separate.

Record declaring scope as well as module/definition ownership, and recheck exact
current Symbol membership when resolving. Type nodes are immutable after checked
admission. Pointer snapshots detect retargeting, not arbitrary in-place corruption;
existing checked type/CFG contract gates remain required. Preserve these lifetime
limits explicitly instead of claiming a deep immutable copy or memory-corruption
resistance.

Packed intrinsic modules retain an authenticated own-source digest. The shared
module-owner helper accepts that digest only for an already authenticated
executable owner and only when it matches the compiler registry's exact source.
Source owners instead require exact retained source bytes. Scope admission records
the actual checked graph module pointer and its compiler owner; SourceIntrinsic
resolution requires the calling definition's exact module/store/declaration
membership in that admitted set. A copied module, provider module or wire owner
label is insufficient. This supports source-free checked intrinsic bodies without
loading source or granting a private host to arbitrary provider bodies.

The helper returns the registry's builtin owner (for example std.string), not
its distinct import path (intrinsic.string). The first integrated build rejected
legitimate intrinsic calls because those identities were confused; retain that
failed acquisition. Canonical host signature roots are collected in encounter
order after all symbol-producing body loops, including discovery bindings. A
restored real-body control introduces a host only through discovery bindings and
requires the exact compiler signature in the resulting type roots.

The retained portable-provider reuse regression revealed another owning-boundary
defect: semantic_publish_package_owner_symbol assigned the importing source
module to every function in its table, including declaration-free compiler hosts.
The diagnostic identified _vjMarkdownRenderHtml changing from std.markdown to
the consumer's localFirst.vj before scope admission. Publish package ownership
only for declaration-backed functions; compiler-issued host Symbols retain their
compiler owner. Keep exact capability snapshot checks intact. Require the
original provider-reuse population and an exact host-owner preservation control
alongside the expanded host matrix before qualification.
