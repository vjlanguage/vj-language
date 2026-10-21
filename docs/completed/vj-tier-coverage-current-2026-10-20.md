# Current coordinated tier coverage (2026-10-20)

The authenticated service archive passed the coordinated tier checker for all
source, checked-program, and AOT lanes. Twelve observation files were checked;
typed-slot, native baseline, tiered JIT, trace, and optimized fields all had
nonzero execution evidence, and the fallback archive passed JIT-failure
continuity for all three lanes.

This is scoped evidence for the coordinated-tier condition (G3). It does not
close package admission/invalidation, complete lifecycle/GC acceptance, or any
performance condition. Node.js comparison was not run.
