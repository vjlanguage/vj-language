# VJ Route Startup Artifact Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Purpose

The route startup artifact removes repeated native route-plan construction from
warm `vj run` startup. It is an auxiliary payload associated with an
authenticated VJ startup image or linked application artifact. It is not a
snapshot of process memory and it never stores raw pointers.

## Persistent payload

The payload contains a versioned list of route records. Each record contains:

- canonical module identity;
- stable function identity within that module;
- HTTP method and path;
- registration order and precedence class;
- handler mode (`managed`, `frame`, `async-frame`, or `native`);
- middleware identity and ABI shape;
- request/response shape identity;
- compiler ABI, runtime ABI, and standard-library ABI;
- source, module-interface, handler, and middleware fingerprints.

The payload also contains the application route-plan fingerprint, the target
triple, pointer width, endianness, and the artifact producer identity. The
payload is rejected if any identity or compatibility field differs.

## Restore boundary

Restore is split into five stages:

1. Validate the startup-image container and route-artifact checksum.
2. Resolve every module/function identity through the authenticated module
   graph; no filesystem fallback is allowed during restore.
3. Rebuild process-local handler targets, closures, middleware entries, and
   request-shape metadata.
4. Revalidate all fingerprints, ABI values, route order, and generation values.
5. Publish one immutable C++ native route plan only after every record passes.

If any stage fails, the route artifact is rejected as a whole and the canonical
VM route remains authoritative. Partial native-plan publication is forbidden.

## Process-local state

The artifact must not contain pointers, VM addresses, sockets, database handles,
environment values, ports, filesystem descriptors, allocator state, GC state,
or pending Promise/task state. `deserialize-main` recreates those resources
after route-plan restore, matching the VJ startup-image restore contract.

## Invalidation

The artifact is invalidated by any change to source identity, exported module
interface, handler body, middleware body or ABI, route registration order,
compiler/runtime/stdlib ABI, target triple, pointer width, endianness, or native
handler generation. Invalid artifacts must be ignored without attempting source
execution on the restore path.

## Acceptance evidence

The implementation is complete only when a fresh process proves all of the
following:

- warm startup restores the route artifact without source, semantic, or route
  plan compilation phases;
- a changed handler or route order rejects the artifact and preserves canonical
  VM behavior;
- every restored route returns the same status, body, headers, and error result
  as the canonical route;
- cold source, warm artifact restore, prepared image, and native executable are
  measured separately against the same Node workload;
- concurrent requests at 1, 4, 16, and 64 have no route-plan races or stale
  target calls.

## Integration correction from the current prepared-image path

The repository already serializes the application-owned `startupApplication`
graph in the prepared image and restores it before calling
`__vj_deserialize_main`. A second artifact that independently snapshots the
entire `App` or `Router` graph would duplicate that ownership boundary and
would risk divergent invalidation rules. The route artifact is therefore
scoped to the native execution index only:

1. Prepared state remains the owner of the relocatable VJ `App`/`Router` graph.
2. The route artifact stores stable route identities and compiled native-index
   metadata, never the application graph or process-local targets.
3. Restore resolves each identity against the already-restored Router and
   current VM function table, then publishes the native index only after all
   generation and fingerprint checks pass.
4. If any route identity or generation check fails, the native index is
   discarded and the canonical restored VJ router remains authoritative.

This keeps one state snapshot and one invalidation contract. It targets the
measured remaining cost: prepared VJBlog startup reaches listener readiness at
approximately 112--116 ms while the full benchmark readiness contract remains
approximately 205--210 ms, even though source parsing, semantic analysis,
compiler execution, and module initializers are already absent.
