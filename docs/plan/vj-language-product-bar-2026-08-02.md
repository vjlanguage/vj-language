# VJ Language Product Bar

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-02  
**Status:** Decision gate for VJ Language Platform work  
**Owner:** VJ Language Platform  
**Related:**
[`vj-language-charter-2026-07-29.md`](vj-language-charter-2026-07-29.md),
[`vj-language-foundation-change-gate-2026-07-29.md`](vj-language-foundation-change-gate-2026-07-29.md),
[`vj-language-foundation-long-term-tasklist-2026-07-29.md`](vj-language-foundation-long-term-tasklist-2026-07-29.md)
(LT-042 change-proposal process),
[`vj-product-direction-2026-07-18.md`](vj-product-direction-2026-07-18.md)

## 1. Purpose

This document turns the VJ language charter into an operational product bar:
what must be true for VJ to be a real Language Platform product, what may be
staged, and what must not be pursued as language-core work.

It is not a Java feature-parity checklist. The bar is trustworthiness under
VJ's own philosophy: simple, gradual, managed-by-default, VM and native as one
language, libraries before domain syntax, servers/games/tools/desktop as the
product range.

Authority:

- Selecting or accepting language-layer or VJ-facing runtime work must pass
  this product bar **and** the foundation change gate / LT-042 proposal
  process.
- This document does not reopen completed foundation or LT scopes.
- This document does not override grammar-contract, release, Workflow, Canvas,
  or distributed-control-plane owner plans inside their scopes.

## 2. Product bar definition

VJ Language Platform work is product-grade only when all of the following hold:

1. The same source construct means the same thing across compiler phases, VM,
   native execution, and supported tools.
2. Users can download, extract, and use the portable distribution for `vj run`
   and native `vj build` without a developer-machine toolchain.
3. Representative server, game, and tool workloads can be written, debugged,
   and delivered on the supported paths.
4. The language surface stays teachable; new capability prefers library/API
   contracts and enters only through a bounded owner task or accepted LT-042
   proposal.
5. Documented promises have evidence; undocumented or deferred surfaces are
   never taught as implemented.

Meeting Java SE breadth, HotSpot JIT maturity, or Maven Central scale is not
required to clear this bar.

## 3. Mandatory five-question gate

Any new language surface, VJ-facing runtime contract, or stdlib-as-language
foundation change must answer all five questions with evidence before work is
selected or accepted:

1. Which concrete VJ product problem does it solve (server, game, tool, or
   desktop), and what reproducing fixture proves it?
2. Why can an existing language construct, library, or runtime contract not
   solve it?
3. What new concept, syntax, implicit rule, or maintenance cost does it add to
   the complexity budget?
4. Does it have the same observable meaning on VM and every supported native
   path (including FFI, diagnostics, formatter, and editor impact)?
5. Are there positive, negative, cross-module, VM/native, and product-shaped
   tests where applicable?

If any answer is missing, speculative, or evidence-free, the change remains
deferred. A parser-only rule, compatibility shim, alias, wrapper, or
documentation claim alone does not pass.

These five questions are mandatory. They align with charter §6 and the
foundation change-gate proposal fields; both gates apply.

## 4. Must do

These are required for a non-toy Language Platform. Incomplete items remain
active product debt until closed by their owning plan or a new finite owner
task.

| Must | Why | Notes |
| --- | --- | --- |
| VM/native semantic coherence | Charter priority 1 | Keep the parity matrix and checkers as regression red lines. |
| Adjudicable public behavior contracts | Users and teams must be able to decide correctness | Internal plan contracts exist; they must converge into a user-facing language/runtime manual (see §5). |
| Portable Language Platform release | Product entry point | Owned by the release-distribution plan; clean-host `run` and native `build` remain mandatory. |
| Predictable errors and external-resource cleanup | GC default does not excuse leaked files/sockets/handles | `throw`/`catch`/`defer` and handle contracts must hold across stdlib surfaces. |
| L1 stdlib sufficient for the three product classes | Libraries before domain syntax | Extend through L2 Driver SPI / L4 ecosystem, not by stuffing the language core. |
| Small, real concurrency model | Avoid a second concurrency philosophy | Keep `std.task` and the closed Node-aligned `async`/`await` + Promise mechanism; do not stack Go/Java concurrency universes. |
| Default diagnose/debug path for common failures | Production problems must be locatable | Debugger, profiler, LSP, and diagnostics must cover common failures; feature inventory completeness is secondary. |
| Compatibility and deprecation discipline | Third parties must trust upgrades | Enforce LT-043 policy: no shims, no fake compatibility surfaces. |
| Change-gate enforcement | Protects simplicity | New syntax/runtime surface requires LT-042 / foundation change-gate evidence. |
| User-facing language/runtime manual | Converts philosophy and contracts into a dependable product surface | **Mandatory next language-product work.** Publish a stable, searchable manual that users can use to adjudicate behavior. It need not match JLS/JVMS length; it must be stable, versioned, and consistent with owning contracts. |

## 5. Staged (should do, not day-one blockers)

These strengthen the product and may be scheduled as finite owner tasks. They
are not permission to expand language surface while they remain open.

| Staged | Intent |
| --- | --- |
| Bytecode / ABI version machine | Make “old artifacts keep running across runtime upgrades” an explicit, versioned product capability. Stage it; do not treat Java-class binary compatibility as the day-one bar. |
| Deeper gradual-typing experience across modules | Make adding types pay off in larger codebases without copying Java’s nominal type system. |
| GC and performance evidence for real server/game loads | Publish measured boundaries and tuning guidance for product workloads; do not require ZGC-class collectors. |
| Production observability default path | One coherent path for logs, stacks, leaks, and basic metrics; do not require JDK Flight Recorder parity. |
| Package ecosystem beyond the minimum local/offline lane | Registry, auth, signing, and GA package UX are a separate product tier (see §6). |

## 6. Must not do (language-core non-goals)

These remain non-goals for the VJ language core and Language Platform identity.
Pursuing them as core work fails this product bar even if the five questions
are filled in rhetorically.

- Web-first or Promise-oriented language identity (closed `async`/`await`
  mechanism does not redefine VJ as a browser/Node product).
- Rust-replacement borrow checking or ownership inference.
- A complete copy of Go’s concurrency model.
- A TypeScript compatibility layer.
- An advanced type-system catalogue for its own sake.
- Workflow or Canvas syntax inside the language core.
- Java SE / `java.base` completeness as a success metric.
- HotSpot-class JIT as a product success criterion. VM + native (bundled LLVM)
  dual execution is a legitimate product answer; JIT may exist later as an
  optimization path, never as the bar for “real product.”
- Compatibility aliases, shims, or fake surfaces that pretend maturity.
- Promoting L4 ecosystem drivers (for example PostgreSQL/MySQL) into language
  stdlib; keep them behind Driver SPI / ecosystem packaging.
- Domain-specific syntax for every product category when a library contract
  can express the behavior.

### Package registry boundary

A public `vjpm` registry and GA package-ecosystem product are **out of language
core**. They must not be selected as language-foundation work. Minimum local /
offline package identity already owned by Stage Five remains; public registry
work requires its own product-tier owner plan when activated.

## 7. Reframing external comparisons

When comparing VJ to Java or other platforms, map gaps to this bar:

| External gap | VJ product meaning |
| --- | --- |
| JLS / JVMS thickness | Need adjudicable contracts and a user-facing manual; do not need a legal-style specification as the goal itself. |
| JMM / virtual-thread universe | Need the current task/async model to stay coherent everywhere; do not need a second concurrency philosophy. |
| HotSpot JIT | Need critical paths to be fast enough and measurable on VM and/or native; JIT is not the success criterion. |
| `java.base` breadth | Need L1 stdlib adequacy for server/game/tool products; do not run a stdlib arms race. |
| Maven Central | Need trustworthy packaging later as a separate product tier; do not expand language-core narrative around registry scale. |

## 8. Selection rule

Before starting language-layer work:

1. Confirm the work is allowed by product-direction order and does not reopen a
   closed owner scope without a new task.
2. Pass the mandatory five-question gate in §3.
3. Classify the work as **must** (§4), **staged** (§5), or reject it as
   **must not** (§6).
4. Enter through a finite owner task and/or accepted LT-042 proposal plus the
   foundation change gate.
5. Record evidence in the owning contract; do not mark completion from intent
   or partial runs.

## 9. Immediate language-product priority implied by this bar

With foundation and LT scopes closed, language-core work should not expand
features by default. The next language-product priority implied here is:

1. Publish and maintain the **user-facing language/runtime manual** (§4).
2. Keep portable release and VM/native semantic red lines closed and green.
3. Accept only proposal-gated work that clears §3 and is not forbidden by §6.
4. Schedule staged items in §5 only as finite owner tasks with product
   reproductions.

Bytecode/ABI versioning remains staged. Public registry and JIT productization
remain outside the language-core success bar.
