# C++ production-owner cutover contract

Status: current-source audit and implementation sequence. Complete production
cutover is not accepted. Rust remains outside the modification scope.

## Active work order

The user reaffirmed product integration as the first priority on 2026-10-04.
Complete selected-engine packaging, installation and public execution integration
before starting standard-library redesign. Keep the current selected standard
library inventory unchanged during this integration work. Its task-module audit
is retained under `docs/plan/evidence/cpp-stdlib-task-owner-audit-2026-10-04/`;
no standard-library source change or API retirement has been implemented.
Known semantic failures still require disclosure in acceptance results.

## Completion boundary

Five build-selected strategies have comparative evidence. That does not establish
the default CLI, installed product or released package. Completion requires an
explicitly selected C++ production owner across supported execution surfaces,
authenticated release content, correct source/artifact admission, and repeated
equivalent workloads on the actual delivered product. Preserve complete checking
of the static-import graph, including uncalled bodies, before effects.

## Confirmed source gaps

| Owner | Current source | Required replacement evidence |
|---|---|---|
| Default selection | `build/options.zig` defaults to `legacy` | Qualified selected owner and default-product receipts |
| Source execution | `src/main.cpp` calls `vj_cpp_product_run` for selected builds | Complete semantics and lifecycle on delivered binaries |
| Interactive execution | Selected no-argument invocation rejects the command, while explicit REPL uses the old VM | Coherent selected-owner interactive contract and implementation |
| Debug execution | Existing debug session creates the legacy VM | Selected-owner debugging and lifecycle validation |
| Installation | `build/runtime.zig` installs selected compiler image, server and runtime resources | Complete relocated runtime dependency closure |
| Standard library packaging | Selected build uses `cpp-runtime/stdlib`; existing staging expects `stdlib` | Manifest, staging and checker changed together |
| Package contents | Existing manifest lacks selected server/compiler/provider closure | Explicit selected-product content contract |
| Release entry flags | Packaging forwards validated strategy/startup flags through the guarded build entry | Actual per-target product identities and package acceptance |
| Identity | `build-info` reports strategy, startup and resolved build configuration; native build receipt binds required input hashes | Source provenance, full product identities and platform acceptance |

Do not infer a production replacement from a flag change or a matching version.
Do not preserve legacy execution through a silent fallback. Any public support
change needs its own explicit contract rather than an accidental implementation.

## Implemented artifact-selection correction

`scripts/build/release/package_artifacts.sh` no longer chooses the first matching
binary under `zig-out`. Unstaged packaging requires the caller's canonical
`VJ_ARTIFACT_ROOT` before output creation or build invocation. Explicit staged
input remains subject to existing stage-content checks.

[Focused verification](../plan/evidence/cpp-release-package-root-preflight-2026-10-04/verification.json) (unavailable)
checks five failure-boundary cases: missing root, empty root, shared root,
explicit isolated root and explicit staged input. The first three fail before
output creation or build invocation. The explicit-root case reaches staging with
that exact root; the staged case reaches stage-content lookup without a root.
Shell syntax and whitespace checks pass. These are intentional negative checks,
not a real build or archive qualification.

A supplied root or staged tree can still be stale. This correction establishes
deterministic input selection, not strategy, revision or package acceptance.
Multi-target inputs need an explicit target-to-root identity map; a first-match
filesystem search must not return.

## Implemented release-entry flag propagation

The package entry accepts the existing `-Dcpp-solution=<policy>` and
`-Dcpp-ir-startup=<policy>` flags. It validates supported values, rejects duplicate
or unknown arguments before mutation, and requires an explicit C++ solution for
`reachable`. Omitted options remain owned by `build/options.zig`; packaging does
not duplicate defaults. Flags are rejected when building is skipped because
they cannot authenticate the strategy in a prebuilt root or staged tree.

Production and candidate builds invoke `scripts/maintenance/vj_build.sh` with the
same Zig executable that passed the entry's version check. The guarded wrapper
owns build admission, process groups, timeout and disk protection. Existing nested
release propagation passes the selected strategy and startup mode to child builds.
This establishes argument routing, not final artifact identity.

[Source-bound checks](../plan/evidence/cpp-release-entry-selection-2026-10-04/verification.json) (unavailable)
pass four test methods comprising 32 isolated entry invocations: all five C++
strategies with both startup modes on both channels, legacy/eager, omitted flags,
invalid selections and prebuilt rejection. The guarded wrapper and compiler are
fixtures in these tests; real builds and archives are not executed. The initial
omitted-flag failure under Bash 3.2 is retained, and the nonempty invocation-array
fix passes the final run. Shell syntax and whitespace checks also pass.

## Replacement order and gates

1. Define the selected runtime content contract and update manifest, staging and
   content verification together. Include server, compiler, provider and standard
   library paths actually required by the selected product.
2. Bind target roots to machine-readable build receipts. Validate strategy,
   startup policy, target, configuration and artifact identities before copying.
   Propagate those selections through the guarded release build entry point.
3. Replace public interactive/debug execution owners and establish their semantic,
   resource and failure contracts. Avoid mixed execution ownership.
4. Build and extract fresh packages. Validate relocation, clean-environment
   execution, identity, dependency closure, backend/automation behavior and
   applicable artifact loading on those packages.
5. Repeat cold-source and valid-artifact startup separately, and equivalent
   sustained workloads on default, installed and packaged products. Retain failed
   pairs. The four current scored write-p95 failures remain unresolved.
6. Switch the default and retire replaced production owners only after the exact
   selected product passes these gates. Other targets require their own evidence.

Backend benefit is reliable deployment of the measured execution owner. Agent
benefit is explicit, verifiable ownership and failure diagnosis. Placement is
build/release tooling and execution integration, not a new language feature.
The immediate correction removes ambiguous discovery; remaining receipt and
closure work adds explicit release contracts. No runtime speedup is claimed.

## Native runtime relocation implementation

The selected content contract now drives fresh native macOS runtime staging and
verification. Dynamic dependency loads are rewritten within the declared stage,
and CLI aliases share one finalized signed image. This is relocation scope only;
formal release acceptance remains rejected until the remaining product gates pass.
[Implementation, checks and limits](vj-cpp-runtime-relocation-results-2026-10-04.md).

## Selected release input binding

The native macOS build graph emits runtime-input receipts from its actual
configuration and installed files. The selected public staging entry consumes an
explicit target map, preserving exact nested product roots and source hashes.
Thirteen actual verification commands pass; formal packaging still rejects
runtime-only content before output creation. The build lock's detached-group
ownership defect is fixed and its revised actual build confirms retirement.
[Results, provenance and remaining gates](vj-cpp-release-input-binding-results-2026-10-04.md).

## Persistent execution session boundary

The next public integration owner is a persistent selected C++ execution session.
The [session decision](vj-cpp-persistent-session-decision-2026-10-04.md) selects
stable catalogue identities and immutable submissions, with no accepted-source
replay. The initial global-state component supports authenticated direct layout
extensions while preserving values, roots and heap ownership. Exact one-shot
layout matching remains unchanged. Incremental admission, catalogue publication,
scheduler submission support, REPL wiring and debug ownership remain incomplete;
this component does not qualify any public interactive entry.
[Component checks, retained failure and limits](vj-cpp-session-global-revisions-results-2026-10-04.md).
