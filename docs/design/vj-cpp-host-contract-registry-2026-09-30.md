# Compiler-owned C++ host contract registry

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: the environment, internal string and stdout registry is implemented and validated in all five C++ strategies. General host-service coverage remains incomplete.

Host identity, module identity, checked parameter kinds, result identity and builtin declaration spelling must have one compiler-owned registry. Semantic registration and product binding consume this registry. Source spelling never grants a capability; only compiler-published identity metadata can bind a host function. Internal string primitives share the registry but are not source builtin declarations.

The first additional service is stdout. `intrinsic.io` delegates to a checked one-string Void capability owned by `std.io`. Output writes exact string storage bytes, including embedded NUL, and flushes stdout. Partial writes continue until complete; a write/flush failure propagates. External bytes already written cannot be rolled back on failure. No environment capture is required for stdout-only programs.

The registry does not select HTTP, filesystem or database implementations. Missing services remain rejected. No synthetic exports or successful no-op hosts are introduced. Ordinary `std.io` import, newline behavior, exact byte output, private identity spoof rejection and existing environment/string calls must be checked in all five strategies. This is correctness and service coverage work; full application performance remains unknown.

## Validation and ownership correction

All five product builds, five frontend checks, five backend builds, 40 backend tests and 25 source executions passed. The source executions cover stdout, ordinary functions with builtin-like names, environment mutation, string concatenation and imported ordinary-function identity. Evidence: `../plan/evidence/cpp-host-registry-stdout-2026-09-30.json`. The initial failed pass is retained separately.

The first pass exposed a symbol-owner defect: source functions shadowing builtins retained the builtin module path. Definitions and calls consequently acquired different linkage names. `symbol_rebind_builtin` now clears builtin capability, effects, declaration payload and linkage provenance when source declarations or module aliases take ownership. Table-owned symbol identity remains stable. A symbol-table regression and the semantic suite passed; the semantic analyzer subset passed 47 tests. This correction was reviewed separately.

The current full application probe still fails static service loading. All 18 paths reported as unreadable exist on disk; file existence does not prove that the loader successfully read or analyzed them. Evidence: `../plan/evidence/cpp-full-source-after-host-registry-2026-09-30.json`. No application readiness, HTTP response or performance result is claimed. Rust source hashes remained unchanged during the five-strategy validation.
