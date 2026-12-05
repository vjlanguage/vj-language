# C++ cryptographic host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The `std.crypto` public declarations map to compiler-owned host identities. Native scalar crypto operations include HMAC-SHA256, SHA-256, random tokens, and base64url conversion; Ed25519 keys are retained as typed native resources, and signing/verification validate resource kind and use exact message bytes. UUID generation, keypair export, and asynchronous bcrypt verification are dispatched by the component host executor. Bcrypt runs through a bounded service and settles Tasks through its owner.

Owners: [`crypto_scalar_host.hpp`](../../engine/cpp/include/vj/crypto_scalar_host.hpp), [`crypto_host.hpp`](../../engine/cpp/include/vj/crypto_host.hpp), [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp), and [`bcrypt_task_service.hpp`](../../engine/cpp/include/vj/bcrypt_task_service.hpp). The September and October implementation checkpoints in the former record are historical; their evidence files are unavailable and do not establish all-strategy application parity or performance.
