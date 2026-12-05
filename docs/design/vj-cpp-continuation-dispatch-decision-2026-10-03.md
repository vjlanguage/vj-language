# Native Continuation Dispatch

The ARM64 baseline emitter validates the checked block index and dispatches through an in-function relative label table. It also uses the table-jump helper for aggregate child selection. Phi predecessor selection remains a comparison chain. The x86-64 baseline emitter uses comparison-based block and phi dispatch; the ARM64 table encoding is not evidence of x86 table support.

Owners: [ARM64 baseline emitter](../../engine/cpp/src/component_baseline_code.cpp) and [x86-64 baseline emitter](../../engine/cpp/src/component_baseline_x86.cpp). The ARM64 table helper and block-table assembly are source implementation details; this note does not claim independent test coverage for every bounds, hole, relocation-range, or unwind case.

The former design described a proposed table policy as implemented across block, resume, and phi dispatch on both targets. Current source does not support that claim. Its cited 2026-10-03 measurement archive is unavailable, so no performance or fixed-workload acceptance result is retained here.
