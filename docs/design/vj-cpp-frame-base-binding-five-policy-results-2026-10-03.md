# Native Frame Binding Result Record

This dated report originally described five-policy measurements for ARM64 frame-base binding. Its cited raw archive is absent from this checkout; the performance tables, acquisition counts, and acceptance totals are unverified historical claims and are removed.

The current ARM64 baseline emitter saves and restores its callee-saved register set in the shared entry and exit paths, retains the frame, cursor, and control owners in registers, and addresses canonical frame storage through the bound words and initialization pointers. Source owner: [component_baseline_code.cpp](../../engine/cpp/src/component_baseline_code.cpp). This source confirms the implementation shape but does not establish an independent x86 execution or unwind qualification.

The [frame-base design record](vj-cpp-frame-base-binding-decision-2026-10-03.md) remains the broader ABI contract. No performance gain is claimed here.
