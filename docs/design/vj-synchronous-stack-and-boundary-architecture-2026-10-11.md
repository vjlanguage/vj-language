# Synchronous call frames and scheduler boundary

Current C++ product jobs own a vector of logical frames. Authenticated direct
calls enter a child frame in the same `ComponentJobFrames` owner; async calls
also have a fused child-frame path that preserves the Task producer contract.
Native synchronous calls use several admitted fast paths and can fall back to a
managed frame. The proposed universal native stack ABI and one-turn execution
model are not established by this implementation.

Owners: `engine/cpp/include/vj/component_job_frames.hpp`
(`enter_admitted_call`, `enter_admitted_fused_async_call`,
`run_native_direct_call`) and `component_job_scheduler.hpp`. Registered product
tests include `native_call_partial_cursor_conserves_scheduler_quantum`,
`native_borrowed_reference_parameter_survives_call`, and
`checked_entry_admits_safe_native_callee`.

This source map establishes same-owner frame placement and current native-call
fallback structure. It does not establish zero generic executor re-entry for
all synchronous calls, a canonical ABI across all tiers, full lifecycle parity,
or performance gains. The October 2026 measurements and profile referenced by
the former proposal are not retained in this checkout and are not current
qualification.
