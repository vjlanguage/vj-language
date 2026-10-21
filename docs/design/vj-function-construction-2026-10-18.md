# Concrete function construction identity

Decision before implementation. The original shared-source package blocker stays
open. This replaces the traversal-counter identity authority needed before package
partitioning; importer-independent package plans and complete unit construction
remain required. No hash-only diamond repair or overlapping-unit relaxation follows.

## Baseline and design comparison

The initializer-construction checkpoint fails its original source diamond after19
supporting commands. Five common declaration keys agree, but source functions are
numbered by whole-program discovery. Generic argument changes that do not affect
signatures cannot be identified by signature alone. Lambda identity must include
the concrete enclosing instance and exact checked expression source location.

[Rust mono-item collection](https://doc.rust-lang.org/stable/nightly-rustc/rustc_monomorphize/collector/index.html)
separates concrete item collection from code-generation partitioning.
[LLVM structure types](https://llvm.org/docs/LangRef.html#structure-type)
distinguish nominal identified types and structural literal types. VJ keeps its
selected nominal contract and existing instance collector, with explicit ordered
argument roots. It does not import either compiler's ABI or runtime.

Rejected: counters, names/signatures alone, compiler addresses, entire application
type-graph encodings, or reusing a function key for lambdas from different concrete
instances. Reachability remains a collector responsibility, not semantic identity.

## Contract and implementation boundary

Source provenance records retain ordered concrete type words and lambda source
locations before executable CFG lowering. Lambda records retain the enclosing
instance index only as a construction reference; its persistent key uses that
instance's full digest. Global lambdas use the declaration key and source offset.
Discovery consumes the already validated expression summary for lambda locations,
without a new syntax traversal or reverse declaration-owner map.

Function symbol digests bind the sealed own-source declaration digest, role,
ordered concrete type argument identities, and lambda parent/offset. Type identity
uses deterministic root-first traversal of canonical representatives, explicit
ordered edges, structural metadata, nominal path/name/offset/alternative and
schema. Raw graph indexes, nominal declaration ordinals and unreachable nodes are
excluded. Source nominal provenance is admitted before constructing these keys.
Unowned low-level nominal types cannot authorize source specialization identity.
The existing 64-bit symbol field uses a digest prefix; collisions reject through
exact unique logical binding checks rather than aliasing functions.

The construction is private, allocation failures publish nothing, and diagnostic
errors reject rather than revert to counters. Borrowed source provenance remains
pinned by the existing compiler generation; only logical scalar IDs enter runtime
metadata and artifacts. Existing publication locks, jobs, roots, scheduler, effects,
shutdown, tier fallback and type admission remain unchanged. Transport uses VJLK8 and artifact version19, rejecting older generations. Body
counts and physical slots stay bounded; logical symbols span the full uint64 domain.
Package capabilities retain exact immutable symbol-to-slot bindings, never index
arrays with logical symbols. Entry ownership is checked using its actual logical
identity. Duplicate IDs, missing references and duplicate/out-of-range physical
slots still reject; wide logical IDs alone are valid. Rebuilt producer identities
invalidate old products. No duplicate runtime
or source selector is added.

## Acceptance and migration

Ordinary product binding consumes these construction identities and removes
next_symbol counters. Verify reverse entry/discovery order, unrelated roots/types,
fresh semantic arenas, same-signature generic arguments, generic lambda parents,
global lambda positions, nominal distinction and cyclic type identity; verify
invalid roots and malformed ownership reject. Run Fast/Safe core plus ordinary
packages, services, cancellation, actual promotion and source invalidation. Retain
the original failed diamond and next package-owned construction requirement.

Backend/automation benefit is stable concrete executable identity and safe package
composition. Agent benefit is inspectable keys and reproducible provenance.
Placement is compiler construction, not a platform API. Complexity is explicit
source argument metadata and rooted type key traversal; expected performance effect
is unknown. No Node comparison or final-condition closure is implied.

The entry-owner check must read entry_ through the already-held publication view
(table access), never call the separately locking entry_function() accessor. The
initial acquisition exposed this self-lock and is retained as failed evidence.

## Authenticated pointerless nominal capture

A real provider exports Box<T>, Wrap<T>, make()->Box<int> and
nested()->Wrap<Box<int>>. Both provider artifacts build; the ordinary consumer's
inferred keep<T> calls reject with the new missing-nominal-owner diagnostic.
The retained baseline-v2 records reproduce this regression. The initial baseline
used unsupported constructor type-argument syntax and is not that witness.

Source capture must accept the admitted compilation graph as provenance authority.
Before canonicalization, a pointerless nominal receives the same declaration group
as anchored source only when has_external_nominal_declaration authenticates its
persisted module/name/offset. Group keys are tuples, not delimiter-concatenated
strings. No AST object is fabricated, no producer arena pointer is dereferenced,
and no external source checking or alternative executable owner is reopened.
Existing complete nominal admission still validates all captured origins/shapes.
Low-level IR and local source without a canonical anchor retain rejection.

Both argument-budget capture and final source type capture consume this same
admitted graph proof. Normalization is private and precedes partition refinement;
duplicate hydrated representations then converge independently of pointer sharing.
Allocation failure cannot publish partial type graphs. Graph proof is borrowed
only for synchronous capture; runtime tables retain no new compiler pointer.

Acceptance adds the real checked provider return/nested/function-signature
argument fixture through source/program/AOT and keeps exact provider admission,
stdout, stderr, input/product hashes and old-format rejection checks. The earlier
Fast/Safe passes predate this fix and must be requalified; they cannot accept it.
