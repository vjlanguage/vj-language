# VJ workspace

Work on the requested task. Treat retired queues and historical documents as records. Use [current source state](docs/design/vj-current-state-2026-10-02.md) to identify the implementation owner and [product direction](docs/design/vj-agent-first-direction-2026-10-02.md) to review functional changes. Fix defects at the owning boundary. Retire an implementation after its replacement passes the applicable semantic and workload gates.

Use `rg` for focused searches and `ast-grep` for structural matches. Verify definitions and callers in source. Exclude generated output, caches, vendor trees, and evidence snapshots unless the task needs them. Create persistent repository indexes only when requested. Run terminal checks directly and preserve their stderr and full output.

Use `scripts/maintenance/vj_build.sh` for ordinary Zig builds. Keep target and configuration identities separate across builds, tests, and evidence. Run each test module in its own process with fresh mutable state and lease fixed resources. Qualify only the implementation, target, and workload exercised. Measure performance on native ARM64. Use Docker for basic correctness on Intel hosts.

Record the owner, target, budget, retained inputs, and retirement criteria before acquiring isolated build or measurement state. Write raw evidence under `docs/plan/evidence/` outside build caches. Retain failed runs and verified immutable snapshots with their provenance. Verify archives before releasing disposable products under the build lock.

Use lowerCamelCase for VJ filenames, modules, functions, and values, and PascalCase for VJ types. Follow local implementation conventions. Write project documentation in English, retaining literals needed by tests, contracts, and product copy. Label historical results and proposals.
