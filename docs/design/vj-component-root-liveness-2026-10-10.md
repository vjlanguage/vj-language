# Component root liveness

The checked component program builds per-function SSA/local liveness maps in
`engine/cpp/include/vj/component_root_liveness.hpp`. The job frame executor
selects the map for the current execution point in
`engine/cpp/include/vj/component_job_frames.hpp`; the immutable program owns
the maps in `engine/cpp/include/vj/checked_component_program.hpp`.

The maps preserve values needed by future instructions, terminators, calls,
captures, awaits and predecessor-specific phi transfers. Collection prunes only
dead reference-bearing slots; scalar words remain available for diagnostics.
Promoted shared-local cells retain binding identity until the activation retires.

This is a precise component-frame retention contract. The historical database
quota and sanitizer qualifications cited by earlier revisions are not present
in this checkout, so their run counts and outcomes are not current acceptance
evidence. Product startup and Node-relative performance remain unmeasured here.
