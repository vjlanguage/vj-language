# Component frame execution borrow

The native component frame path performs local transfers through
`ComponentJobFrames::transfer_native_local` and inline host operations through
`ComponentJobFrames::execute_native_inline_host` in
`engine/cpp/include/vj/component_job_frames.hpp`. These operations work on the
canonical frame storage and preserve the existing frame/value identities.

The linked paired-performance evidence directory is absent from this checkout.
Its reported CPU, throughput and latency deltas are therefore not current
acceptance evidence. The checked-in regression tests cover component execution,
phi transfer, calls and allocating operations; the earlier specialized borrow
test names do not occur in the current test tree. Whole-language performance
acceptance remains unverified.
