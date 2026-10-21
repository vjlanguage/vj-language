# Enterprise Readiness for VJ

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document translates VJ's technical readiness into a **commercial selling model** for an individual creator selling to enterprise customers.

It answers three practical questions:

1. What can be sold **now or soon** without overpromising?
2. What must be true before VJ is credible for a **paid enterprise pilot**?
3. What must be true before VJ can be sold as a **stable enterprise language platform** with stronger support expectations?

## Context

For shipped GA `release-*` artifacts, the canonical public support list is the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).

VJ is not trying to win first as a mass-market hobby language.

The practical business path is:

- first sell a **controlled enterprise use case**
- then sell a **paid pilot / joint delivery**
- only later sell a **repeatable platform**

That means technical readiness must be judged against enterprise buying behavior, not only against compiler completeness.

## Commercial Positioning

For the near term, VJ should be sold as one of these:

- an embedded scripting/runtime layer inside a larger product
- a rules / workflow / extension language for a controlled business domain
- a private deployment language for one customer environment
- a co-developed platform with direct founder support

VJ should **not** currently be sold as:

- a general-purpose language ready for broad internal adoption across many teams
- a low-risk replacement for Java / Go / Node / Python
- a mature public ecosystem with stable package and compatibility expectations

## Readiness Tiers

### Tier 1: Paid PoC Readiness

**Meaning**

You can charge for:

- discovery
- architecture fit assessment
- controlled prototype
- one narrow customer scenario

This is the first realistic revenue tier for an individual developer.

**Typical sales shape**

- 1 customer
- 1 use case
- direct founder involvement
- short timeline
- explicit technical caveats

**What you are allowed to promise**

- VJ can run the scoped scenario end to end
- you will support the PoC directly
- the customer is buying speed, control, and collaboration
- unsupported surfaces are excluded up front

**What you must not promise**

- broad internal rollout
- stable semver guarantees
- mature package ecosystem
- frictionless upgrades across future versions
- production SLA-like reliability

**Technical gates**

- [ ] one reference scenario runs cleanly end to end
- [ ] install/build/run steps for the PoC are documented
- [ ] one customer-safe demo repo or demo app exists
- [ ] core crashers in the scoped path are closed
- [ ] logging and troubleshooting basics are usable
- [ ] all unsupported features for the PoC are listed explicitly

**Commercial deliverables**

- [ ] PoC statement of scope
- [ ] supported / unsupported boundary sheet
- [ ] demo environment setup guide
- [ ] founder support model defined

**My estimate from current repo state**

VJ is **near this tier**, but not fully productized even for PoC sales without founder-heavy handling.

### Tier 2: Paid Enterprise Pilot Readiness

**Meaning**

You can sell a real pilot to one enterprise customer for controlled internal use by a small team.

This is the tier where the customer expects:

- repeatable install
- known version identity
- bounded compatibility expectations
- evidence that critical flows do not randomly break

**Typical sales shape**

- 1 customer
- 1 team
- 1 controlled business workflow
- private deployment
- weekly or biweekly technical review cadence

**What you are allowed to promise**

- controlled production-like use inside a bounded environment
- named supported platform matrix
- documented upgrade path within the pilot series
- named support contact and issue triage workflow

**Named supported platform matrix**

For shipped GA `release-*` artifacts, the canonical public support list is the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).

- Linux x86_64
- Linux ARM64
- macOS x86_64
- macOS ARM64
- Windows remains implementation coverage only and is outside the published release matrix.

Verification provenance is tracked separately from support scope. The platform matrix above is the commercial support promise; native-verified versus cross-build-only status lives in the release process docs so release evidence stays explicit.

**What you must not promise yet**

- broad multi-team adoption
- fully stable public ecosystem
- zero-breaking-change future roadmaps
- long-term low-touch self-service rollout

**Technical gates**

- [ ] all items in [stage9-ga-launch-gate.md](../stages/stage9-ga-launch-gate.md) are complete for the scoped pilot surface
- [ ] release-gate tests no longer rely on retry masking
- [ ] module/import behavior is deterministic and documented
- [ ] Express/router or other pilot-critical stdlib flows are workaround-free
- [ ] install / upgrade / uninstall flow is documented and proven
- [ ] package-manager claims match reality for the pilot scope
- [ ] README / FAQ / versioning docs tell one consistent maturity story
- [ ] one candidate release evidence bundle exists

**Commercial deliverables**

- [ ] pilot release notes template
- [ ] issue severity policy
- [ ] upgrade policy for pilot customers
- [ ] compatibility statement for pilot series
- [ ] private onboarding guide for customer engineers

**My estimate from current repo state**

VJ is **not yet fully at this tier**.

The project is technically close enough to target this next, but the launch-gate work still needs to be completed first.

### Tier 3: Enterprise Platform Readiness

**Meaning**

You can sell VJ as a repeatable enterprise platform rather than a founder-led pilot.

This is where customers start expecting:

- standard release cadence
- stronger compatibility discipline
- broader supportability
- low ambiguity in packaging, tooling, and documentation

**Typical sales shape**

- multiple customers or multiple teams
- less founder-dependent onboarding
- repeatable release and support process
- procurement/security review becomes more serious

**What you are allowed to promise**

- defined release train
- clear support lifecycle
- documented compatibility policy
- repeatable upgrade and rollback guidance
- standard onboarding and validation path

**Technical and operational gates**

- [ ] Tier 2 is already solid and repeatable
- [ ] GA release workflow is operational, not aspirational
- [ ] versioning and changelog discipline are enforced
- [ ] package and ecosystem story is stable at the claimed level
- [ ] at least one non-trivial real customer application has run successfully over time
- [ ] support, diagnostics, and issue triage are usable without ad hoc founder-only knowledge

**Commercial deliverables**

- [ ] standard MSA/SOW support language
- [ ] release/support lifecycle document
- [ ] customer upgrade policy
- [ ] known limitations and roadmap policy
- [ ] reference architecture for target enterprise use cases

**My estimate from current repo state**

VJ is **still clearly before this tier**.

## Distance Assessment

Assuming focused execution by a single developer:

### First paid PoC

Estimated distance: **near / short-term**

Reason:

- the compiler/runtime/tooling base is already substantial
- founder-led support can compensate for missing polish
- narrow use-case selling avoids the hardest platform promises

### Paid enterprise pilot

Estimated distance: **roughly 3-6 months**

Reason:

- this depends mainly on completing the launch gate
- the missing work is concentrated in release quality, workaround removal, installability, and truthfulness
- these are difficult but much narrower than "finish the whole language"

### Repeatable enterprise platform / stronger contractual confidence

Estimated distance: **roughly 12-18 months**

Reason:

- this requires not only shipping once, but proving the release/governance/support loop
- enterprise trust comes from repeatability over time, not one successful build

## Recommended Sales Strategy

### Sell next

- private PoC for a narrow high-value scenario
- embedded use case where VJ is only one part of a broader solution
- founder-supported deployment with clearly limited scope

### Do not sell next

- broad platform-wide internal standardization
- large unattended rollout
- ecosystem-driven self-service adoption
- claims of mature general-purpose production readiness

## Minimum Business Package Before Outreach

Before serious enterprise outreach, prepare these assets:

- [ ] this document
- [ ] one page "where VJ is strong / where VJ is not yet positioned"
- [ ] one reference customer scenario
- [ ] one clean demo/release install path
- [ ] one issue/support response model
- [ ] one version maturity statement aligned with README/FAQ/stage docs

## Immediate Founder Priorities

If the business goal is enterprise revenue, prioritize in this order:

1. Finish [stage9-ga-launch-gate.md](../stages/stage9-ga-launch-gate.md) for one narrowly-defined supported surface.
2. Build one reference solution that demonstrates why VJ exists for an enterprise buyer.
3. Write the customer-facing boundary documents before promising broad capability.
4. Sell a paid pilot, not a broad platform rollout.

## Decision Summary

Today, VJ is closest to:

- **founder-led PoC sale**: near
- **small-team enterprise pilot**: after launch-gate completion
- **repeatable low-risk enterprise platform**: still materially further away

That means the right business move is not to wait for theoretical perfection.

The right move is to:

- narrow the supported surface
- complete the launch gate for that surface
- sell a paid pilot with explicit boundaries
