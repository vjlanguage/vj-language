# VJ Workflow Interoperability and Embedding Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Proposed post-G2 language/runtime plan
**Date:** 2026-08-14
**Scope:** VJ Workflow Activity ABI, process protocol, foreign-language
embedding, schema/value transport, artifact references, and host/runtime APIs

## 1. Decision

VJ Workflow is the typed orchestration boundary. It does not attempt to
reimplement every language ecosystem and it does not recognize foreign
language syntax by name.

VJ source declares an Activity contract:

```vj
activity buildLinux(input: BuildRequest) -> BuildResult effect external;
```

The implementation may be a VJ function, a C ABI function, a Rust/Go/C++
library, a Python/JavaScript process, a standalone binary, or a remote host.
The Workflow compiler records the source-owned identity, effect, schema, and
result contract. The host resolves that contract to an implementation.

This plan has three separate entry gates:

1. design work may begin after native Activity syntax/effect semantics and the
   existing public VJ C ABI baseline are stable. The interop-specific Activity,
   value, lifecycle, and ABI contracts are outputs of `VJ-INTEROP-001` and
   must not be treated as prerequisites for starting it;
2. implementation requires the selected native workflow G0-G2 work and its
   Linux/macOS acceptance gates to be complete;
3. release promotion requires `WF-LANG-001` through `WF-LANG-006` to be
   complete, or an explicit owner-approved waiver for a non-Workflow boundary.

It is not a completion condition for `WF-LANG-004`, `WF-LANG-005`, or
`WF-LANG-006`.

## 2. Goals

- Call external language implementations from VJ Workflow without helper-call
  recognition or language-specific compiler branches.
- Allow foreign programs to call exported VJ functions and start, inspect,
  resume, or cancel VJ Workflow instances.
- Keep durable Workflow state serializable, versioned, and independent of raw
  native pointers or foreign runtime objects.
- Support both low-latency in-process calls and isolated process/binary calls.
- Make binary releases and script tools first-class Activity implementations.
- Preserve VM/native behavior, error identity, timeout, cancellation, retry,
  idempotency, and artifact ownership across the boundary.

## 3. Non-goals

- A universal foreign-language AST or syntax bridge.
- Direct exposure of C++ classes, Rust traits, Go interfaces, or Python
  objects as a stable VJ ABI.
- Putting file handles, sockets, GC pointers, GPU contexts, or foreign objects
  into durable Workflow snapshots.
- Treating arbitrary shell text as a typed Activity implementation.
- Reopening retired Canvas, Siemens/WFC, industrial connector, ERPNext, or
  distributed-control product scope.

## 4. Boundary model

```text
VJ source
  -> typed Activity contract
  -> Workflow IR
  -> host registry
       -> in-process C ABI / FFI
       -> local process or binary protocol
       -> embedded VJ VM/native runtime
       -> optional remote Activity host (future extension only)
```

The Workflow IR remains the only execution representation. C++ runtime code
receives validated IR and host registrations; it does not infer Activity
meaning from a member-call spelling.

The first interop release is local: in-process C ABI and isolated local
process/binary protocols. A remote Activity host is excluded from the core
acceptance gate until a separate security, deployment, observability, and
durable-state contract is approved. Interop does not introduce a distributed
Workflow control plane.

## 5. Ordered execution queue

### VJ-INTEROP-001 — Freeze the interop boundary and lifecycle contract

Define Activity identity, host registration, implementation lookup, lifecycle,
ownership, ABI negotiation, and the distinction between ordinary VJ function
calls and durable Workflow Activities.

**Acceptance:** a declared Activity resolves only through an explicit host
registry; an unknown Activity, effect mismatch, signature mismatch, or ABI
version mismatch fails before execution. The contract specifies start,
success, failure, suspension, cancellation, timeout, retry, and shutdown
states.

### VJ-INTEROP-002 — Define the canonical value, schema, and artifact contract

Define the cross-language value domain for scalars, arrays, objects, named
schemas, nullable values, errors, and artifact references. Separate small
serializable values from large or external data.

**Acceptance:** the same schema validates on VM, native, process, and in-process
paths; integer, float, boolean, string, null, aggregate, named-schema, and
invalid-value cases have positive and negative fixtures. Artifact references
carry URI, media type, size, digest, and ownership metadata. Raw pointers and
non-serializable handles are rejected from durable state.

### VJ-INTEROP-003 — Define `vj.activity.v1` for processes and standalone binaries

Define a versioned request/response protocol for Python, JavaScript, shell
tools, Rust/Go binaries, and release artifacts. The protocol must separate
structured stdout results from stderr logs and process exit status.

The request includes Activity identity, workflow/instance identity, attempt,
deadline, cancellation context, schema version, and typed input. The response
includes typed output or a structured error with retryability and effect
metadata.

**Acceptance:** a binary Activity can be launched with no VJ runtime linked,
receive a typed object, return a typed object, report structured failure, and
be terminated on timeout/cancellation. Protocol corruption, malformed output,
wrong schema, non-zero exit, and signal termination fail closed. Logs never
corrupt the machine-readable result channel.

### VJ-INTEROP-004 — Implement binary and script Activity adapters

Provide host adapters for executable files, Python/JavaScript scripts, and
long-lived worker processes. Support environment construction, working
directory, resource limits, stdin/stdout or socket transport, artifact mounts,
and deterministic exit classification.

**Acceptance:** one VJ Workflow invokes a VJ-produced binary, a Rust/Go-style
  external binary, and a Python or JavaScript script through the same Activity
  contract. VM and generated-native hosts observe identical input, output,
  failure, retry, timeout, cancellation, and artifact behavior.

### VJ-INTEROP-005 — Publish the stable C ABI for in-process implementations

Expose a versioned C ABI for VJ values, schemas, Activity registration, VJ
function invocation, error transport, allocation, and release. C++ internals,
GC objects, and compiler-private structures must not cross this boundary.

**Acceptance:** C, C++, Rust, Zig, and one managed-language FFI client can
  register or call a typed function, preserve ownership rules, propagate
  structured errors, and pass scalar plus aggregate values. Repeated calls,
  invalid handles, ABI mismatch, allocation failure, and shutdown are covered.

### VJ-INTEROP-006 — Embed VJ functions and Workflow instances in foreign hosts

Allow a foreign host to load VJ code, call exported VJ functions, and operate a
long-lived Workflow instance through a stable host API:

- start with typed input;
- inspect status and pending suspension;
- resume events, timers, or retries;
- cancel an instance;
- snapshot and restore where the Workflow contract permits it;
- retrieve typed output, failure identity, and artifact references.

**Acceptance:** a Rust or C++ host starts the same Workflow through VM and
native adapters, resumes a suspension, observes equivalent terminal state, and
survives host shutdown/reopen when durable storage is enabled. A foreign host
cannot substitute a different Workflow artifact behind the same definition
identity or IR digest.

### VJ-INTEROP-007 — Provide language SDKs and package metadata

Generate or maintain small SDKs for C/C++, Rust, Go, Python, and JavaScript.
Define package metadata for Activity name, schema, protocol version, supported
platforms, binary entrypoint, artifact requirements, and compatibility range.

**Acceptance:** each SDK can implement one Activity and consume one VJ
Workflow contract from a clean environment. Package inspection exposes the
declared schema and protocol version before execution. Unsupported platform,
missing binary, and incompatible contract failures are explicit.

### VJ-INTEROP-008 — Validate real cross-language product workflows

Use three bounded product fixtures:

1. VJ release workflow invoking native build/test binaries;
2. media or data pipeline invoking Python and standalone binaries;
3. a foreign Rust or C++ host starting and resuming a VJ Workflow.

**Acceptance:** each fixture has source, schema, host registration, VM/native
parity, process/in-process coverage, failure and cancellation coverage,
artifact verification, clean-environment execution, and documentation. No
fixture may rely on an untyped shell workaround.

## 6. Recommended implementation order

1. `VJ-INTEROP-001` and `002`: freeze identity, values, schemas, artifacts;
2. `VJ-INTEROP-003` and `004`: make binaries and scripts useful first;
3. `VJ-INTEROP-005`: add high-performance in-process C ABI;
4. `VJ-INTEROP-006`: expose VJ functions and durable Workflow instances;
5. `VJ-INTEROP-007` and `008`: SDKs, packaging, and real product validation.

The process/binary path is deliberately earlier than direct FFI. It provides
isolation, independent release cadence, and easier crash containment while the
ABI ownership rules mature.

## 7. Completion standard

Interop is complete only when:

1. VJ source declares typed Activities without foreign-language compiler
   special cases;
2. at least one process/binary and one in-process implementation work;
3. foreign hosts can call VJ functions and operate a Workflow instance;
4. value, schema, error, cancellation, timeout, and artifact contracts are
   versioned and tested;
5. VM/native behavior is equivalent for the accepted boundary;
6. durable snapshots contain no raw foreign pointer or runtime object;
7. clean-environment and platform-specific evidence is recorded.
