# Selected C++ release content and build identity

Status: implemented content declaration and read-only inspection; two fresh native
products pass scoped identity and source-behavior gates. Actual release staging,
dependency relocation and production cutover remain unqualified. Rust is unchanged.

## Implemented contract

`scripts/build/release/cpp_release_content.py` declares the required selected
runtime files for each of the five strategies and four Linux/macOS release
targets. Both source layouts are explicit: normal installation and nested release.
The inspector requires a caller-supplied root and records file sizes and SHA-256
hashes. It rejects missing files, escaped paths, nonexecutable commands, differing
`vj`/`vj-compiler` images, and undeclared or symbolic-link standard-library files.

Every selected product requires three commands (`vj`, `vj-compiler`, `vj-server`)
and exactly 21 files under `cpp-runtime/stdlib/std`. The typed-slot interpreter
requires no compiler provider. Trace JIT requires the trace provider; native,
tiered and AOT require the native provider. Providers use `.dylib` on macOS and
`.so` on Linux. Ordinary installations source them from `lib/vj`; nested release
installations source them from `lib`. The declared staged destination is `lib/vj`,
which the existing product loader already supports.

This selected contract does not require the retired Express standard-library tree, module packs or
`libvj_stdlib_native.o`. Current C++ builds intentionally omit legacy native
standard-library generation. It is not yet consumed by the existing staging and
stage-content checker. Their replacement must use this contract together with
accepted public tooling and transitive dependency contracts, without silently
restoring the legacy content list.

## Build identity

The ordinary C++ `build-info` query now adds `startupPolicy`, derived from the
same compile macro as the execution path. `eager` and `reachable` identify IR
construction policy; neither weakens complete pre-effect semantic checking.
The query remains before frontend/runtime initialization and keeps the existing
`vj-build-info/v1` schema and `executionSolution` field.

Consumers of this extensible identity record must tolerate additional fields.
Historical evidence scripts using exact two-field dictionary comparisons remain
bound to their retained older products. Reusing them for a new acquisition requires
a fresh expected identity contract; do not edit sealed historical evidence.
Strategy/startup metadata alone does not authenticate target, revision, provider,
server, standard-library identities or relocation.

## Verification

[Evidence and receipts](../plan/evidence/cpp-production-content-identity-2026-10-04/README.md) (unavailable)
retain:

- Four component test methods, including 40 strategy/target/layout combinations,
  six negative filesystem conditions and exact owned-source inventory matching.
- Inspection of all five retained macOS products: every required file hash matches
  its historical product manifest. These are historical binaries, not fresh
  five-strategy builds or new performance results.
- Two fresh guarded native-baseline ReleaseFast products, one for each startup
  policy. Both builds terminate with exit zero; both required-content inspections
  pass. Complete build transcripts remain in tool history rather than this archive.
- Eight normally retired real CLI processes: identity query, compiler identity,
  ordinary-source database write/rollback/commit/close, and uncalled invalid-body
  rejection for each startup policy. Both reject the return-type mismatch before
  the user-visible output marker can execute.
- Unchanged hashes for all 3,399 baseline Rust/Cargo files. This check does not
  independently rediscover the file set.

The Python schema typing review finding was resolved with concrete `TypedDict`
definitions and annotated public APIs. Generic, Python and C++ reviews pass with
the historical exact-dictionary compatibility boundary documented above.

## Remaining work

Bind per-target build receipts to the actual selected content, replace release
staging and verification together, and qualify rewritten dependency identities
after relocation. Validate extracted packages and installed public commands before
changing the default or retiring their existing owners. REPL/debug execution,
valid-artifact startup, broader workloads/targets and the retained four scored p95
failures remain open. No new benchmark score or runtime improvement is claimed.

Backend value is a deployable, verifiable selected runtime. Agent value is explicit
content and identity checks. Placement is build/release tooling and CLI metadata;
no language feature is added. Complexity is a small closed manifest and inspector,
with remaining staging, dependency and identity obligations stated explicitly.
