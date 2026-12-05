# VJ workspace

Treat retired queues and historical documents as records. Use the [current architecture map](docs/design/vj-current-architecture-2026-11-09.md) to identify the implementation owner; treat dated checkpoint documents only as historical evidence. Fix defects at the owning boundary. Retire an implementation after its replacement passes the applicable semantic and workload gates.

Create persistent repository indexes only when requested. Verify behavior against the current source and maintained tests; qualify only the implementation, target, and workload exercised.

Use `scripts/maintenance/vj_build.sh` for ordinary Zig builds. Keep target and configuration identities separate across builds, tests, and evidence. Measure performance on native ARM64; use Docker for basic correctness on Intel hosts.

Record the owner, target, budget, retained inputs, and retirement criteria before acquiring isolated build or measurement state. Write raw evidence under `docs/plan/evidence/` outside build caches. Retain failed runs and verified immutable snapshots with their provenance. Verify archives before releasing disposable products under the build lock.

Use lowerCamelCase for VJ filenames, modules, functions, and values; use PascalCase for VJ types. The VJ camelCase checker covers selected launch and Stage 11 scopes, so apply the naming rule outside those checked scopes too: `scripts/checks/language/check_vj_camelcase.py`. Preserve literals required by tests, contracts, or product copy. Label historical results and proposals.
