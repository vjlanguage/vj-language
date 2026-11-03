# Explicit header inputs for Zig C++ compilation

Status: dependency boundary and acceptance recorded before implementation.

## Reproduced failure

The borrowed-local regression passes with the changed runtime header, but the
guarded `vj-compiler` target still installs producer `1c173ff5...`. An explicit
`--summary all` audit reports the executable compile as cached. Its whole-build
manifest contains translation units and libraries but omits project headers.
The cached `cpp_product_runner.cpp` object manifest still names the preceding
327706-byte frame header, while the current header is 328032 bytes. Exact
manifests and failed acquisition records are retained under
`docs/plan/evidence/current-borrowed-local-transfer-20261025T1/`.

This exposes a missing dependency at the aggregate C++ compilation boundary.
Passing tests rebuilt after editing their source cannot qualify a CLI that
remained cached. No service improvement is accepted from the interrupted run.

## Decision and alternatives

The [Zig build graph](https://ziglang.org/learn/build-system/) requires explicit
producer/dependency relationships. The existing native macOS compiler owner uses
per-TU depfiles and negative include-lookup namespaces. Linux uses Zig's C++
compilation owner and must also bind project header changes to its aggregate
compile key before per-TU dependency validation can be reached.

Keep the existing compiler, flags, linker, target roots and per-TU cache. Generate
one C++ source input containing only a digest comment and a compile-time
assertion, with no runtime symbols. Attach it through the shared executable/archive recipe owner.
Changing a header changes the aggregate input; unchanged translation-unit flags
allow its ordinary Clang dependency cache to reuse unaffected objects. No runtime
symbol, code selector, compatibility adapter, cache purge or timestamp mutation
is introduced. This is a build dependency declaration, not runtime behavior.

Apply the contract to C++ modules reachable through the common owner, including
the CLI, compiler core and component tests. Do not qualify a header-only change
with a potentially stale test executable. Native macOS keeps its existing owner.
Do not change architecture namespaces, build options or semantic package identity.

## Invariants and failure

- Hash ordered relative paths, header bytes and symlink identities from explicit
  project include roots, including absent roots and include lookup names.
  Repeated configuration with unchanged inputs must produce identical bytes.
- The generated translation unit contains only a comment and a compile-time
  assertion, and introduces no
  function, object, ABI, public option or runtime configuration.
- Reuse one generated input per build graph; attach it at most once per C++
  module. Visit linked compilation modules without cycles or duplicate inputs.
- Input enumeration or hashing failure aborts configuration. Directory alias
  edges are represented explicitly and never traversed repeatedly. A changed, added,
  removed or retargeted header must change the aggregate key. Per-TU dependency
  checking remains responsible for precise object reuse after aggregate admission.
- Use the guarded build lock and existing architecture-specific caches and
  install roots. Evidence records remain outside caches. Do not delete active
  builds, cached evidence or old accepted producer identities.

## Acceptance

Use a declared, bounded tiny Linux x86 fixture to reproduce initial build,
link-only rebuild, then header-only change; validate executable exit values at
each step. Verify the dependency fix, an unchanged cache-hit rebuild, and header
add/remove/retarget digest behavior. Preserve failing commands before the fix.
The fixture needs isolated cold state; cap its local generated products at
128 MiB, use the maintained x86 global cache, retain reports outside the fixture,
and retire the disposable fixture under the repository build lock.

Then rebuild the ordinary maintained product and require a changed CLI producer
hash for the already implemented runtime change. Run product/cursor/code-memory
checks and equivalent service acquisitions on that exact installed producer.
Retain source, package, controller, compiler and artifact identities. Independent
runtime/performance acceptance and ARM qualification remain open.

Backend and automation benefit is reliable incremental delivery of runtime fixes.
Agent verification benefits from test/product source agreement. Placement is the
build dependency owner. The digest adds bounded configuration I/O and a trivial
translation unit; actual build-time improvement remains unknown.


## Negative include lookup qualification

The tiny installed-tool regression reproduces the stale header-only result:
expected exit 3, actual exit 2 after a link-only rebuild. The aggregate input
repairs that positive dependency and preserves no-op and unrelated-TU reuse.
It also exposes a second missing dependency: adding an earlier value.h leaves
Clang's cached object using the old later header (expected 9, actual 4).

Bind a second, namespace-only digest to each affected C++ module's include argv.
Generate an actually empty include directory through its own WriteFiles producer
and filtered directory copy, independently of the content-digest TU producer.
Member additions/removals and symlink retargeting change its path and therefore
revalidate object lookup. Content-only edits keep that path and all ordinary TU
arguments stable. The directory contains no marker header and cannot change
__has_include results. Never combine the two identities in one directory producer.
The shared project roots are include, src, engine/cpp, engine/include and
third_party; generated compiler resources retain their original producer edges.
The digest records directory aliases and unresolved symlink cycles as explicit
graph edges. It hashes each reachable directory once per root, rather than
following an infinite tree. This is necessary for existing vendored filesystem
fixtures; actual include validity remains the compiler owner's responsibility.
