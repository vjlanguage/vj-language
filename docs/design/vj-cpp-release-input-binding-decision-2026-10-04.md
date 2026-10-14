# Selected C++ release input binding

Status: implementation decision. Formal release acceptance remains incomplete.

## Root cause and boundary

Nested release builds own independent target/configuration prefixes. Their product
root additionally contains the declared release subpath. The outer build prefix
cannot identify child products by appending a target name. Directory discovery
also cannot establish configuration or file identity.

The selected route will consume an explicit target-to-product-root map captured
from each actual CLI, containing its embedded build configuration and all required
runtime file hashes. The stage owner revalidates the map before copying. A source
root mismatch, changed file, mismatched selection or missing configuration is an
input failure, with no fallback to a legacy root or a filesystem search.

Build identity adds target name/triple, optimization mode, linkage, sanitizer and
LLVM availability to the existing additive `build-info` object. These fields are
build facts, not proof of a clean revision. The input receipt binds exact bytes;
source provenance belongs to the authenticated build acquisition and cannot be
inferred from a Git revision when the worktree is dirty.

## Ownership and sequence

1. The existing Zig build owner embeds configuration in the selected C++ CLI.
2. Release input capture receives explicit roots and verifies native identity and
   content. This initial capture is native macOS only, matching the existing
   qualified relocation owner; unsupported targets fail explicitly.
3. The normal staging entry consumes selected input records through the same
   relocation owner. Runtime receipt scope remains explicitly limited.
4. Formal package checks continue to reject a runtime-only stage. Public tooling,
   artifact loading, target acceptance, signing and workload gates must be
   implemented before changing this scope or the default owner.

No source/runtime cache, prepared path, Rust edit or standard-library change is
part of this slice. The backend benefit is deterministic deployment; the agent
benefit is machine-checkable ownership. Placement is build/release tooling.

## Build receipt owner

The selected native macOS Zig graph emits `CPP-BUILD.json` after its required
installed runtime inputs exist. Both `vj-compiler` and full install admit this
step. The receipt compares graph-resolved identity with the actual installed CLI
and hashes the explicit runtime content. It accepts neither formal release nor
clean source provenance. Rebuilding atomically replaces the current product's
receipt; evidence acquisitions archive their own immutable copy. Unsupported
platforms do not receive an inferred native receipt.
