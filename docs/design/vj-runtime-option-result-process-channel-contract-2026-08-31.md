# Process-channel receive `Option` (2026-08-31)

Historical owner map. `stdlib/std/process.vj::receiveFrame` maps a null raw receive result to `Option::None`; `tests/misc/testProcessChannel.vj` covers a frame round-trip and zero-timeout `None`. Its maintained invocation is `native_pipeline_runs_process_contracts` in `tests/doctest/codegen/native_pipeline_test.cpp`; this record does not claim a VM run for that fixture or distinguish timeout from other absent outcomes.
