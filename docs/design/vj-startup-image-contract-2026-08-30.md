# Startup-image and checked-artifact boundary

The selected `vj` CLI emits `.vjp` program artifacts, executable binaries,
and semantic packs. It rejects `.vjimg` as a retired bytecode/startup-image
input. The accepted build output modes and rejection are defined in
`src/main.cpp`.

The active component artifact is `CheckedProgramArtifact`, read and hydrated
by the C++ product runner. The legacy bytecode runtime still declares the
separate `VjStartupImage` C API in `include/vj/startup_image.hpp`, implemented
in `src/runtime/startup_image.cpp`; that API is not the selected `.vjp`
component-artifact format or an executable `.vjimg` CLI lane.

The current CLI boundary is checked by
`scripts/checks/runtime/check_vj_retired_startup_image_cli.py`.
