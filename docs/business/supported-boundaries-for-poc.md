# Supported Boundaries for Paid PoC

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document defines the **commercial and technical boundary** for a paid VJ PoC.

Use it when discussing a first customer engagement so that:

- the customer knows exactly what is in scope
- unsupported expectations are rejected early
- delivery risk stays controlled for a founder-led project

This document is intentionally stricter than a generic capabilities overview.

It is not trying to describe everything VJ might do.
It only describes what can be responsibly proposed in a **paid PoC engagement**.

## Default Position

For a paid PoC, VJ should be positioned as:

- a controlled scripting/runtime layer
- a rules or extension language for one bounded business workflow
- a private, founder-supported deployment

For a paid PoC, VJ should **not** be positioned as:

- a company-wide standard language
- a drop-in replacement for Java / Go / Node / Python
- a mature public ecosystem platform
- a zero-risk production foundation

## Recommended PoC Shape

The default safe PoC shape is:

- one customer
- one business scenario
- one delivery environment
- one supported version line
- direct founder support

Examples of acceptable PoC shapes:

- embedded business rules evaluation
- workflow / DSL execution in a private system
- extension scripting inside an existing internal platform
- bounded automation or config-driven execution flow

Examples of bad PoC shapes:

- replacing a customer's main backend stack
- cross-team internal platform rollout
- multi-region mission-critical distributed systems
- broad public-package ecosystem evaluation

## What Is Supported in a Paid PoC

The following are reasonable to support if explicitly scoped and validated:

- one named reference use case
- one named deployment environment
- one documented install/build/run flow
- one founder-approved VJ version/build
- direct troubleshooting by the creator
- bounded language/runtime usage required by the demo scenario
- bounded integration work with the customer's existing system

## What Is Not Supported by Default

The following must be treated as unsupported unless explicitly re-scoped and re-priced:

- broad multi-team adoption
- compatibility guarantees across future versions
- broad package ecosystem promises
- self-service rollout without founder involvement
- unattended upgrades
- hard SLA / uptime commitments
- security or compliance claims beyond explicitly reviewed scope
- performance claims outside measured PoC scenarios
- arbitrary customer workloads beyond the scoped use case

## Customer-Facing Promise Model

For a paid PoC, the safe promise is:

> VJ will be made to work for one explicitly defined business scenario, in one controlled environment, with direct founder support and clearly stated unsupported boundaries.

Do not promise:

- platform maturity beyond the scoped scenario
- stable semver guarantees for future migration
- full enterprise release governance
- support for all language features or all tooling surfaces

## Technical Preconditions Before Starting a PoC

Do not start a paid PoC until all items below are true for the scoped scenario:

- [ ] one reference implementation path runs end to end
- [ ] required build/install steps are documented
- [ ] required language/runtime features for the scenario have been tested
- [ ] known blockers for the scenario are listed explicitly
- [ ] logging/diagnostic path is sufficient for debugging the scenario
- [ ] the exact supported VJ build or commit is identified
- [ ] success criteria are written down

## PoC Success Criteria Template

Every PoC should define all of the following before work begins:

- [ ] business scenario
- [ ] required inputs
- [ ] expected outputs
- [ ] allowed latency / throughput target if relevant
- [ ] supported operating environment
- [ ] excluded requirements
- [ ] demo / acceptance procedure
- [ ] who signs off completion

## Safe Support Boundaries

The creator can reasonably support during a PoC:

- build and environment troubleshooting
- scoped runtime/compiler issues in the covered scenario
- one bounded integration path
- customer onboarding for the PoC team
- fixes to blockers that directly prevent the scoped demo

The creator should not automatically support during a PoC:

- unrelated feature requests
- general ecosystem expansion
- arbitrary performance tuning
- open-ended architecture consulting outside the agreed scenario
- migration of unrelated customer systems

## Version and Upgrade Boundary

For a paid PoC, the safest rule is:

- one PoC runs against one named release candidate, release build, or pinned commit range
- upgrades during the PoC are controlled and founder-approved
- compatibility outside the scoped PoC line is not implied

Do not imply:

- future versions will remain source-compatible
- package metadata or lockfile behavior is enterprise-stable
- every later release can be adopted without retesting

## Performance Boundary

For a paid PoC, performance promises must be scenario-specific.

Allowed:

- measured performance for the exact demo scenario
- comparative statements backed by current benchmark evidence
- explicit limits for data size, concurrency, or workload shape

Not allowed:

- generic claims of production-class performance for all workloads
- claims of competitiveness with mature backend platforms without current evidence
- promises based only on internal microbenchmarks

## Security and Compliance Boundary

Unless explicitly reviewed and documented, do not promise:

- compliance readiness
- security hardening beyond the scoped implementation
- secure-by-default suitability for regulated workloads
- audit-readiness

Allowed safe statement:

> Security review is limited to the scoped PoC implementation and should not be interpreted as a full platform compliance or production-security certification.

## Deployment Boundary

For a paid PoC, the supported deployment model should be one of:

- founder-prepared private environment
- customer-provided controlled environment with founder guidance
- one documented local or internal deployment path

Do not default to supporting:

- many target platforms at once
- public internet-scale deployment
- high-availability production topology
- automated fleet rollout

## Sales Red Flags

Pause or rescope the PoC if the customer expects any of the following:

- "Can we adopt this across multiple teams right after the PoC?"
- "Can you guarantee long-term compatibility now?"
- "Can we treat this as a mature internal platform from day one?"
- "Can we skip a bounded scenario and evaluate it against everything?"
- "Can you commit to broad production SLAs now?"

If these appear, the answer should be:

- reduce scope
- move to a pilot discussion
- or decline the engagement

## Required PoC Documents

Before signing or starting delivery, prepare:

- [ ] PoC scope statement
- [ ] supported / unsupported boundary sheet
- [ ] success criteria
- [ ] version/build identity
- [ ] environment/setup guide
- [ ] issue escalation path
- [ ] commercial assumptions and exclusions

## Internal Go / No-Go Checklist

Only say "yes" to a PoC when all are true:

- [ ] the use case is narrow and high-value
- [ ] the required feature surface is already mostly proven
- [ ] founder support load is realistic
- [ ] unsupported expectations are explicitly excluded
- [ ] the customer accepts bounded scope and bounded promises

## Practical Closing Rule

If a statement would only be true after [stage9-ga-launch-gate.md](../stages/stage9-ga-launch-gate.md) is complete, do **not** promise it in a paid PoC.

If a statement depends on future ecosystem maturity, multi-team rollout, or low-touch support, do **not** promise it in a paid PoC.
