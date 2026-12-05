# Cold admission of checked precompiled code

`ComponentExecutionTiers` allows an enabled AOT package to use its already
published native catalog without consuming runtime hotness. Ordinary owners
remain feedback-gated; AOT availability does not make JIT or trace candidates
hot. Native execution stays disabled through initialization, and retired owners
cannot re-enable it. See `component_execution_tiers.hpp` and the registered
`cold_aot_uses_packaged_code_without_hot_feedback` regression in
`component_product_session_test.cpp`.

The 2026 qualification record links final producer and scoped Fast/Safe and
service evidence in `docs/plan/vj-final-goal-audit-2026-10-18-cold-aot.md`. It
reports no performance acceptance and does not close goal-wide gaps. The earlier
SIGSEGV investigation is historical and should not be treated as the current
implementation behavior.
