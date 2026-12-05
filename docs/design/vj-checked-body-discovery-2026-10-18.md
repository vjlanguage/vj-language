# Checked body discovery boundary

Current boundary, checked 2026-12-05. Portable body/reference encoding and
external generic consumer acceptance remain separate gates.

`CheckedExecutionInstances::typed_body_for` caches immutable `CheckedTypedBody`
objects under `typed_bodies_mutex_`. It materializes checked package bodies when a
package body store is present; otherwise it seals a validated source semantic
summary. The collector's cache is an execution owner, while source summaries remain
an input for bodies not yet sealed. This does not claim source-free package
acceptance.

The maintained component product session tests cover checked body images,
catalogues, generic materialization, re-export binding, and deferred lowering.
Those tests establish their named fixtures only; portable external generic
consumer acceptance remains open. See [checked execution instances](../../engine/cpp/include/vj/checked_execution_instances.hpp),
[checked body tests](../../tests/doctest/engine/component_product_session_test.cpp),
and [current architecture](vj-current-architecture-2026-11-09.md).
