# VJ Runtime `Option` / `Result` serialization contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This slice defines the JSON serialization boundary for the canonical generic
`Option<T>` and `Result<T,E>` enums. It does not add aliases, helper-call
fallbacks, or a second representation. The existing enum constructor and
runtime variant paths remain the only producers.

## Wire shape

Every serialized variant is a JSON object with a required string `tag` field.
Variants with a payload add one `payload` field:

```json
{"tag":"None"}
{"tag":"Some","payload":7}
{"tag":"Ok","payload":7}
{"tag":"Err","payload":"retry"}
```

The tag is the declaration-ordered variant name, not the implementation
discriminant. Unit variants omit `payload`; payload-bearing variants must
contain it. The shape is insertion ordered as `tag` then `payload`, which
keeps canonical output deterministic.

The runtime carries the enum type identity on the variant object. Serialization
looks up that descriptor and rejects an unknown type, invalid discriminant,
missing required payload, or unsupported nested value. In particular,
callables are not JSON values and produce the existing empty-string failure
result from `json.stringifyValue`.

## VM/native parity

The bytecode `variant_new` edge carries the stable legacy type identity into
the VM object. The LLVM/native edge uses the same typed object allocation ABI.
Both JSON conversion paths consume the same descriptor-driven shape and reject
the same unsupported payload class.

Focused evidence:

- `tests/misc/testStdResultSerializationContract.vj` passes in the VM and in
  the native pipeline for all four canonical variants.
- `tests/misc/testStdResultSerializationInvalid.vj` passes only when the
  callable payload is rejected in both paths.
