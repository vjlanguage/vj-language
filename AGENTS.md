# VJ workspace

Use the [current architecture map](docs/design/vj-current-architecture-2026-11-09.md) to find implementation owners; treat dated checkpoints as historical evidence. Fix defects at their owning boundary and replace an implementation only after semantic and workload gates pass.

Verify behavior against current source and maintained tests. Qualify only the implementation, target, and workload exercised. Use `scripts/maintenance/vj_build.sh` for ordinary Zig builds; keep target and configuration identities separate. Measure performance on native ARM64 and use Docker on Intel hosts for correctness only.

Before isolated build or measurement work, record the owner, target, budget, retained inputs, and retirement criteria. Store raw evidence under `docs/plan/evidence/`; retain failed runs and verified snapshots with provenance. Verify archives before releasing disposable products under the build lock.

Use lowerCamelCase for VJ filenames, modules, functions, and values; use PascalCase for VJ types. The camelCase checker covers selected scopes, so apply the convention elsewhere too. Write project documentation in English and preserve literals required by tests, contracts, or product copy.

Create persistent repository indexes only when requested.
