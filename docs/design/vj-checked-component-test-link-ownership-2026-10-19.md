# Checked component test link ownership

This is a dated test-build decision record. It proposed linking selected
component GC/scheduler executables with `vj_core` after a guarded link failure.
The current `engine/cpp/CMakeLists.txt` explicitly delegates product builds to
`scripts/maintenance/vj_build.sh`; the former CMake recipe names and their
acceptance results do not describe the current build path.

No current component link failure or qualification is asserted by this record.
Use the maintained build scripts and registered tests for present behavior.
