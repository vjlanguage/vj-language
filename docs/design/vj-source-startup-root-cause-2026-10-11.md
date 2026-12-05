# Source compilation and startup owners

<!-- VJ-DOC-SCOPE: current implementation map; reviewed 2026-12-05 -->

The ordinary source path discovers and admits modules through
`PackageCompilationSession`, implemented in
`include/vj/package_compilation.hpp` and
`src/module/package_compilation.cpp`. It shares the `VJModuleLoader` cache and
coordinates deferred body completion and package ownership. This remains a
migration seam; it is not a single immutable checked execution image.

Artifact startup is a separate path. `CheckedProgramArtifact` owns its format
and checked tables; `CheckedComponentProgram` hydrates runtime owners. Source
compilation and artifact hydration are selected in `src/main.cpp` and the C++
product runner. The selected CLI rejects retired `.vjimg` inputs; the legacy
runtime `VjStartupImage` C API is a separate bytecode lane. See
[`vj-startup-image-contract-2026-08-30.md`](vj-startup-image-contract-2026-08-30.md).

Use these maintained probes for current behavior:

- `scripts/checks/stages/check_vj_startup_trace.py`
- `scripts/checks/runtime/check_vj_retired_startup_image_cli.py`

The 2026-10-11 startup and import-loader measurements linked by the earlier
diagnostic are unavailable in this checkout and remain historical evidence.
