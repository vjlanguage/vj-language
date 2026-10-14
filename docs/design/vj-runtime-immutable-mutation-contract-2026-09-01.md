# VJ immutable-by-default and explicit mutation contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current VJ language and VJ-facing stdlib APIs —
2026-09-01

## Binding rules

VJ bindings are immutable unless the declaration carries the explicit `mut`
marker:

| Declaration | Rebinding | Member/index mutation rooted at the binding |
|---|---:|---:|
| `let` | prohibited | prohibited |
| `const` | prohibited | prohibited |
| function or lambda parameter | prohibited | prohibited |
| `let mut` or `mut` | allowed | allowed unless the selected struct field is `readonly` |

`const` requires an initializer. `let` may infer its type from the initializer;
the inferred type does not change the binding's immutable status. `mut` is the
only source-level marker that grants update permission; callers do not infer
mutation permission from an aggregate type, an `any` value, or an API name.

## Aggregate and API rules

An immutable aggregate binding cannot be updated through a member or index path.
The semantic checker follows that path to its root binding and reports the
same immutable-binding diagnostic. A mutable root permits ordinary member/index
updates, while a `readonly` struct field remains immutable at every root.

VJ-facing builder APIs that change application/router/settings/locals state
return a new value and preserve the input value. They do not silently mutate a
shared application object. Runtime-owned state that must be shared is a
separate ownership decision and must use an explicit `mut` declaration at its
owning module or activation; this contract does not make module-global state
implicitly safe for concurrent access.

The contract is enforced before IR/code generation. Both VM source execution
and native emission must reject the same invalid assignment, and a valid
explicit mutation must preserve its result in both lanes.

## Shared-state audit checkpoint

The first production activation state audited under this contract is
`vjblog/src/api/appBootstrap.vj`. Startup trace timing is activation-local:
`validateBlogApplication` and `buildBlogApiApplication` each capture their own
start timestamp and pass it to `startupMark`. The former module-level mutable
`startupStartedAtMs` cell was removed, so two overlapping or repeated
activations cannot share a trace clock.

The source-level negative check passed. The native runtime/compiler path now
propagates the compiled source path before VJ main, classifies native object and
array handles before scalar tags, and no longer retains shallow string-bearing
`BlogConfig` values in module-global cache state. The focused VM/native probes,
the template renderer in O0 and O2, and the complete fresh-root native and VM
`testApiAuthContract.vj` lanes all pass. This closes the activation-local
startup-state checkpoint only; the aggregate P3-04 effect-metadata,
diagnostic, JIT-admission, and concurrent-access gates remain open.

## Request concurrency checkpoint

`vjblog/src/api/transport.vj` no longer stores normalized transport policy in
module-global mutable cells. The request guard now constructs one local
`TransportPolicy` snapshot from the environment and reads that snapshot for
the complete request, so concurrent requests cannot observe a partially
refreshed multi-field cache.

The real VJBlog request-scope HTTP checker rejects the former
`cachedTransport*` declarations and sends 16 overlapping `GET /api/posts`
requests in both the VM listener and the separately built native listener.
Every response returned the expected collection shape, its own request ID, and
the no-store cache policy. This closes the transport-policy concurrent-access
slice only; listener-specific blocking admission, remaining owner contracts,
and the aggregate P3-04 gate remain open.
