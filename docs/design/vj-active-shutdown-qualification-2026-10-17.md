# Shutdown after physical database execution begins

Status: implemented and verified in maintained Fast/Safe product/database gates; full goal remains incomplete.

## Deterministic boundary

A finite query can finish in the interval between an execution observation and
shutdown, yielding false acceptance of physical cancellation. Use a recursive SQL
statement with no termination predicate and an aggregate or write that has no
natural completed result. SQLite's public scalar-function extension supplies an
initial execution barrier. Once entry is proven, release that barrier and call the
ordinary service close on its owner thread. Execution cannot naturally finish
before close, even if the owner is preempted between release and close.

A condition-variable watchdog bounds a faulty close to eight seconds. The watchdog
observes test completion only; it never cancels SQL or helps cleanup. No sleeps,
retries, queue hooks, alternate selector or benchmark-only runtime path are added.
The nonterminating SQL is a cancellation correctness fixture, not a performance
workload. Test time bounds are failure detection, not performance acceptance.

## Invariants and acceptance

Qualify both active transaction query and active transaction write. Commit one row
before the target transaction and add another inside it. Begin shutdown only after
physical entry. Ordinary close must request detached cancellation tokens before
joining, suppress managed results, finish native work, retire transaction/writer
ownership, finish rollback/connection cleanup and revoke capabilities.

After close returns: the Task remains cancelled, service has no pending work,
repeated close is harmless, and a separate SQLite connection can acquire an
exclusive transaction. Exact retained data must contain the committed baseline
only; the prior uncommitted row and interrupted write rows must be absent. A fresh
ordinary host owner must reopen the database and validate the same values.

Use unique file paths and remove only the fixture's files after all connection
owners retire. Native callbacks retain the barrier until every worker joins. The
watchdog never accesses managed state or native handles. Callback and test counters
remain atomic/mutex protected. Record exact final source, guarded Fast/Safe results,
review and binary identity. If runtime changes become necessary, define the owning
repair first and rerun product/service acquisitions on the new producer.

Full shutdown/error/host-effect/five-tier acceptance remains broader than these two
fixtures. Native busy callbacks and blocking extensions retain their documented
limits. G/R/I/C/B/P populations remain fixed; no percentage, speedup or Node ratio
is inferred. This maintained product-test placement benefits backend/automation
cleanup and gives agents a reproducible physical-lifetime oracle.

## Retained qualification

Evidence: docs/plan/evidence/active-write-cancellation-20261017T000347Z/. Stable Fast/Safe pass all four new
fixtures and existing product/database gates; ordinary services validate240
responses. Runtime and binary bytes remain unchanged. Read-only C++ review finds
no remaining scoped issues. The initial missing managed database root in the test
was corrected and its stale-handle failures retained separately. No performance
measurement or full lifecycle completion is claimed.
