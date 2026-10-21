# VJ Blog worker owner acquisition

The current ReleaseSafe binary passed the VJ-only background worker owner
acquisition across source, checked-program, and AOT lanes. Each lane verified
production-without-admin behavior, schema and seed preservation, due and future
publication, idempotence, timer-loop signal shutdown and close, active native
UPDATE cancellation with rollback, and missing-schema diagnostics with the
expected nonzero exit.

The acquisition consumed the sealed Blog seed and did not start Node or score
performance. Its 7,003,737-byte expanded evidence cohort was independently
sealed and archived before source release. Cross-runtime worker equivalence and
the full replacement gate remain open.
