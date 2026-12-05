# Linux ARM64 checked-artifact SHA-256

On Linux ARM64, checked-artifact content verification uses the same
`ProducerImageSha256` owner as producer identity. It hashes bytes `[0,56)` and
`[88,end)`, then compares the content digest when a trusted digest is supplied.
When requested, it independently fingerprints the complete admitted file and
compares that fingerprint before decoding. Apple and other targets retain their
own digest implementations.

The target macro is selected in [`runtime.zig`](../../build/runtime.zig); the
artifact path is in
[`checked_program_artifact_file.hpp`](../../engine/cpp/include/vj/checked_program_artifact_file.hpp).
The artifact fixtures include
[`mapped_artifact_scan_checks_chunk_boundaries`](../../tests/doctest/engine/component_product_session_test.cpp)
and [`artifact_acquisition_keeps_admitted_provider_identity`](../../tests/doctest/engine/component_product_session_test.cpp).

The November digest timing acquisition is absent from this checkout. Its
reported measurements do not establish a current performance result.
