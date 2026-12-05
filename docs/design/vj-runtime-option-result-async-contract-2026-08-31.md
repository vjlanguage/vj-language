# Async `Option`/`Result` boundary (2026-08-31)

Historical owner map. `std.promise::fromAsyncBody` and `awaitValue` define the language bridge; `tests/doctest/codegen/native_pipeline_test.cpp` probes valid async `Result` settlement and rejects invalid constructor payloads. The source-backed cancellation/fatal checker separately establishes its VM/native cases. This record does not establish all callback, mutex, or transport paths.
