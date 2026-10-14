# C++ Reachable IR Startup Experiment

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status: rejected as a performance solution.** The experiment remains
selectable for reproducibility, but `eager` stays the default. It does not
replace or add to the five `cpp-solution` execution backends.

## Question

The ordinary source path spent about 69 ms in imported-function IR generation
in an earlier phase trace. The checked C++ backend later lowers only the
function closure reachable from its product entry. This experiment tested
whether building function bodies only for that closure would reduce cold
startup while preserving complete semantic checking.

## Design

`-Dcpp-ir-startup=reachable` leaves source parsing and semantic analysis
unchanged. It creates lazy IR declarations, records each deferred declaration's
owning symbol table and module, then follows function references from the
checked product entry. A body is generated before checked-CFG lowering when
the entry closure reaches it. `-Dcpp-ir-startup=eager` preserves the existing
all-bodies path and is the default.

The graph walk includes instruction operands, direct-call targets and
arguments, and phi incoming values. It preserves the builder's canonical
function name and owner context while filling a deferred declaration. Both
modes use the same ordinary C++ product runner and checked-CFG backend.

The implementation follows the separation between function metadata and
deferred executable code described in [V8's preparser design](https://v8.dev/blog/preparser),
but it does not defer parsing or semantic checking. The complete static check
of the transitive source graph remains before application entry.

## Validation

The ReleaseFast typed-slot product was built in both modes. The reachable
binary passed the ordinary VJBlog source-run probe for `/health`, `/api/posts`,
and `/api/metadata`; status, JSON content type, `nosniff`, and body hashes
matched the existing route contract.

An interleaved comparison ran ten eager/reachable pairs per mode. Each
observation served the ordinary cold-source `vj run vjblog/api.vj` path and
300 validated responses at concurrency 1, 4, and 16. Every measured response
body and relevant header passed the shared Node-equivalent contract. Raw rows,
build identities, and deterministic bootstrap intervals are in
[`cpp-ir-startup-eager-reachable-interleaved-2026-10-01.json`](../plan/evidence/cpp-ir-startup-eager-reachable-interleaved-2026-10-01.json).

| Concurrency | Reachable/eager ready time | Reachable/eager throughput | Reachable/eager p95 | Reachable/eager CPU/response | Reachable/eager RSS |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 0.972x (95% CI 0.970–1.001) | 0.993x (0.971–1.073) | 1.001x (0.966–1.058) | 1.000x (0.833–1.000) | 1.022x (1.021–1.023) |
| 4 | 0.994x (0.978–0.999) | 0.999x (0.987–1.007) | 0.999x (0.984–1.034) | 1.000x (0.917–1.100) | 1.016x (1.014–1.017) |
| 16 | 1.000x (0.971–1.005) | 1.006x (0.998–1.012) | 0.995x (0.988–1.002) | 1.000x (0.833–1.100) | 1.002x (1.001–1.003) |

The measured Node-relative startup ratio remained 3.214x–3.279x; throughput
remained 0.530–0.579 of Node. The small ready-time movement at concurrency 4
does not produce a stable, cross-load improvement, and reachable mode uses
slightly more memory. This does not explain or resolve the startup gap.

## Decision

Do not claim this experiment as a performance win. The split moved work from
the imported-functions phase into reachable-body materialization but did not
reduce end-to-end startup or improve sustained throughput. The result indicates
that body reachability alone is not the dominant cost; the next startup work
must target the shared source-interface/semantic pipeline and the work required
by reachable async handlers.

The C++ goal remains active. No Rust code was modified for this experiment.
