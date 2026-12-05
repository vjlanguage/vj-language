# C++ Checked Program Ownership and Ordinary Run Artifacts

Status: historical design direction. Checked table serialization and explicit
artifact encode/decode now exist. This record's remaining proposal concerns
complete portable program ownership, identity inputs, and ordinary-path
integration; it does not claim those goals are implemented or measured.

## Problem and evidence boundary

The dated five-policy/two-profile comparison reports passing initial floors for
cold-source execution, sustained reads, and persisted writes. It is not a current
measurement and does not qualify valid-artifact startup. Explicit artifact
encode/decode exists; default product selection and current-input identity
validation for ordinary reuse remain separate integration questions.

The remaining cache lifecycle work is not evidence that it explains request CPU
difference, and it cannot improve an empty-cache measurement by relabeling a
warm run. The linked comparison and source-path audit are dated records.

## Current owner findings

The current owners are the named production files below. The dated identity
manifest is not present in this checkout, so this record makes no claim that
its earlier source snapshot is independently reproducible.

| Owner | Current behavior | Required change |
|---|---|---|
| `CheckedCompilationGraph` | Borrows checked semantic sessions and import declarations; validates imported bodies before lowering | Capture input/dependency identity while the compilation session is live |
| `CheckedSourceProgram` | Owns checked tables and compilation-owned literal bytes; execution binding creates fresh strings and roots in a `ValueStore` | Separate remaining process-local execution identities from immutable checked data |
| `CheckedExpressionCfg` string lowering | Emits a program-local literal identity; runtime binding validates it and derives handle-bearing execution instructions | Covered by current source lowering and artifact table codec |
| `CheckedAggregateLayouts` | Binds layout identities to one `ValueStore` and rejects lookups through another arena | Represent these identities as portable program-local references before runtime binding |
| `CheckedTypeGraph` | Owns cyclic type nodes and derived canonical representatives | Validate decoded nodes and recompute representatives through the same owner used by source capture |
| `CheckedFunctionTables` and CFG views | Own numeric vectors but expose borrowed pointer-bearing ABI views | Preserve numeric data; construct views only after final storage placement |
| `cpp_product_runner.cpp` | Lowers source and then binds hosts, execution policy, scheduler, and resources | Accept one admitted immutable program regardless of its source producer |

In particular, copying `VjCppScalarCfgProgramViewV2`, a `VjValue` payload, or a
layout owner's arena identity to disk is invalid. Those records are not a wire
format. Globals are initialized by execution; their final application values
must not become the next process's initial state.

## Mature mechanisms and selection

The original research source identity manifest is absent from this checkout.

| Mechanism | Problem solved and cost | VJ decision |
|---|---|---|
| [Go action/output cache](https://github.com/golang/go/blob/6f5c275ebdc454197fff5f1496521c8f81e20eef/src/cmd/go/internal/cache/cache.go) | Separates the identity of a repeatable computation from the digest of its output; input hashing and disk storage cost work | Use distinct input and payload digests; do not use mtime as proof of unchanged source |
| [Go build action identity](https://github.com/golang/go/blob/6f5c275ebdc454197fff5f1496521c8f81e20eef/src/cmd/go/internal/work/exec.go) | Includes toolchain, compilation settings, input files, and dependency build identities; conservative changes miss the cache | Include the compiler/checker and host contract plus the complete static graph and resolution inputs |
| [V8 serialized code validation](https://github.com/v8/v8/blob/25f453581b58b3fe13111b2ac148b66ef360b27c/src/snapshot/code-serializer.cc) | Checks version, flags, source identity, snapshot compatibility, payload length, and configured checksum before deserialization | Validate the header and compatibility before decoding; require payload digest checking unconditionally |
| [Node module compile cache](https://nodejs.org/api/module.html#module-compile-cache) | Reuses compilation between processes; creation can slow the first load and reuse is version constrained | Measure empty-cache publication overhead and valid-artifact admission separately; disclose the pinned Node version and enabled mechanism |

The explicit `CheckedProgramArtifact` codec and loader now serialize checked
program tables, including literal bytes. This does not establish a complete
portable immutable owner, current-input identity validation for ordinary cache
reuse, or default ordinary-run artifact selection. Preserve a shared execution
admission boundary for those remaining goals.
The design rationale still excludes AST/semantic pointer graphs and machine code
from the initial portable representation: AST serialization retains frontend
coupling, while machine-code serialization adds target features, relocations,
code-memory ownership, and per-policy differences. The explicit artifact API
still requires runtime binding and policy-specific compilation. Measure those
costs before claiming a startup benefit.

## Ownership and data flow

Portable checked program data is intended to feed one execution admission owner.
It would contain checked tables, type and host identities, and literal bytes;
the execution owner would provide a fresh value store, roots, process-bound
layouts, and ABI views. Literal identities already cross source lowering and
table serialization. Aggregate primitive operations use plan indices validated
against the checked type graph; runtime host completion can still carry bound
layout identities. Runtime state and mutable globals stay outside persistent data.

## Remaining identity boundary

The explicit checked artifact carries a producer build identity, source path,
integrity digest, checked-table sections, and complete construction catalog.
Dependency providers are admitted through semantic owner fingerprints and
artifact content checks. This is not a current-input cache key for an ordinary
source run: import resolution, source contents, entry selection, manifests, and
compiler/host contracts still need one shared identity contract before automatic
reuse can be claimed.

The design choice remains a local compiler-managed cache rather than a general
source-free executable distribution interface. Integrity detects payload
corruption; it does not prove an untrusted artifact was produced by the checker.
Revalidate current resolver inputs, including candidate precedence and
shadowing, against the bytes used by compilation. Reject stale or malformed
programs before host effects; do not use a `checked` marker as semantic proof.

## Format and publication choices

Keep explicit fixed-width wire fields and bounded decoding; reject malformed
sections and references before host effects. Reconstruct derived layout,
liveness, and root metadata through their owning algorithms. Publish complete
immutable payloads atomically; concurrent producers may duplicate compilation
but cannot expose partial artifacts. Ordinary cache failure should fall back to
source only when the source path itself succeeds.

## Remaining integration questions

- Can current source and explicit artifact admission share portable aggregate and
  host-completion identities while preserving all five C++ execution policies?
- What complete input identity should govern automatic reuse across source bytes,
  transitive imports, resolver precedence, manifests, and compiler/host contracts?
- Which ordinary-run owner should select and publish artifacts, including
  `--no-cache` and read-only behavior?
- Does artifact reuse improve cold startup after validation, binding, and policy
  compilation costs are measured separately from request performance?

The desired benefit is avoiding repeated frontend checking/lowering for identical
inputs. Source validation, decoding, canonicalization, binding, policy compilation,
and publication can offset that benefit. No latency reduction is estimated or
claimed until the equivalent matrix measures those owners. Cold-source regression
and request-performance regression are independent rejection conditions. Default
build/installation and broader workload qualification remain separate gates.

Rust sources, Cargo manifests, and Rust FFI are outside this implementation.

## Remaining process-bound aggregate identities

Current source ownership is mapped below. The portable identity proposal is not
implemented and has no warm-start score.

`CheckedSourceProgram::lower_impl` captures a `CheckedAggregateLayoutPlan` from
its checked type graph. Aggregate primitive CFG fields use plan indices, and CFG
admission validates those indices against descriptors reconstructed from the graph.
Runtime host completion binding can use `CheckedAggregateLayouts`, whose IDs are
scoped to a `ValueStore` arena. The artifact stores the checked graph and tables,
then reconstructs plan descriptors during admission. The unresolved identity work
is limited to runtime-bound host/layout values that cross the program/artifact
boundary; aggregate primitive plan indices already have a checked reconstruction
path. Ordinary source reuse remains unqualified. Rust is a
separate implementation scope.
