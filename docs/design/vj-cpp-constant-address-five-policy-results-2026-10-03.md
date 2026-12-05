# Native Slot Address Result Record

This dated report combined a five-policy performance matrix with native slot-address selection. Its cited evidence directory and retained products are absent from this checkout, so the numerical results, test totals, and acceptance claims are unverified and removed.

The ARM64 baseline emitter uses an immediate base displacement when it is width-aligned and its scaled index is at most 4095; otherwise it materializes the byte offset in a scratch register and uses a register-indexed address. The x86-64 emitter uses encoded displacement operands for checked slot accesses. Owners: [ARM64 emitter](../../engine/cpp/src/component_baseline_code.cpp) and [x86-64 emitter](../../engine/cpp/src/component_baseline_x86.cpp).

The implementation path confirms the immediate/fallback mechanism; this note does not claim cross-platform execution coverage or a measured performance gain. See the [slot-address design record](vj-cpp-native-slot-address-selection-2026-10-03.md).
