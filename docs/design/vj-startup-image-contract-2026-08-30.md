# Startup image boundary

<!-- VJ-DOC-SCOPE: current implementation map; reviewed 2026-12-05 -->

The CLI has two `.vjimg` lanes. `--emit startup-image` writes a linked program
artifact; `--emit prepared-startup-image` also stores explicitly selected
relocatable state and requires a deserialize-main entry. These artifacts do
not represent a serialized live VM heap or V8-style startup snapshot.

`CheckedProgramArtifact` owns the current artifact format, producer/content
identity, checked program tables, and optional native image codec. Native code
relocations use semantic indexes into immutable checked-program data rather
than process addresses. Runtime selection and restore are implemented in
`src/main.cpp` and the C++ product runner.

Maintained probes cover header rejection, state relocation and resource
rejection, restore ordering, fresh-process relocation without source/compiler
phases, size limits, and native-image boundaries:

- `scripts/checks/stages/check_vj_startup_image_clean_process.py`
- `scripts/checks/stages/check_vj_startup_image_header_fields.py`
- `scripts/checks/stages/check_vj_startup_state_relocation_boundary.py`
- `scripts/checks/runtime/check_vj_startup_image_restore_order.py`

These probes establish artifact and restore behavior only. They do not establish
VJBlog rollout, broad source/image equivalence, or startup-performance gains.
