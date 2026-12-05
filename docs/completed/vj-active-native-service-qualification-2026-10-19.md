# Active native service lifecycle qualification

As of 2026-10-19T05:38:01.935730+00:00. **RED; goal active; complete replacement correctness remains open.**

[Observation](../plan/metrics/vj-progress-observation-2026-10-19-active-host-close.json) · [Verification](../plan/evidence/active-host-close-20261019T052432Z/verification.json) (unavailable) · [Byte seal](../plan/evidence/active-host-close-20261019T052432Z/seal.json) (unavailable) · [Design](../design/vj-active-native-service-qualification-2026-10-19.md).

## Development movement

| Indicator | Previous checkpoint | Current checkpoint | Acceptance and remaining gap |
|---|---|---|---|
| Final goal conditions | 3/8 accepted | 3/8 accepted | 0 final conditions closed; G4/G5/G8 open; G6/G7 unknown |
| Known blocker families | 2 open | 2 open | Inventory is not exhaustive; no major blocker closure |
| Entered filesystem cancellation and close | Unqualified | 2 groups × Fast/Safe passed | Real incomplete FIFO write, 4 MiB exact bytes, EOF, terminal Tasks, queue outcome, native join |
| Entered bcrypt cancellation and close | Unqualified | 2 groups × Fast/Safe passed | Real BF_crypt held during owner cancellation/join, 6/4 total native entries, valid independent result or cancelled queue, clean exit |
| New runtime defects repaired | Previous repair checkpoint: 2 | 0 this checkpoint | Test-only qualification; no production runtime change |
| Maintained host fixture | 4 existing default groups | Existing groups plus POSIX active filesystem cancellation pass in Fast/Safe | Debugger controls are explicit integration diagnostics; no product selector |
| Ordinary qualification | 122 jobs; 43 package cases /1,082 commands; 480 validated responses /24 clean exits | Retained by unchanged runtime, workload and producer identities | No fresh HTTP acquisition or ordinary product rebuild this checkpoint |
| Performance | 0 accepted /6 unknown | 0 accepted /6 unknown | Every Node ratio unknown; no comparison |

Counts overlap and represent different scopes. They are not an overall completion percentage. The four new control groups produce eight configuration results, not eight new features.

## Evidence and decision

The current workload is the maintained filesystem/bcrypt host fixture, using the ordinary canonical services, Task store, cancellation scopes and native workers. The archived final fixture, exact Fast/Safe guarded commands and owner receipts, uniquely executed test binaries, raw debugger stacks, native-entry counts and process retirement receipts are authenticated in the linked verification. Runtime/package/workload inputs and nine ordinary products per configuration match the sealed parent, except the explicitly named test fixture. Parent qualification remains scoped to its fixed ordinary Express-shaped HTTP, Blog, package and promotion population; it is retained, not reacquired.

The confirmed acceptance gap was that queued cancellation and quiescent close did not prove retirement of already-entered native work. The design observes the owner inside its real close join while the worker is still inside a real native call, then resumes actual completion. Test barriers manipulate only fixture atomics. FIFO controls validate 4 MiB and descriptor EOF; bcrypt controls validate pending Tasks while the native PC is unchanged and distinguish independent queued success from shutdown cancellation. Expected improvement is stronger lifecycle acceptance and diagnosability; runtime speed, latency, CPU and memory improvements remain unknown.

Confidence is high for these pinned Darwin/POSIX native controls. They establish cooperative retirement and joined close within this scope. They do not establish forced interruption, rollback, mid-round crypto cancellation, timing guarantees, cross-platform release acceptance, all GC roots or complete G5. One initial debugger-resume attempt timed out, was fully retired and is retained as an invalid observer attempt with no acceptance credit. C++ and acquisition-verifier reviews completed without remaining findings.

## Remaining acceptance

- Complete the G4 semantic package, artifact, promotion, fallback and invalidation audit.
- Qualify managed-reference roots and fallback across optimized, trace and AOT paths; the whole G5 lifecycle/GC condition remains open.
- Establish every required performance lane only after complete replacement correctness passes. Source-cold and checked-artifact startup, throughput, p95, CPU and memory each require independent evidence.

Evidence/generated increment budgets are 1/2 GiB, fixture budget 16 MiB; shared build roots are reused. Storage records are sampled, not continuous peaks. No release, push or Node comparison is claimed. The historical original reset cause remains unknown. Environment-file work remains independent of the runtime mainline.
