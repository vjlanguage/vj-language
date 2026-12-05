# Checked forwarding-call admission

Status: current C++ optimized-publication map, rechecked 2026-12-05. The bounded
transparent-forwarding rewrite is implemented in the optimized publication tier;
this note does not claim the ordinary default path selects that tier.
The telemetry and candidate evidence paths cited by the 2026-10-09 investigation
are absent from this checkout; their detailed measurements and performance
causal claims are not independently verified here.

## Implemented contract

[`checked_forwarding_calls.hpp`](../../engine/cpp/include/vj/checked_forwarding_calls.hpp)
recognizes only synchronous, single-block delegates with a bounded number of
parameters, instructions, and values. Eligible bodies load immutable scalar
parameters, form an authenticated callable identity, invoke once, and return
the exact result. The rewrite composes numeric argument mappings across bounded
direct-call chains and rejects cycles, malformed tables, captures, local writes,
conversions, aggregate-copy cases, async boundaries, and unproven targets.
Declaration tables remain intact for first-class callable identity; only proven
call sites change. Caller attribution, host metadata, and result-type anchors are
preserved. Admission scratch and argument-table growth are bounded.

[`CheckedSourceProgram`](../../engine/cpp/include/vj/checked_source_program.hpp)
offers the rewrite in its optimized republish path after initial checked-table
admission, then validates rewritten slots. The checked artifact loader invokes
that path when the authenticated artifact catalog marks the unit optimized and
compares the derived tables with the admitted artifact before restoring the
component program. This establishes the optimized-publication integration, not
default tier selection.

## Maintained structural coverage

[`checked_forwarding_calls_test.cpp`](../../tests/doctest/engine/checked_forwarding_calls_test.cpp)
covers rewrite composition, caller attribution, callable identity preservation,
idempotence, scratch limits, recursion/cycle rejection, async and aggregate
rejection, authenticated target requirements, and malformed table bounds.
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)
exercises admission integration and cancellation during forwarding rewrite.

The tests establish the listed structural contract. They do not establish a
product performance gain. The historical 2026-10-09 work compared one short
candidate pair and reported reduced managed-boundary counts, but its cited raw
acquisitions are absent; no causal or sustained improvement is claimed here.
The current ordinary source and artifact route is mapped in the
[current architecture](vj-current-architecture-2026-11-09.md); the former
`CheckedProgramSession` routing statement in the investigation was stale.
