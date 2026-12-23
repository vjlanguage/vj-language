# VJ Language API Reference

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-05 -->
> **Applicability:** Source map for the current standard-library surface. Export
> declarations in `stdlib/std/*.vj` and the compiler's built-in registration
> own callable names and signatures; this page links to those owners and does
> not duplicate their declaration tables.

## Built-in Functions

The legacy analyzer registers `print`, `println`, `eprint`, `eprintln`,
`readln`, `flush`, and `clear` as global built-ins. That registration is excluded
from the selected C++ product path (`src/semantic/semantic_analyzer.cpp`). Do
not use this list to infer the product's available prelude. Reserved expression
keywords such as `typeof`, `instanceof`, `new`, and `delete` are not callable
functions.

## Core Types

`int` is a signed 64-bit integer; `float` is IEEE-754 binary64; `string` is
UTF-8 text; and `bool` has the values `true` and `false`. Source-level
operations and methods are defined by the parser, semantic analyzer, and
standard-library modules. Do not infer methods from host-language conventions.

Arrays are native VJ values. Their core syntax is `array.length`, indexing, and
assignment to a mutable binding. The generic helpers are declared in
[`stdlib/std/array.vj`](../../engine/vj/cpp/std/array.vj).

| Function | Signature |
|---|---|
| `len` | `len<T>(arr: [T]) -> int` |
| `newArray` | `newArray() -> [any]` |
| `reserve` | `reserve<T>(arr: [T], capacity: int) -> [T]` |
| `push` | `push<T>(arr: [T], value: T) -> [T]` |
| `pop` | `pop<T>(arr: [T]) -> T?` |
| `getAt` | `getAt<T>(arr: [T], index: int) -> T` |
| `at` | `at<T>(arr: [T], index: int) -> T` |
| `set` | `set<T>(arr: [T], index: int, value: T) -> [T]` |
| `contains` | `contains<T>(arr: [T], value: T) -> bool` |
| `reverse` | `reverse<T>(arr: [T]) -> [T]` |
| `sort` | `sort<T>(arr: [T]) -> [T]` |

## Standard Library Modules

The selected C++ product's typed child-process API is documented in
[`std.process`](vj-process-api.md).

The `std.*` import path resolves files under `stdlib/std`. Each module's exported
declarations are its API authority. These links point to the maintained source:

| Module | Source |
|---|---|
| `std.array` | [`array.vj`](../../engine/vj/cpp/std/array.vj) |
| `std.bytes` | [`bytes.vj`](../../engine/vj/cpp/std/bytes.vj) |
| `std.collections` | [`collections.vj`](../../engine/vj/cpp/std/collections.vj) |
| `std.crypto` | [`crypto.vj`](../../engine/vj/cpp/std/crypto.vj) |
| `std.fs` | [`fs.vj`](../../engine/vj/cpp/std/fs.vj) |
| `std.http` | [`http.vj`](../../engine/vj/cpp/std/http.vj) |
| `std.json` | [`json.vj`](../../engine/vj/cpp/std/json.vj) |
| `std.math` | [`math.vj`](../../engine/vj/cpp/std/math.vj) |
| `std.re` | [`re.vj`](../../engine/vj/cpp/std/re.vj) |
| `std.reflect` | [`reflect.vj`](../../engine/vj/cpp/std/reflect.vj) |
| `std.string` | [`string.vj`](../../engine/vj/cpp/std/string.vj) |
| `std.time` | [`time.vj`](../../engine/vj/cpp/std/time.vj) |

Other maintained modules are listed by the [`stdlib/std` directory](../../engine/vj/cpp/std).

`std.regex` is not the module name; the regular-expression API is `std.re` and
uses integer handles. `std.http` exposes body-oriented client helpers and an
ID/poll/reply server interface. These interfaces do not have the `Response`,
`RequestOptions`, `Server`, or `Regex` types shown in older examples.

## Reflection

`std.reflect` exposes artifact-profile-dependent metadata queries. Its exported
signatures and documentation are maintained in
[`reflect.vj`](../../engine/vj/cpp/std/reflect.vj). Metadata and CLI inspection
contracts are covered by `tests/misc/testReflect*.vj` and the compiler's
metadata inspection implementation.

## Collections

`std.collections` exports handle-based typed maps and sets, legacy string maps,
sets and vectors. The exact functions and argument types are declared in
[`collections.vj`](../../engine/vj/cpp/std/collections.vj). These are not generic
`Map<K, V>` or `Set<T>` source types.

## API Verification

Exported declarations in `stdlib/std/*.vj` own module names and signatures.
This page links to those declarations rather than maintaining a second
signature inventory.
