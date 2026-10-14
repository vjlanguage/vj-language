# VJ startup-image restore-order contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current v1/v3 image implementation — 2026-08-31

This document closes `VJ-RUNTIME-SUPERSET-P0-03`'s first task: the meaning of
a startup image and the order in which a fresh process restores it. It is an
execution contract, not a claim that the current v3 primitive state codec is a
general heap snapshot.

## Image meanings

| Image | Payload | Process behavior |
|---|---|---|
| v1 `.vjimg` | authenticated linked bytecode | create a fresh VM, load the module, run its ordinary initializer list, then run the ordinary top level |
| v3 prepared `.vjimg` | authenticated linked bytecode plus a relocatable primitive-state blob | create a fresh VM, publish the module, skip ordinary initializers, restore selected existing globals, call `__vj_deserialize_main`, then open process-local resources |

The v3 state blob contains names and relocatable primitive values. It never
contains VM/GC addresses, closures with process pointers, files, sockets,
threads, event-loop state, credentials, environment, time, or database state.
The reader does not apply state; the application runner owns the restore
boundary after module publication.

## Required restore order

For a v3 prepared image, one process follows this order:

1. Select the image loader by the `.vjimg` artifact boundary.
2. Validate magic, version, header size, runtime ABI, target identity, sizes,
   and payload/header checksums.
3. Deserialize the linked bytecode payload.
4. Create a fresh VM and load/select the entry module, publishing canonical
   functions and globals.
5. Do not replay the ordinary module initializer graph.
6. Restore the selected primitive state into already-published global names.
7. Call the mandatory `__vj_deserialize_main` hook exactly once.
8. Install shutdown handling and create process-local resources; only then may
   the application attach a listener and enter its event loop.

The ordinary v1 path keeps step 5 as initializer execution and has no steps 6
or 7. A native AOT executable is a separate process lane: it is not a prepared
image reader and must not receive startup-image restore credit.

## Failure and ownership rules

Validation, bytecode deserialization, VM loading, state restore, and
deserialize-main failure all terminate the image launch with a non-zero result.
An invalid v3 image is never reinterpreted as v1 bytecode and never falls back
to source compilation. State is restored only into the fresh process VM; image
bytes remain immutable and all restored mutable objects belong to that VM.

## Evidence gate

The executable gate is:

```bash
python3 scripts/checks/runtime/check_vj_startup_image_restore_order.py
```

It builds and runs the canonical prepared fixture, checks the observed phase
order and restored output, corrupts the image and verifies rejection before
restore, rejects preparation without explicit policy, and runs the same source
fixture as a native executable to prove the native lane remains distinct. The
gate is intentionally separate from performance measurement and does not close
the later source/image equivalence, two-process isolation, or VJBlog product
rollout tasks.
