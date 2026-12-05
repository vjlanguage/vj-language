# C++ authentication crypto host

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The current component host supports Ed25519 key loading/signing/verification, SHA-256, HMAC-SHA256, random tokens, UUIDs, base64url conversion, and asynchronous bcrypt verification. Key material is held in typed native resources; bcrypt copies inputs into bounded worker requests and settles source Tasks on the owner loop.

Implementation owners are [`crypto_host.hpp`](../../engine/cpp/include/vj/crypto_host.hpp), [`crypto_scalar_host.hpp`](../../engine/cpp/include/vj/crypto_scalar_host.hpp), [`bcrypt_task_service.hpp`](../../engine/cpp/include/vj/bcrypt_task_service.hpp), and [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp). Bcrypt rejects embedded NUL passwords, truncates NUL-free UTF-8 input to the first 72 bytes, accepts bcrypt costs 4–16 (larger valid costs fail as a resource limit), and uses bounded queue admission. Maintained crypto cases include [`crypto_host_test.cpp`](../../tests/doctest/engine/crypto_host_test.cpp), [`crypto_uuid_test.cpp`](../../tests/doctest/engine/crypto_uuid_test.cpp), and product fixtures in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

The October 2026 rollout and performance evidence linked by the former record is unavailable. This owner map does not claim complete application parity or performance qualification.
