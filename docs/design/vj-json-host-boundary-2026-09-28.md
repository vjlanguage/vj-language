# JSON Host Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Dynamic and nominal JSON boundaries implemented in the Rust replacement engine
Scope: JSON values crossing between VJ programs and the replacement runtime

## Decision

The replacement `std.json` module exposes three synchronous operations:

- `parse(string) -> any` parses one complete JSON document into the runtime's
  null, boolean, signed integer, finite float, string, array, and object values.
- `stringify(any) -> string` serializes those same JSON-compatible runtime
  values. Functions, tasks, closures, enums, cells, host callables, and
  non-finite floats fail as runtime errors rather than being silently omitted
  or rewritten as `null`.
- `isValid(string) -> bool` validates a complete JSON document without
  materializing a runtime object graph.

The source wrappers call versioned `intrinsic.json` declarations. The host
adapter checks module identity and the complete signature before any module
initializer executes. Parsing deserializes directly into VJ runtime values;
it does not first construct a `serde_json::Value` tree and copy that tree into
the interpreter. Object entries retain their input order. Repeated object keys
replace the earlier value at its existing position, matching common JSON
object update behavior. Serialization writes recursively into one output
buffer and escapes strings with `serde_json`.

JSON integer tokens must fit VJ's signed 64-bit integer range. Fractional and
exponent forms use finite Float64 values. Out-of-range integers and floats are
errors; conversion never silently loses integer precision. `parse` rejects
trailing non-whitespace after the first document. `isValid` checks the same
complete-document rule.

This is the dynamic JSON boundary, not the typed `JsonValue` API. The typed API
uses a nominal recursive enum with an ordered member sequence:

```vj
export enum JsonValue {
    Null,
    Bool(bool),
    Integer(int),
    Float(float),
    String(string),
    Array([JsonValue]),
    Object([JsonField])
}

export struct JsonField {
    key: string,
    value: JsonValue
}
```

The recursive edges pass through arrays, which are heap-backed aggregates.
This follows Rust's `Vec<T>` and Go's slice representation: recursive values
retain one nominal identity while aggregate storage provides indirection. The
compiler must keep nominal declaration identity and must not recursively
expand enum payloads into a structural union. Its existing type store and
finite-layout validation already support this rule for recursive enums and
structs.

The host ABI identifies these types by stable toolchain symbol keys
(`std.jsonValue.JsonValue` and `std.jsonValue.JsonField`), never by session
`DeclarationId` or `TypeId`. The compiler resolves those keys during
whole-graph checking, requires exported struct or enum declarations, and lowers
them to the current session's nominal identities. The keys participate in the
host-catalog compilation fingerprint. CFG artifacts preserve the key-to-type
bindings and restore them against fresh type IDs. Before module initialization,
the JSON host validates the exact enum variants, payload types, recursive
array edge, and struct fields. Typed parse constructs nominal enum values and nominal `JsonField` structs;
object properties must carry the declared struct identity so ordinary VJ enum
matching and field access work. Typed stringify validates and converts them
back to the dynamic JSON writer.
Dynamic `any` JSON remains a separate interop API and does not become an
implicit substitute for `JsonValue`.

## Design evidence

Serde's deserialization visitor API lets a format parser build a destination
representation directly. This avoids a second recursive value tree and lets
VJ preserve object insertion order without enabling `serde_json`'s optional
`preserve_order` map implementation. By default, `serde_json::Value` stores
objects in a `BTreeMap` and serializes in sorted-key order; its optional
`preserve_order` feature uses an insertion-ordered map. VJ instead maps into
the runtime's existing ordered object representation, so no second object
container is needed. See the official [serde_json Value
documentation](https://docs.rs/serde_json/latest/serde_json/value/enum.Value.html)
and [Map documentation](https://docs.rs/serde_json/latest/serde_json/map/struct.Map.html).

JavaScript `JSON.parse` and `JSON.stringify` provide the dynamic interop
reference, but VJ does not silently inherit JavaScript's full coercion rules.
In particular, VJ rejects non-JSON runtime values and non-finite numbers
instead of applying lossy or context-dependent conversions. JavaScript
documents stable property enumeration for stringify; VJ preserves its
runtime-object order. The relevant behavior is described in the MDN
documentation for [`JSON.stringify`](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/JSON/stringify)
and [`JSON.parse`](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/JSON/parse).

## Ownership and failures

- The Rust host adapter owns the JSON ABI and is the only runtime dispatcher
  for `intrinsic.json`.
- `std.json` owns user-facing names and documentation; it does not expose the
  reserved intrinsic namespace to application packages.
- Parsed arrays and objects become immutable `Arc`-backed runtime aggregates.
  The parser owns newly allocated entries until they are published as the
  result; no borrowed input slices escape the host call.
- Invalid syntax, unsupported values, write failures, and numeric range errors
  become host runtime failures at the source call site.
- `isValid` uses Serde's ignored-value deserializer and verifies end-of-input,
  so it validates syntax without allocating the VJ result graph.

## Validation

The process-level CLI tests cover dynamic JSON behavior and recursive nominal
JSON round trips on cold source and validated-artifact paths. They also cover
standard output, exit status, whole-program static rejection, and signed
64-bit integer boundaries. Compiler lowering, compilation identity
invalidation, portable type rebinding, exact runtime layout validation, and
production nominal parse/stringify conversion and enum matching over parsed
object fields are implemented. The VJBlog login process test exercises that
path through HTTP JSON credentials. The current Rust engine
suite passes 176 library tests, 1 binary test, and 50 CLI process tests. These
checks do not establish full VJBlog equivalence, application startup cost, or
runtime performance.
