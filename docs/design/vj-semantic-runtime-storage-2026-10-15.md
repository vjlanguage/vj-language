# Semantic runtime functions over shared checked storage

Status: retained storage, canonical VSO1 transport and compiler semantic function
binding implemented; documented scoped Fast/Safe and ordinary product
verification passed for the current producer. The full replacement
correctness and performance gates remain incomplete.

## Root cause and implementation comparison

The checked source function catalog already identifies app/blue/red package members,
instances, lambdas and initializers. Ordinary compiler metadata replaces these with
an aggregate package and physical index. The previous retained source owners used the same placement assumption for deferred lowering, and
VPO4 transports local table copies alongside the full linked table. These boundaries
must be replaced together; adding another identity adapter would preserve the wrong
owner and duplicate function transport.

LLVM ORC separates symbol namespace/identity from materialization and resource
tracking: https://llvm.org/docs/ORCv2.html. Rust code generation separately owns
monomorphized items and codegen-unit placement:
https://github.com/rust-lang/rust/blob/main/compiler/rustc_codegen_ssa/src/base.rs.
VJ uses an explicit logical function layout over one checked closure. A storage
chunk is a placement/lifetime owner, not a semantic package. A chunk can contain
functions from several packages, and a package can appear across chunks if its
logical body IDs are unique. Existing canonical checked types/value layouts and
runtime tables remain shared; semantic identity is never inferred from placement.

## Compiler/linker invariants

Storage inputs require one authenticated function-ID row per physical body. No
fallback synthesizes package/index IDs. The linker builds the logical-to-physical
map from these rows, validates exact metadata coverage and duplicates, and uses the
actual storage/local slot for signature and type-certificate checks. Linking publishes
new binding order and converts reference signature words to the final checked graph.

The compiler consumes its sealed semantic function catalog for local body IDs and
the checked entry's actual package for primary ownership. Dependencies retain their
artifact layout. No names/stems select runtime owners. Retained source storage records
hold a program, its explicit layout and a body fingerprint. They preserve link input
order, pool bases and lifetimes. Deferred work resolves a physical slot to its exact
source storage/local slot, using the frozen logical map for callable identity.

All logical package units reference the single linked program through explicit slots.
They neither own copied package runtimes nor translate signature words independently.
Package-generation authentication uses the checked package identity; body fingerprints
retain storage-generation/instantiation context. The shared body registry accepts one
provider per logical function and rejects stale generations or conflicting facts.

## Artifact/lifetime and failure

VJLK6 records final linked-graph signature words only and strictly rejects older
owner versions; input linker metadata uses each target storage graph until linking
authenticates and relocates it. This explicit transport version change prevents
old local-word records from being interpreted as canonical signatures.

Replace VPO4 local table transport with a strict VSO1 proof of the canonical linked
tables and checked transfer facts. Encode executable bodies once. Decode the same
canonical program for ordinary execution and dependency linking; retire the local
owner-restore selector and identity-only owner parser. Reject the old storage section.
Source-only compiler/lowering lifetimes remain retained by cold-source storage records;
fully materialized artifacts need no source/compiler owner copies. AOT/image restoration
uses the same logical layout, checked types, scheduler, roots and shutdown contract.

No parser/type-check bypass, benchmark selector, second runtime, name-based identity
fallback or alternate compatibility path is introduced. Validate table/identity spans,
all resource ranges, duplicates and whole-set coverage before publication. Allocation
failure cannot expose a partial layout/provider/source generation. Publication locks
retain the current total order and complete body/type-fact transaction. Compiler
callbacks execute outside runtime/publication locks; generation invalidation remains
terminal for stale requests. GC, host effects, cancellation and task semantics are
unchanged and must preserve their existing applicable gates.

## Acceptance and remaining scope

Retain installed producer and red one-storage/three-package link. Verify explicit
function rows and table-input permutations with exact results, strict missing/duplicate/
foreign rows, metadata reference words, retained deferred body/type/pool relocation,
allocation rollback and concurrent source publication. Observe exact app/blue/red
semantic IDs in actual runtime function owners for ordinary source, artifact and AOT;
all source/runtime observations must match the pinned declaration and instance counts.
Check global lambdas/initializers and independent function values on the same paths.
Run maintained Fast/Safe product, compiler/product owner, identity and invalidation
gates. Authenticate current source/producer/package evidence and keep failures.

Global variable logical IDs, exact external semantic export binding, generic methods
and the full Blog/Express replacement gate remain separate incomplete requirements.
No scored measurement is implied by correctness runs. Source-cold/artifact startup,
ready/first valid response, throughput,p95,CPU,memory and every Node ratio remain
unknown. Do not run Node comparisons until the complete replacement gate passes.
The full goal remains active.


## Migration disposition

This belongs in the checked compiler/runtime core because backend services and
agent-driven automation require stable package capabilities across startup,
linking and promotion. Agents can verify and repair the same explicit body rows
on each path rather than infer ownership from placement. The implementation cost
is one bounded ID-to-storage/local/physical lookup at link time; runtime package
views borrow the final program. No new backend, selector or public language API
is added. Source owner and artifact retirement occurs only after their replacement
passes the applicable deferred, identity, invalidation and ordinary-product gates.


## Retained placement transaction and verification boundary

`StorageSource` retains an immutable checked layout, one source/program lifetime
and a storage fingerprint. It has no semantic package field. The owning link
transaction orders records by exact table pointers, authenticates row equality,
and stages function/global/capture/literal bases while all input publication locks
remain held. Private publication consumes those immutable facts; it never reads
mutable input pools after lock release. Raw table publication cannot inject
retained records. Optimized generations retain the same placement snapshot.
The sealed source catalog or decoded artifact layout cannot be reassigned.

Physical lookup uses bounded ordered storage ranges and returns the exact local
slot, storage graph index and frozen resource bases. Deferred lexical capture,
body lowering, type relocation and external-token resolution use that location.
Semantic package generations use their checked digest; body fingerprints identify
the separate storage generation. Source and optimized components retain compiler
lifetimes until their generation no longer needs lowering; materialized artifacts
restore one canonical program without compiler or local-owner copies.

The outer transport is version 15 and shares its format version with semantic-pack
header validation. VSO1 is exactly 40 bytes: magic, reserved zero and SHA-256 over the
NUL-terminated `VJ canonical storage proof v1` domain, two little-endian 64-bit table/
fact lengths and the canonical table/fact bytes. It replaces VPO4 without an owner-
restore selector or identity-only parser. Tampering with table bytes, facts, proof,
lengths, reserved sections or retired versions must reject. Root-admission negatives
recompute both proof and envelope digest so integrity checks cannot hide weak root
admission. Package/runtime rows remain VJLK6.

Trace-enabled source and artifact publication report the actual descriptor owners
and independent runtime function count. The monomorphic and generic oracles compare
all 17 pinned app/blue/red declaration/instance/lambda/initializer owners on source,
repeat, artifact and AOT paths, while checking complete dense runtime rows, unique
logical IDs and validated outputs. This is a scoped function-identity gate; it does
not prove global logical IDs, exact external export selection, arbitrary nested lazy
storage, full HTTP/Blog behavior or performance. No new Node comparison is allowed.


## Frozen type relocation ownership

The closure linker now exports its actual raw-node relocation maps only after
successful linking. The owning publication transaction retains these immutable
maps with the checked source generation, alongside the locked resource bases.
Every retained input must have exactly one complete map into the published graph.
Optimized generations share these maps because their checked type graph is unchanged.
Runtime components borrow the maps; the separate component graph reconstruction,
mutex, cache and cached error state have been removed. Materialized artifact
programs need no compiler-storage maps.

This removes a source-confirmed repeated whole-graph operation per component on
first linked deferred activation. Its elapsed contribution and performance benefit
remain unknown. The design-before-implementation record, failed first test oracle,
corrected assertions and acceptance acquisitions are recorded under
`docs/plan/evidence/frozen-type-relocations-20261015T022344Z/`. Different source graph
node orders are checked through their own type and child maps; equal primitive
kinds must not be assumed to share physical nodes. LLVM ORC's separation of
materialization responsibility and synchronized lookup informed the ownership
choice (https://llvm.org/docs/ORCv2.html); VJ does not integrate ORC here.

At the frozen-map checkpoint, recursively nested deferred compiler ownership
remained unverified. The subsequent normalization checkpoint below records its
scoped implementation and acceptance. Rooted native
fallback continues to resume its existing typed-slot cursor, without a new
whole-function eligibility cache. Environment-file support is independent.


## Normalized nested compiler provenance

The real checked-source regression confirmed that two retained link layers stopped
lazy lowering at an intermediate program with no compiler context. The link owner
now normalizes compiler provenance after authenticating its original input tables
and rows: output records retain actual compiler leaves, frozen bases are added with
checked arithmetic, and maps compose as parent-map[child-map[raw]]. Canonical tables
are linked once from the original inputs. Complete input pool lengths still set the
next input's base, including resources appended by earlier body activation.
Already-flat inputs preserve their original staging without normalization copies.
Private publication rejects non-leaf retained records.

The ordered original input vector remains alive for the entire transaction, before
and after PublicationSet lock release and metadata assembly. This is necessary when
the caller transfers the last intermediate-program reference. Published output
retains only the leaves; intermediate programs expire after publication. Descendant
provenance/maps are immutable, and mutable original tables are read under their
existing total-order publication locks. No compiler callback runs in this scope.

Nonzero-offset, real compiler coverage exposed further relocation defects. The
private deferred FUNCTION_ID now rebases both immediate and target_function.
Capture type resources use the same frozen type map as body roots, through a new
private vector that leaves registry-owned compiler results unchanged. Storage
location and resource bases are established before generation-job lookup, so cached
job completion does not depend on invoking a lowerer callback again.

Eager and deferred linking share relocate_function_types for value/local roots,
typed terminators, aggregate primitive layouts and layout-bearing nominal/variant
host results. Scalar host ABI identities remain in their own domain. Both paths
reuse captured layout plans. The existing CheckedAggregateLayoutPlan owns one
immutable representative node per aggregate layout, permitting bounded reverse
lookup instead of scanning the full graph per field. Invalid identities reject
before canonical publication. No new persisted artifact section, runtime owner,
selector, graph reconstruction or whole-function eligibility cache is added.

The design-before-implementation and all failures are retained in
`docs/plan/evidence/nested-lowering-storage-20261015T023217Z/`. The maintained product
suite now links the same compiler-only vj_core library as the ordinary product to
exercise real CheckedSourceOwner lifetimes. Coverage includes returned arrays and
records, variants, globals, mutable shared captures, nonzero storage/type/layout
placement, sole-owner transfer, completed compiler jobs, component reuse, optimized
publication, artifact roundtrip, 801 allocation-failure points and eight concurrent
child materialization/link transactions with asserted literal/capture growth.
These are scoped correctness checks, not prepared performance workloads. Consult
that cohort's acquisition-state for completed current-producer gates. Full HTTP/
Blog, external export identity, logical global IDs and quantitative acceptance
remain separate requirements. Runtime performance benefit and Node.js ratios are
unknown; no new Node.js acquisition is authorized before the full correctness gate.
