# VJ workspace

Use the [current architecture map](docs/design/vj-current-architecture-2026-11-09.md) to find owners. Treat dated documents as historical unless current source and tests confirm their claims. Fix defects at their owning boundary; replace an implementation only after its relevant semantic and workload gates pass.

Verify behavior against current source and maintained tests. Scope each qualification to the implementation, target, and workload exercised. Use `scripts/maintenance/vj_build.sh` for ordinary Zig builds. Measure performance on native ARM64; use Docker on Intel hosts for correctness only.

Before isolated build or measurement work, record its owner, target, budget, retained inputs, and retirement criteria. Store raw evidence under `docs/plan/evidence/`, retain failures with provenance, and verify archives before releasing disposable products under the build lock.

Use lowerCamelCase for VJ names and PascalCase for VJ types where the camelCase checker does not cover the source. Write project documentation in English and preserve literals required by tests, contracts, or product copy.

Create persistent repository indexes only when requested.

## Public VJ language distributions

Build from source privately. Ship only bin/vj, bin/vj-run, bin/vjpm, required compiled libraries, linker and binary standard-library packages, version, licenses and runtime inventory. Never distribute implementation source, headers, examples, syntax references, tutorials, repository docs or source archives, including inside other payloads. Publish learning material separately on the documentation site. Reject unapproved files before packaging and publication. Verify each extracted archive outside the checkout with no source tree available. Block release on failure.
