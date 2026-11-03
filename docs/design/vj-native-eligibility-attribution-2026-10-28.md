# Native Eligibility Attribution (2026-10-28)

## Decision

The ARM64 component emitter now records, per checked function, how many checked
operations were emitted into the native image and how many were rejected and
left on the checked cursor fallback. The trace event is diagnostic metadata;
it does not create a second execution path or alter admission policy.

## Invariants

- The immutable checked program and its cursor remain the execution authority.
- An unsupported operation returns through the existing handoff boundary with
  the exact checked cursor; no instruction prefix is replayed.
- Host-effect and cancellation boundaries remain unchanged. This change does
  not admit additional host effects.
- Eligibility counts and trace names are scoped to the complete target identity
  of the build. ARM64 evidence cannot qualify x86_64.
- Native publication still occurs only after code-memory admission succeeds.
- Batched nonallocating operations increment the same supported-operation
  counter once per checked instruction, so attribution matches the emitted
  operation-batch range rather than counting only the helper call.

## Failure and fallback

Assembler failure, invalid checked layout, missing helpers, unsupported
operations, or failed admission continue to use the checked implementation.
The counters make the rejection shape observable so the next optimization can
be attributed to a specific operation set rather than inferred from aggregate
timing.

## Verification

The guarded local ARM64 macOS Debug build and test command completed
successfully on 2026-10-28:

```text
scripts/maintenance/vj_build.sh -Doptimize=Debug -- test
```

Producer identity for this verification artifact:

```text
target: aarch64-macos.27.0.1...27.0.1-none
optimization: Debug
binary sha256: f2b0b4ad1c04177f11ba74a03c899b6d8f9a98e7cdd969f4e0471ce717dcb49b
```

No performance improvement is claimed by this change. A matched ARM64
performance acquisition must use the release producer and the current
correctness gate; x86 remains correctness-only for this local campaign.
