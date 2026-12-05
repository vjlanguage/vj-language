# `Option`/`Result` JSON representation (2026-08-31)

Historical wire-format owner map. Enum serialization emits the declaration variant name as `tag` and includes `payload` only for payload variants in `src/runtime/vj_native_runtime.cpp`. `tests/misc/testStdResultSerializationContract.vj` asserts the four `None`/`Some`/`Ok`/`Err` encodings; the native pipeline suite also exercises serialization and an invalid callable payload. No broader parity claim is made here.
