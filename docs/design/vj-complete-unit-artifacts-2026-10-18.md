# Complete-unit artifact ownership and provider composition

Status: implementation contract before code; package acceptance remains failed.

## Baseline, comparison and placement

The current package gate accepts 46 successful commands and five expected
rejections, then rejects overlapping flat providers. Source capture already owns
complete canonical construction units, but v16 discards that catalog. Flat-table
hash equality cannot select once-only transitive globals or initializers.

Choose bounded complete-unit transport as construction authority. Preserve the
existing checked executable tables, facts and runtime image as a derived execution
layout, not an independent data owner. Reject old versions rather than retaining
an adapter. Do not choose a larger flat provider or deduplicate individual bodies.
LLVM's [bitcode framing](https://llvm.org/docs/BitCodeFormat.html) motivates bounded
nested records; [LTO symbol preservation](https://llvm.org/docs/LinkTimeOptimization.html)
motivates keeping original construction identities across optimization. These are
comparisons, not claims that LLVM supplies VJ's ownership checks.

This belongs in the checked compiler/artifact core: backend and automation packages
need once-only mutable state, exact exported identities and reproducible rebuilding.
Agent verification benefits from explicit catalog/layout mismatch diagnostics.
Complexity is one bounded catalog codec, derivation verification and common whole-unit
selection. Expected performance improvement and startup cost are unknown.

## Format and invariants

- Artifact v17 replaces VSO1 in section8 with VCU1: magic, checked-generation policy
  (baseline or current deterministic optimized), bounded unit count, reserved zero,
  and the 32-byte construction primary package in a 48-byte header, followed by
  bounded length-prefixed VSU2 units. Existing outer integrity and producer
  checks remain; checksums are not provenance. Each nested unit and aggregate body
  and reference population obey current limits. Reject empty, duplicate, truncated,
  oversized, reserved, unknown-policy and trailing records.
- Canonical units contain complete data, local checked types, original bodies and
  exact logical references. Persisted selected units cannot overlap. References
  resolve through the same CheckedStorageUnit::link boundary as source capture.
- Preserve the explicitly declared primary package independently of physical body
  order. Package/export identities remain authenticated by semantic graph/file
  admission; no path, display name or storage hash can substitute for them.
- A flattened execution table must equal the exact complete-unit composition, or
  the result of the existing checked optimization pipeline for policy1. Decoder
  verifies this relation and the complete logical reference layout. It never
  trusts a rehashed flat table as proof of construction ownership.
- Initially derivation verification may replay checked transformations. This is
  correctness work with unmeasured cost, not a startup-performance acceptance.
  Any future cheaper verification must preserve this relation explicitly.
- Encoding a source embedding uses the same canonical construction boundary;
  it must normalize before emitting a persisted native image. A supplied native
  image cannot silently follow a different physical checked layout.
- Restored programs retain immutable catalogs privately before exposure. No unit
  references a program, analyzer, mutable runtime or compiler callback. Flat
  execution state and canonical construction units do not form a lifetime cycle.

## Concurrency, failure and migration

Catalog decoding and candidate linking construct private objects before publication.
No runtime initializers execute during capture, linking, admission or restoration.
Allocation/validation failure discards candidates and leaves admitted owners intact.
No compiler future is awaited under a source publication lock. Runtime schedulers,
GC roots, cancellation, fallback and shutdown retain their shared checked boundary.

Graph provider discovery retains exact admitted file fingerprints. Every provider's
restored canonical units and exports enter the common whole-unit linker, even for
one provider. Equal complete units select once; conflicts/partial overlap reject.
The dependency exposed to a new compiler closure is the canonical composition,
not the optimized placement of whichever artifact happened to load first.

Migration removes VSO1 and the flat-overlap selector guard when the replacement
passes its checks. Old artifact versions reject explicitly. Raw prior evidence
remains historical; new producer identities require fresh acquisition.

## Acceptance

- Roundtrip ordinary and optional AOT artifacts with canonical catalog retention,
  source-independent execution, globals, captures, literals, initializer-once and
  logical exports preserved.
- Reject malformed catalogs, narrowed limits, altered checked tables or metadata,
  inconsistent optimization policy and old versions after outer checksums are
  recomputed. A structurally valid changed execution value must fail derivation.
- Share actual transitive dependencies once across two providers. Verify source,
  program and AOT output/effects, then run complete package/invalidation coverage.
- Requalify Fast/Safe product/database/GC/scheduler checks and ordinary Express/Blog,
  cancellation and actual promotion on the new producer. Keep B1 original reset
  attribution independent. No new Node comparison until full correctness.

## Export-definition refinement from review

Comparing an execution export catalog after feeding the same rows into the unit
linker is self-referential. A same-signature target substitution can survive that
comparison. Complete construction units must therefore own their export definitions.
VSU2 extends bounded unit transport with canonical export rows. Source capture
assigns compiler-defined exports to their exact owned target bodies (the current
semantic function export contract). Linking derives exports only from selected
units; execution metadata is a compared projection, never the source of those
definitions. Unit equality includes the complete ordered export catalog, so shared
providers with conflicting definitions reject. External admitted-file fingerprints
remain a distinct provenance boundary. Existing VSU1 framing is retired, not adapted.

The construction catalog also persists its explicitly selected primary package.
Decoder composition uses that construction field, then compares the execution
metadata's primary/body counts independently. Export strings share the same unit
string budget as table strings; export rows share the bounded row population.
