# Incremental Package Owner Format

Status: design contract for the replacement package pipeline. This document is
not an implementation claim.

## Purpose

The source startup trace shows that VJ reconstructs the application package
graph and re-admits dependency owners on every source launch. The replacement
must persist a package owner once and reuse it only when its complete semantic
contract is still valid.

## Package record

Each package record contains:

- canonical package identity and format/ compiler/runtime ABI versions;
- the ordered source file list and a content digest for every file;
- dependency identities and the public interface fingerprint of each dependency;
- complete type graph and layout tables;
- function descriptors, checked bodies, capture layouts, and stable local symbols;
- direct and cross-package relocation records;
- body, type, capture, CFG, and caller certificates produced by the same admission;
- ownership metadata needed to attach the package to a linked execution closure.

The package identity is stable for the package path. Source and interface
fingerprints determine validity; changing a source file creates a new package
generation without mutating an older owner.

## Load and invalidation

1. Read and authenticate the package record and its artifact digest.
2. Verify compiler/runtime/format identities.
3. Verify source content fingerprints and dependency interface fingerprints.
4. Verify every certificate against the decoded tables, including CFG block
   ranges, terminators, capture layouts, opcode operands, and relocation
   caller ranges.
5. Reuse the immutable owner only after all checks pass.

An invalid dependency invalidates only its reverse dependent closure. Unchanged
owners remain available to the next compilation. A failed check falls back to
ordinary source admission and never partially reuses an owner.

## Boundaries and ownership

The package owner owns its type graph, layouts, literals, globals, bodies, and
certificates. The linked closure owns only identity-to-owner bindings and
relocations. No linker operation may concatenate or mutate an admitted owner.
The runtime owns task, frame, object, and code lifetimes separately from package
publication.

## Source-cold publication transaction

The current source lane still performs two publication steps when an installed
dependency is present: it publishes the application owner to obtain local
certificates, then links that owner with the dependency and publishes the
closure. A wrapper that calls both operations is not a single transaction and
does not remove the first admission.

The replacement transaction has four explicit inputs:

1. the complete checked application graph and its source identity;
2. authenticated immutable dependency owners;
3. the cross-package symbol and relocation manifest;
4. the selected baseline tier.

It produces one immutable application owner and one immutable linked closure
owner before either becomes visible to the runtime. The application is admitted
against the final linked type graph exactly once. Dependency certificates may be
reused only per owner after identity, table address, certificate address, and
generation digest checks succeed. A missing or invalid certificate invalidates
that owner and triggers one conservative admission for the affected package;
the linker must not silently downgrade the entire closure to repeated admission.

The transaction invariants are:

- no runtime-visible owner exists between application admission and closure
  publication;
- source and dependency tables remain immutable after admission;
- all direct-call relocations are authenticated against the final linked type
  graph before publication;
- failure releases the complete unpublished transaction and leaves prior owners
  untouched;
- a later tier can replace code pointers, but cannot rebuild package identity,
  type layout, or ownership facts.

This follows the immutable export-data and crate-metadata boundaries used by Go
and Rust, while taking the JVM/LuaJIT rule that linking and tier publication
must operate on an already authenticated owner. It is a design contract, not an
implementation or performance result.

## Implementation order

1. Introduce the source-cold publication transaction above and make its
   per-package certificate inputs explicit.
2. Add an authenticated provenance section to the existing linked artifact
   codec without changing execution semantics.
3. Add a complete certificate verifier and make owner reuse depend on it.
4. Persist per-package records and construct closures from immutable owners.
5. Add reverse dependency invalidation and source-cold reuse tracing.
6. Retire repeated package discovery/admission only after correctness and
   equivalent startup measurements pass.

## Current implementation boundary

The linked artifact owner section now emits VPO3 compact owner indexes for
ordinary executable artifacts. The index stores ordered package identities and
bounded function counts; the enclosing artifact digest authenticates the
index, while complete owner generations belong to the package store. VPO1 and
VPO2 remain readable for migration, and direct in-memory VPO2 decoding still
supports strict per-owner generation-digest verification. This is the first
separation between the executable image and the persistent package store; the
source-indexed reverse-dependency store described above is still pending.

## Acceptance

The implementation must reject edited sources, changed dependencies, compiler
ABI changes, malformed certificates, truncated records, and stale closures.
For an unchanged VJBlog source tree, a second ordinary `vj run` must show zero
source package discovery and zero dependency admission while preserving the
full HTTP correctness contract. Source-cold and artifact startup remain
separate measurements.
