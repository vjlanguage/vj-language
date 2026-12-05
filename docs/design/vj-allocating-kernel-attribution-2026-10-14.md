# Allocating kernel execution boundary

The C++ runtime attributes allocating operations at the scheduler completion
boundary and in the bounded native path. `ComponentJobFrames::allocation_phase`
maps array build, array update (including append), literal, and string work to
cost phases. Rooted native activations execute an admitted operation when its
checked allocation demand fits available capacity; insufficient capacity hands
control to the scheduler before publication. Borrowed callees use the same
checked admission owner.

Source owners: `engine/cpp/include/vj/component_job_frames.hpp`,
`engine/cpp/include/vj/component_job_operations.hpp`, and
`engine/cpp/include/vj/component_aggregate_executor.hpp`. The registered
`rooted_native_allocations_keep_capacity_fallback` regression covers source and
serialized images, native lanes, and the capacity handoff in
`tests/doctest/engine/component_product_session_test.cpp`. Historical Blog
profile totals and performance acceptance are not current evidence.
