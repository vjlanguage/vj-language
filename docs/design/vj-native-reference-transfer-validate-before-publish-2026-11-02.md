# Native reference-bearing argument transfer

For authenticated calls whose admitted plan marks reference-bearing arguments,
`ComponentJobFrames::transfer_admitted_arguments` checks dynamic initialized
bits, validates reference leaves, copies each admitted range into the unpublished
callee frame, and sets initialized bits only after all copies complete. Incomplete
maps and unsupported shapes keep the validated transfer fallback. This is the
current implementation boundary; it does not add a temporary staging copy.

The owner is [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp).
The plan and reference-leaf types are in
[`checked_component_program.hpp`](../../engine/cpp/include/vj/checked_component_program.hpp)
and [`component_reference_owner.hpp`](../../engine/cpp/include/vj/component_reference_owner.hpp).
[`authenticated_reference_leaf_batches_preserve_validation`](../../tests/doctest/engine/component_product_session_test.cpp)
probes leaf validation. It does not independently prove atomic initialized-bit
publication across the full call-transfer path.

The old T130 CPU attribution is a reported diagnostic only: its acquisition is
not present in this checkout, so it does not qualify current performance.
