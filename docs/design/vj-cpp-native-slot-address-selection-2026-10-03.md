# Native Slot Address Selection

## Current implementation

The ARM64 direct emitter forms a base-plus-immediate operand when the byte offset is aligned to the access width and the scaled index is at most 4095. Otherwise it loads the byte offset into a scratch register and uses an indexed address. Value-word loads/stores and initialization-byte accesses use this helper in [component_baseline_code.cpp](../../engine/cpp/src/component_baseline_code.cpp#L73).

The x86-64 direct emitter uses base-plus-displacement memory operands for slot words and initialization bytes in [component_baseline_x86.cpp](../../engine/cpp/src/component_baseline_x86.cpp#L202). This note does not claim x86 execution or unwind qualification.

## Verification scope

The cited 2026-10-03 archive is absent from this checkout. Its instruction counts, timings, workload results, and test totals are unverified historical claims. A focused search of maintained tests did not locate the stated slot-index boundary fixtures at 4094/4095/4096/8191/8192. No cross-platform correctness or performance conclusion is drawn here.
