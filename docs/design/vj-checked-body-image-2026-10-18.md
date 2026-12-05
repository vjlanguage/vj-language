# Checked body transport boundary

Status: implementation in progress; not ordinary package acceptance.

## Root cause and alternatives

The six registered portable generic consumers fail at authenticated external
callable admission. Semantic pack v18 transports signatures, but not complete
checked bodies and their declaration, type and binding references. Keeping source
arenas or reconstructing synthetic syntax would preserve the wrong owner.

Use a body-local indexed graph and an externally authenticated reference universe.
Rust MIR's typed indices and explicit types provide the relevant precedent:
<https://rustc-dev-guide.rust-lang.org/mir/index.html>. This is a representation
decision, not evidence that VJ implements Rust MIR or its semantics.

## Boundary and invariants

Body images own their data and use typed indices as wire identities. The field
lists define storage, traversal, equality, and wire order.
[Image types](../../include/vj/checked_body_image.hpp)

The codec is a bounded transport parser, not executable-IR admission. Its caller
must supply an authenticated universe identity and row counts. The header must
match before any variable-size body allocation. A matching header does not prove
that a type is callable or a symbol belongs to its declaration. The package
reference resolver and checked execution admission retain those obligations.

The writer emits body version 4. The reader accepts versions 1 through 4 and
matches the expected universe before reading variable-length rows. Standalone
decode rejects trailing bytes. The nested reader consumes one image and shares
the enclosing decoder's resource budget. Shape validation checks reference
bounds and graph structure within the supplied universe.
[Codec](../../include/vj/checked_body_image_codec.hpp) ·
[Round-trip and rejection fixtures](../../engine/cpp/tests/support/checked_body_image.hpp)

The catalogue requires parent declarations to precede children and checks
that children preserve the outer binder prefix. Each body has one catalogue
owner and must agree with that owner's binders. Semantic-pack decode shares
the catalogue budget across selected modules.
[Catalogue codec](../../include/vj/checked_body_catalogue_codec.hpp) ·
[Semantic-pack reader](../../src/module/module_semantic_pack.cpp) ·
[Aggregate budget fixtures](../../engine/cpp/tests/support/checked_body_catalogue.hpp)

## Ownership, concurrency and failure

Decoded images own their data through RAII and may be moved into an immutable
package owner. Decoding and publication are single-owner operations; immutable
images may be shared after admission. No mutable caches or concurrent publication
protocol are introduced. Cancellation and runtime roots remain owned by the one
existing execution contract; a transport image cannot execute host effects.

Parse and shape failures return an error without publishing a partial image.
Source capture uses callbacks into a caller-owned staged reference catalogue;
the caller must discard that transaction on capture failure. Body capture does
not commit a package or authenticate the callback's rows. The complete ordered
outer-to-inner binder environment is explicit; the source boundary verifies the
canonical variables and its own signature's binder suffix before transport.
The existing no-exception allocation policy still applies; resource budgets bound
hostile inputs but do not establish recoverable system-OOM behavior. Full OOM
qualification remains open. Reference resolver lifetimes must cover execution.

## Migration and acceptance

1. Implement and verify deterministic image encoding/decoding and hostile-input
   rejection with the normal product test target.
2. Capture actual sealed bodies using explicit reference-table publication; never
   guess declaration identity from names or reconstruct AST nodes.
3. Extend ordinary package writer/reader with authenticated reference tables and
   bodies. Reuse the existing declaration identity domain and package admission.
4. Make the existing lowering owner consume decoded indexed facts, retire its
   source-object dependency, then qualify all six portable consumers and their
   ordinary program/AOT replays, composition and invalidation controls.

Step 1 alone closes neither a consumer nor a final-goal condition. Performance,
expected speedup and remaining effort are unknown. No Node comparison is eligible.
The benefit is portable checked backend/automation packages; the placement is
compiler/package infrastructure, not a new language API. Complexity is one wire
schema, one bounded codec and existing admission, with no second runtime.
