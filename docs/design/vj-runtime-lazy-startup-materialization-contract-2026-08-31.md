# VJ lazy startup materialization contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract defines the P2-01 boundary between a relocatable startup image
and process-local VM objects. A startup image carries bytecode descriptors and
relocatable primitive state; it never carries `VjFunction`, `VjClosure`, GC
addresses, or a dependency initializer's live heap graph.

## Load and restore rules

After image validation, a fresh VM creates one function cache per linked
module. The loader materializes only functions that are part of the executable
module interface: exported functions, explicit initializer hooks, and names
that are referenced as global function values. A qualified name is not, by
itself, an interface marker: linked module paths qualify private definitions as
well. Function flags and the persisted initializer table are the authorities.

Unqualified private helpers remain null in their module cache after load. A
direct `BC_CALL_W` or closure-instantiation operation asks the owning module's
canonical cache for the function and materializes it exactly once. Imported
dependency calls resolve through the published exported binding, then follow
the same owning-module cache path for any private helper below it. The
prepared-image runner does not replay dependency initializers; it restores the
selected primitive state and invokes `__vj_deserialize_main`, where process-local
dependencies may be rebound explicitly.

The required order is:

1. validate the image and create the VM;
2. load module descriptors and publish interface bindings;
3. skip ordinary initializer replay for a prepared image;
4. restore selected primitive globals;
5. call `__vj_deserialize_main` exactly once;
6. allow the first dependency/private-helper call to materialize its owning
   function and then open the listener or serve requests.

## Rejection boundary

An image is rejected before VM execution when its checksum or identity is
invalid. A missing published dependency binding is a loader error; it must not
fall back to a name-based private-function alias or trigger source/compiler
work. A private helper that is never reached remains unmaterialized for the
life of that VM.

The maintained gate
`scripts/checks/stages/check_vj_startup_lazy_dependency.py` builds a real
two-module prepared image, observes the private dependency helper only during
`__vj_deserialize_main`, runs the same source through the native executable as
a semantic control, and verifies that a corrupt image cannot reach dependency
materialization.
