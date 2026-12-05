# VJ Agent-First Direction and Change Review

Date: 2026-10-02
Status: Accepted product direction and review policy; not implementation acceptance.
Scope: Product priorities and evaluation of additions, modifications, and removals.

## Product direction

VJ prioritizes AI agents developing backend services and automation tools. Aim
for reliable understanding, modification, verification, and delivery within
bounded context, while keeping programs readable and reviewable by people.

Keep the language core bounded. Workflow systems, visual editors, deployment
consoles, and other platforms belong in packages or independent projects using
public interfaces. This direction does not restore retired queues or require a
repository split. The compiler must not depend on a platform's business concepts
or private implementation.

Evaluate execution strategies through real workloads, including checking
latency, startup, deployment, memory, and runtime stability. This policy does
not select a strategy.

## Required change review

For a functional addition, modification, or removal that needs product-level
judgment, answer:

| Question | Required explanation |
| --- | --- |
| Does it improve backend service or automation development? | Identify a real task, the affected behavior, and the impact of removal where applicable. |
| Does it help an agent understand, verify, or repair programs? | Explain changes in ambiguity, context requirements, feedback, and repair cost; identify new implicit rules. |
| Where does it belong: core, standard library, third-party package, or independent platform? | Explain ownership and why a smaller core change or public composition is insufficient. |

Record a disposition: retain, add, modify, move out of core, remove, or defer.
State the expected benefit, complexity cost, evidence, and validation. Mark
hypotheses as unverified until measured. Scale the explanation to the change;
an internal correctness fix may have an explicit indirect benefit. This review
does not replace semantic correctness, compatibility review, or required tests.

## Foundations and validation

Reconcile four contract areas before broad language expansion: value sharing and
transfer; error and cancellation outcomes; Task lifecycle, concurrency, and
shutdown; resource release across success and failure. Define selected rules,
open decisions, implementation scope, examples, counterexamples, and reproducible
checks without creating competing semantic owners. This direction does not pick
ownership syntax, error representation, structured concurrency, a collector,
host language, or ABI.

Validate with one backend and one automation task chosen before implementation.
Measure behavioral, failure, cleanup, development/runtime, and agent outcomes
separately; report bounded budgets, model/tool versions, and human intervention.
VJBlog is a candidate workload, not the definition of language correctness.

Develop version-aligned documentation, structured diagnostics, and source-bound
semantic queries alongside the contracts. Add distribution, interoperability,
and platform support when demonstrated needs justify them.

## Evidence and authority

This document governs product priorities when older descriptions conflict. It
does not supersede detailed semantic decisions or certify implementation,
benchmarks, releases, or platforms.

The [validation timing decision](vj-semantic-validation-timing-decision-2026-09-27.md)
owns the complete static-checking boundary. Older implementation and integration
claims require scope and evidence review; recency alone does not confer authority.
Historical queues remain inactive.
