# Linux ARM64 producer SHA-256

Linux ARM64 builds define `VJ_PRODUCER_FAST_SHA256` and compile the vendored
Mbed TLS SHA-256 implementation. `ProducerImageSha256` uses its runtime-ready
path on that target and retains the libsodium implementation elsewhere. ELF
producer identity hashes a domain prefix, ELF header, program-header table,
and loadable file ranges; unsupported or malformed ELF uses the full-file path.

Build selection is in [`runtime.zig`](../../build/runtime.zig). The streaming
owner and ELF input rules are in
[`checked_program_artifact_file.hpp`](../../engine/cpp/include/vj/checked_program_artifact_file.hpp).
[`producer_sha256_concurrent_first_use`](../../tests/doctest/engine/component_product_session_test.cpp)
checks concurrent initialization against the SHA-256 `abc` vector.

The November diagnostic acquisition is absent from this checkout. Its reported
startup timings do not establish a current performance result.
