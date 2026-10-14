# VM Owner Admission Fast-Path Trial (Rejected)

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Problem and evidence

The ordinary warm linked-image VJBlog run remains well above the performance
gate. A 20,000-request metadata diagnostic recorded 4,208,716 baseline native
calls and 2,634,668 mid-tier native calls. Each corresponding native-call
boundary constructs `VmExecutionScope`; the current constructor compares the
current OS thread with the VM's registered owner on every entry. The enclosing
interpreter execution already holds an admitted scope while these synchronous
nested calls run.

This is a high-frequency repeated check, but its exclusive CPU cost has not
been measured. This change is a bounded experiment aimed at reducing request
CPU and p95. The ordinary-path benchmark decides whether the change stays.

## Trial result and disposition

The implementation temporarily reused same-thread, same-VM owner admission
across nested scopes. The focused runtime tests and ReleaseFast build passed.
Five counterbalanced ordinary-path pairs each served 20,000 requests at
concurrency four with linked-image selection, the populated SQLite fixture,
full response validation, and graceful shutdown. Against the immediately
preceding five-pair run:

| Metric | Before median (range) | Trial median (range) | Change |
|---|---:|---:|---:|
| VJ throughput | 9,536 req/s (9,224–10,138) | 9,704 req/s (9,691–10,665) | +1.8% |
| Node throughput | 28,473 req/s (27,325–32,288) | 28,836 req/s (27,778–33,290) | +1.3% |
| VJ CPU / response | 0.189 ms (0.1665–0.1960) | 0.184 ms (0.1605–0.1860) | -2.6% |
| Node CPU / response | 0.0765 ms (0.0700–0.0775) | 0.0760 ms (0.0680–0.0765) | -0.7% |
| VJ p95 | 0.675 ms (0.644–0.722) | 0.666 ms (0.587–0.673) | -1.3% |
| Node p95 | 0.235 ms (0.203–0.254) | 0.233 ms (0.187–0.236) | -0.6% |

The paired spread overlaps and the Node control shifted by similar amounts.
The observed VJ/Node CPU ratio changed from 2.47x to 2.42x; the p95 ratio
changed from 2.88x to 2.86x, and throughput remained 33.5% versus 33.7% of
Node. These results do not establish a causal gain. The owner-admission
optimization and its focused-only test were removed. Keep this as a rejected
performance hypothesis; it does not explain the remaining request-path gap.

The trial report is
`owner-admission-fast-path-5x20k-c4-2026-09-27.json` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/ordinary-path-refresh/owner-admission-fast-path-5x20k-c4-2026-09-27.json`).
The comparison is
`internal-call-boundary-warm-repeat-5x20k-c4-2026-09-27.json` (unavailable retained target: `../research/evidence/vjblog-current-performance-2026-09-27/raw/ordinary-path-refresh/internal-call-boundary-warm-repeat-5x20k-c4-2026-09-27.json`).

## Proposed design (not implemented)

The proposal kept `VmExecutionScope` as the only product admission capability. On first
entry for a VM on a thread, it verifies the immutable owner thread and records
that admission in a private thread-local slot. Nested scopes for the same VM
on the same thread can reuse that live admission. A different VM still requires
its own owner check. Scope exit restores both the VM context and the previous
admission, including for nested calls across VMs.

The admission slot is distinct from the legacy current-VM TLS. Calls to
`vj_vm_native_enter_impl` and `vj_vm_native_leave_impl` do not create or extend
an owner admission. A foreign thread that installs the legacy current-VM
pointer must still fail `VmExecutionScope` admission. TLS is per OS thread, so
an async continuation resumed on another thread must establish admission
there before touching VM state.

## Intended invariants and failure behavior

- Only an owner-thread comparison performed by `VmExecutionScope` can create
  an admission.
- The VM's registered owner is immutable during VM lifetime.
- Admission is scoped, thread-local, and keyed by VM identity; it is never
  stored in the VM as a reusable global or process-wide cache.
- A nested entry for another VM performs full owner validation and restores
  the previous VM admission at scope exit.
- A null VM follows the existing context policy and does not create an
  admission.
- Failed admission leaves both TLS values unchanged and remains observable
  through the false scope result.
- Legacy TLS installation alone never bypasses owner validation.

## Trial validation

Focused runtime tests must cover owner-thread entry, nested same-VM entry,
nested cross-VM restoration, foreign-thread rejection after legacy TLS
installation, and rejection before VM state access. Run the VM/runtime suites,
ReleaseFast build, and forced-GC async HTTP route check.

Then run repeated, counterbalanced, uninstrumented ordinary `vj run` and Node
comparisons on the existing populated VJBlog workload. All response bodies,
headers, status codes, and graceful shutdown must validate. Compare CPU per
valid response and throughput first, then p95 and readiness. Keep this change
only if the improvement repeats outside the established run-to-run spread and
no other metric regresses materially. This mechanism-level experiment does not
change the async activation or GC ownership contract.

## Cross-runtime rationale

Node associates an `Environment` with one event loop and one V8 isolate, and
native callbacks recover that execution context from their environment or
callback context rather than rebuilding the association from scratch for
every nested operation. Go similarly keeps the current runtime execution
identity in thread-local runtime state, while its scheduler explicitly
transfers work at goroutine park/resume boundaries. VJ uses a narrower
adaptation: it reuses only a live owner admission on the same thread and the
same VM; it does not treat a cached VM pointer as proof of thread ownership.

References:

- [Node.js source architecture](https://github.com/nodejs/node/blob/main/src/README.md)
- [Go runtime implementation notes](https://github.com/golang/go/blob/master/src/runtime/HACKING.md)
