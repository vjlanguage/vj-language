# C++ semantic startup: owner census

Status: accepted diagnostic observations from unchanged products, not a frontend
replacement or a new comparative score. Scope: five ordinary cold-source native
application processes on ARM64/macOS. Rust and Cargo are unchanged.

## Why this measurement

The previous direct-code-owner replacement removed the first-tier object and
LLVM/ORC publication pipeline. An archived application diagnostic then reported
about 18 ms under `semantic.analysis`. That outer scope includes dependency graph
preparation, not just checking function bodies. It is not evidence that the type
checker alone consumes 18 ms or that another implementation language will remove
that cost.

This capture uses the accepted 7,706-input products without a rebuild. Existing
startup, source-interface and semantic-detail observers are enabled. The populated
19-route public-read workload runs 120,000 valid requests per process with 16
persistent clients. Five processes validate 600,000 responses and normal exits.
Exact health, response, resource and lifecycle contracts independently replay.
No Node processes are run: this is ownership evidence, not a performance comparison.

## Measured boundaries

| Owner | Median wall observation | Range across five processes | Nesting |
| --- | ---: | ---: | --- |
| Outer semantic analysis | 20.450 ms | 19.272–22.226 ms | Includes graph preparation and entry analysis |
| Source interface preparation | 19.865 ms | 18.627–21.628 ms | Inside outer semantic analysis |
| Graph discovery and syntax retention | 10.032 ms | 9.422–11.792 ms | First graph interval |
| Dependency checking and publication | 9.808 ms | 9.188–10.027 ms | Second graph interval |
| Complete validation, including entry | 4.348 ms | 4.157–4.403 ms | Distributed through checking and entry analysis |
| Type-checking child scopes | 2.528 ms | 2.416–2.645 ms | Inside validation |
| Listener-effect child scopes | 1.167 ms | 1.095–1.206 ms | Inside validation |
| Initialization child scopes | 0.435 ms | 0.416–0.435 ms | Inside validation |
| Checked program lowering | 5.564 ms | 5.265–6.306 ms | Separate startup owner |
| Native scheduler setup | 0.011 ms | 0.010–0.021 ms | Policy-specific; not the previous AOT setup interval |

Module-load wall is 6.215 ms median inside graph discovery; edge scanning is
3.106 ms, with resolution nested inside it at 2.689825 ms. Imported-module pass
medians, summed within each process, are 1.094 ms for declaration collection,
2.439 ms for type resolution and 4.204 ms for validation. These pass totals
exclude entry validation. Host publication is nested in type resolution, and
named-function parameter inference is also inside that pass; neither may be
added as an independent cost.

The existing replay also retains imported-module parse sums: 3.915, 4.495, 4.149,
4.253 and 4.227 ms, with median 4.227 ms. Each process parses 222,339 imported
source bytes across its 53 canonical modules. This scope includes parser-session
creation and parsing and is nested inside module load. It does not isolate file
reads, lexical scanning, allocation or the entry parser. Removing the entire
outer graph interval cannot be justified from this smaller parse observation.

The replay checks conservation within each process. Medians of separately
summed child scopes are not an additive partition. These are wall observations,
not exclusive CPU shares. Diagnostic logging contributes overhead. Zero-valued
small scopes do not establish zero implementation cost. The earlier 18 ms AOT
observation and this native diagnostic are different scopes and captures; the
difference is not a regression or improvement measurement.

## Coverage and implications

Every process has exactly:

- 53 canonical imported-module parse owners and 171 graph edges.
- 159 distinct imported-module pass records: one collection, resolution and
  validation record for each module.
- 54 completed successful validation owners, covering those modules and entry.
- 697 reported declaration checks, 486 initialization body checks, 14,590
  expression checks and 3,792 statement checks.

The counts remain identical across all five processes. They prove coverage and
exclude repeated module-level parsing/pass publication in this capture. They
are visit counters, not unique AST node IDs. They do not prove that every
expression is visited only once, that named-function inference is necessary, or
that initialization checks duplicate the type checker.

Complete validation is a real startup cost, but its measured wall scope is about
4.35 ms. The approximately 20 ms outer scope contains both discovery and checking.
Deleting validation would violate the selected before-effects contract and would
not remove the full outer cost. A targeted redesign of listener or initialization
checking has a much smaller measured scope. No overall percentage gain is assigned.

## Mature design comparison and decision

[Go's checker API](https://go.dev/src/go/types/api.go) retains resolved identifier
objects, expression types and constants in `Info`, allowing later consumers to
use checked facts. Its [checker owner](https://go.dev/src/go/types/check.go)
organizes package checking state. A transferable principle is a compilation
session owning canonical declarations and checked expression facts, with lowering
consuming them. It does not imply that complete package checking is free or that
all useful semantic obligations fit one traversal.

VJ already lowers an admitted graph and recorded semantic facts through
`checked_source_program.hpp`. The census does not justify replacing that boundary
again, dropping checks, or changing function-signature semantics merely to remove
an unmeasured inference scan. Any additional replacement must identify actual
repeated work and quantify its cost first.

The next startup probe, if startup needs further reduction on a qualified
workload, should distinguish actual parsing, file reads, path/package probes and
module-load bookkeeping inside the measured 10 ms discovery interval. Allocation
or call-stack attribution is needed before selecting new containers or a new
parser. Replacing repeated immutable setup alone cannot explain this interval.

For the current five-policy acceptance failure, the larger confirmed abnormal
interval remains the [write-worker wait and connection queue](vj-cpp-write-latency-variance-root-ownership-2026-10-04.md).
The next corrective design decision should follow the measured persistence/VFS
wait mechanism. That runtime investigation and this startup census have distinct
evidence; neither explains the other retrospectively.

## Reproduction and evidence

`../plan/evidence/cpp-semantic-startup-owner-2026-10-04/` contains the acquisition
driver, fixed prerequisites, per-process reports and child logs, terminal command
receipts, reviewed independent replay and `replayed-semantic-owners.json`.
The replay checks exact argv and driver hashes, source/product/dependency identity,
canonical module/pass coverage, successful validation owners, phase nesting and
per-owner child-scope conservation. Existing scored performance remains in the
[dated five-policy report; evidence unavailable](vj-cpp-direct-code-owner-five-policy-results-2026-10-04.md).
