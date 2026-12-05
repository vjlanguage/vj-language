# Five-tier root and continuation qualification

As of 2026-10-19T05:49:59.517730+00:00. **RED; goal active; complete replacement correctness remains open.**

[Observation](../plan/metrics/vj-progress-observation-2026-10-19-tier-root-continuation.json) · [Verification](../plan/evidence/tier-root-continuation-20261019T053936Z/verification.json) (unavailable) · [Byte seal](../plan/evidence/tier-root-continuation-20261019T053936Z/seal.json) (unavailable) · [Design](../design/vj-tier-root-continuation-qualification-2026-10-19.md).

## Development movement

| Indicator | Previous checkpoint | Current checkpoint | Acceptance and remaining gap |
|---|---|---|---|
| Final goal conditions | 3/8 accepted | 3/8 accepted | 0 final conditions closed; G4/G5/G8 open; G6/G7 unknown |
| Known blocker families | 2 open | 2 open | Nonexhaustive inventory; no major blocker closure |
| Dedicated GC execution | 2 typed-slot and 2 baseline cases | Original four retained; 18 new root/continuation cases ×Fast/Safe passed | Actual typed, baseline, JIT, trace and AOT-image execution, live/dead String collection and exact cursor resume |
| Optional-code retirement with rooted frame | No dedicated five-tier reference matrix | Normal and retired continuation in each declared lane | Three committed scalar units survive; retired owner cannot reenter native code; typed continuation returns exact String handle |
| Checked artifact and native image | Existing product controls | New root matrix includes checked artifact restore and real AOT image encode/decode/load | Diagnostic fixture evidence; not ordinary source-cold or artifact startup acceptance |
| Managed child safepoints | Four original simple GC cases | 11 new cases/configuration collect at active and returned managed child boundaries | Seven normal native cases collect at parent boundaries; no GC inside native borrow |
| Active native lifecycle | 4 groups ×Fast/Safe passed | Retained unchanged | Real filesystem/bcrypt entered cancellation and joined close; bounded scope |
| Ordinary qualification | 122 jobs; 43 package cases /1,082 commands; 480 validated responses /24 clean exits | Retained by unchanged product/runtime/workload identities | No fresh ordinary product build or HTTP acquisition this checkpoint |
| Runtime defects repaired | Prior bcrypt repair checkpoint | 0 this checkpoint | Coverage and fixture admission/link corrections only |
| Performance | 0 accepted /6 unknown | 0 accepted /6 unknown | Every Node ratio unknown; no comparison |

Counts overlap and represent different scopes. They are not an overall completion percentage; 36 configuration results represent 18 new cases, not 36 features.

## Evidence and design decision

The workload is a fixed checked String caller with a scalar prefix, reference-producing function identity, unsupported IntToFloat conversion and String identity call. The live argument, scalar 42, exact one-unit cursor positions, converted 42.0, returned handle, unrelated garbage reclamation and final frame-release reclamation are checked. Per-function raw diagnostics independently require the selected native catalog and completed trace instructions. Normal native calls use the borrowed callee; typed and retired cases must expose managed child entry/return collection.

The confirmed gap was absent JIT/trace/AOT reference coverage in the dedicated GC gate, while existing five-tier partial calls used integers. The decision reuses canonical frame slots, roots, checked cursors and the production ComponentHeap/reference policy. No runtime owner, product selector, alternative backend or compatibility adapter was added. Only the maintained GC fixture and its two canonical link dependencies changed. The full source manifest, exact guarded commands/owner receipts, uniquely executed test archives, restored artifact/image assertions and raw profiles are bound in the linked verification. Ordinary products and all other authenticated runtime/workload inputs remain unchanged; prior qualification is retained by explicit reference.

Confidence is high for the pinned checked component matrix on the current Darwin emitter. Expected improvement is detection of reference lifetime loss, cursor replay and native reentry after retirement; runtime speed and application memory effects remain unknown. Initial link, product-entry and lazy-callee fixture failures are retained without acceptance credit, together with the rejected executables and source. C++ and acquisition/publication reviews completed without remaining findings.

## Remaining acceptance

- Complete the G4 semantic package, artifact, promotion, fallback and invalidation audit.
- Complete G5 lifecycle/GC/root acceptance beyond this pinned String/call matrix, using declared owning boundaries and current executable/application evidence. This matrix does not establish all reference shapes, scheduling boundaries or application lifecycle combinations.
- Acquire each required performance lane only after complete replacement correctness passes. Source-cold and checked-artifact startup, throughput, p95, CPU and memory need independent evidence.

Evidence/generated increment budgets are 1/2 GiB, fixture budget 16 MiB. Shared build roots are reused; storage records are sampled, not continuous peaks. No release, push or Node comparison is claimed. The original historical reset cause remains unknown. Environment-file work remains independent of the runtime mainline.
