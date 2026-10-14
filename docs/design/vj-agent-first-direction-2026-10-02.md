# VJ Agent-First Direction and Change Review

Date: 2026-10-02
Status: Accepted product direction and review policy; not implementation acceptance.
Scope: Product priorities and evaluation of additions, modifications, and removals.

## Product direction

VJ prioritizes AI agents developing backend services and automation tools.
The goal is reliable understanding, modification, verification, and delivery
within bounded context, while keeping programs readable and reviewable by people.
Agent-first is a design priority, not a guarantee that generated programs are correct.

Keep the language core bounded. Workflow systems, visual editors, deployment
consoles, and other platforms may evolve as packages or independent projects
using public interfaces. This is an extension direction, not an instruction to
restore retired queues or immediately split repositories. The compiler must
not depend on a platform's business concepts or private implementation.

VM, JIT, and high performance remain relevant. Evaluate them through real
workloads alongside checking latency, startup, deployment, memory, and runtime
stability. No execution strategy is selected or added by this document.

## Required change review

For each functional addition, modification, or removal, answer:

| Question | Required explanation |
| --- | --- |
| Does it improve backend service or automation development? | Identify a real task, the affected behavior, and the impact of removal where applicable. |
| Does it help an agent understand, verify, or repair programs? | Explain changes in ambiguity, context requirements, feedback, and repair cost; identify new implicit rules. |
| Where does it belong: core, standard library, third-party package, or independent platform? | Explain ownership and why a smaller core change or public composition is insufficient. |

Record a disposition: retain, add, modify, move out of core, remove, or defer.
State the benefit, complexity cost, evidence, and validation method. Hypotheses
remain unverified until measured. Answers need not all be positive: an internal
correctness fix can have an indirect but explicit benefit. Scale the review to
the change; a small fix needs a short rationale, not a separate design document.
Semantic correctness, compatibility impact, and required acceptance checks remain
mandatory regardless of the product review outcome.

## Foundation before expansion

First reconcile existing decisions and evidence into four coherent contracts:

1. Values and sharing: assignment, copying, aliasing, mutation, capture, and
   transfer across task boundaries.
2. Errors: absence, recoverable failure, cancellation, program defects, and
   uncertain outcomes of external operations.
3. Task lifecycle: creation, parent/child relationships, completion, cancellation,
   bounded concurrency, backpressure, and shutdown.
4. Resource release: files, connections, transactions, and subprocesses across
   success, failure, and cancellation; memory collection alone is insufficient.

Each contract must identify selected rules, open decisions, implementation scope,
examples, counterexamples, and reproducible acceptance checks. Existing decisions
are inputs to reconcile, not permission to create competing semantic owners.
This direction does not select ownership syntax, an error representation,
structured concurrency, a collector, a host implementation language, or an ABI.

Validate the contracts with one backend task and one automation task, selected
before implementation. Define independent behavioral acceptance, failure and
cleanup cases, and development/runtime measurements. VJBlog is a candidate backend
workload, not the sole definition of language correctness. Test agent performance
with bounded budgets and repeated tasks; report model/tool versions and human
intervention. Separate agent success from runtime and language correctness.

Develop version-aligned documentation, structured diagnostics, and semantic queries
alongside these contracts. Tooling should share semantic rules, distinguish
incomplete editor results from executable checked programs, and bind results to
source versions. Package distribution, interoperability, and platform expansion
follow demonstrated needs rather than an open-ended feature list.

## Evidence and authority

This document supersedes older product-priority descriptions where they conflict
with the scope above. It does not silently supersede detailed semantic decisions
or certify any existing feature, benchmark, release, or platform.

Complete checking of the transitive static-import graph before user-visible
execution remains the selected [validation timing policy](vj-semantic-validation-timing-decision-2026-09-27.md).
Implementation-language and integration descriptions in older documents require
scope and evidence reconciliation; file recency alone does not decide authority.
Use the [documentation cleanup plan](../plan/vj-documentation-cleanup-2026-10-02.md)
for the inventory and acceptance process. Historical queues remain inactive.
