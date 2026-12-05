# Synchronous borrow authority

Status: rejected after a reported three-round equivalent-product comparison.

The report records source CPU regression of 4.99%, artifact CPU regression of
5.78%, and lower throughput. It says seven candidate source files were restored;
no synchronous-borrow capability is retained as the accepted implementation.
The comparison artifact is not present in this checkout, so these remain
attributed historical results rather than independently reproduced measurements.
Capability-specific CPU cost was not isolated.

The retired proposal acquired a move-only lexical capability to share frame and
scratch authority across synchronous helpers. Its detailed lifecycle, intermediate
review, test, and migration chronology is removed; those claims described rejected
candidate generations, not current source contracts.

Evidence pointer: [reported comparison and restoration](../plan/evidence/synchronous-borrow-performance-stage-1791597306442909000/derived-comparison.json) (unavailable).
