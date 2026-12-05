# VJ Array and String Value Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->

This record summarizes implemented runtime behavior. It does not establish
allocation-cost or whole-application performance qualification.

## Arrays

Interpreter arrays use shared `Arc<Vec<RuntimeValue>>` storage. Append and
indexed replacement require a mutable local binding; copy-on-write preserves
the previous value when storage is shared. Indexing checks bounds. See
`engine/src/body_analysis.rs`, `engine/src/execution.rs`, and the isolated
array behavior regressions in `engine/src/driver.rs` and
`engine/src/native_values.rs`.

The public implementation supports array length, indexing, append, indexed
replacement, and iteration. This summary makes no claim about amortized costs,
`pop`, generic sorting, hashing, or equality for all element types.

## Strings

Strings are immutable UTF-8 values. The string API exposes byte length as
`byteLen` and scalar-oriented operations such as `len`, `substring`, and
`indexOf`. String indexing is implemented and returns one scalar, including
negative indexing from the end. The implementation and regressions are in
`engine/src/host.rs`, `engine/src/driver.rs`, and
`tests/misc/testStringIndexNativeContract.vj`.

The API tests cover multibyte input and byte/scalar boundary behavior. This
record does not claim grapheme indexing, normalization, locale-sensitive
comparison, or measured complexity. See `tests/misc/testSubstringByteBoundaries.vj`
and `tests/express/testStringJsonBinarySafetyRegression.vj`.
