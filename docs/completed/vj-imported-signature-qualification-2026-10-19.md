# Imported callable signature qualification

Status: scoped Fast/Safe qualification, independent raw verification and byte seal
passed. Full replacement gate remains false. No final condition or blocker family
was closed; no Node comparison ran.

## Delivered change

The indexed named-import path previously reconstructed a foreign callable's nominal
annotation in the caller scope and cached that wrong signature. A local same-name
Item caused an Item/Item mismatch; a related generic-body factory witness produced
inconsistent execution-instance signatures. Binding now borrows the exact defining
declaration's checked signature. Ownerless construction accepts only closed shapes
and otherwise declines before publication/cache insertion. No nominal check is
weakened and no alternate product path is introduced.

The preimplementation [contract](../design/vj-imported-signature-owner-2026-10-19.md)
records alternatives, lifetime, concurrency, failure and acceptance boundaries.
This core correction benefits backend package composition and deterministic agent
verification; it adds no API or platform feature.

## Evidence and movement

[Raw cohort](../plan/evidence/nominal-binding-attribution-20261019T030954Z/verification-scoped.json) (unavailable) ·
[Byte seal](../plan/evidence/nominal-binding-attribution-20261019T030954Z/seal-scoped.json) (unavailable) ·
[Quantitative board](../plan/metrics/CURRENT.md).

- Twelve baseline commands preserve six required failures on authenticated old
  products; four critical VJ files remain byte identical in the new maintained cases.
- nominalShadowValue and nominalFactoryWitness pass all ten ordinary commands in
  each build. Total maintained package coverage is 43 cases, 86 configurations and
  1,082 commands, up from 41/82/1,042. This is one root repair and four newly passing
  case/build configurations, not two independent features.
- Four isolated lexical controls pass on repaired Fast, including the previously
  failing function-value annotation control.
- Product/database checks pass 4/4. Provider reference commands pass 132/132;
  supplemental manifest, resolution, numeric, initializer and re-export checks pass.
- Maintained HTTP/Blog passes 480 validated responses and 24 clean exits, promotion
  12 target cases, computation cancellation/drain 18 observations and 84 responses.
  These overlapping populations must not be added into a completion score.
- 43,612 payloads are byte sealed. The previous larger service workload was not
  requalified and remains historical for its old producers.

Exact source, package identities, commands, inputs, producers and raw outcomes are
retained. Scoped C++ and Python review found no remaining false-credit issue after
build-command and baseline-command binding were strengthened. The one-shot batch
runner remains historical with documented interruption/timeout/rerun limitations;
all acquired jobs and applicable inner ownership proofs terminated in this cohort.

## Remaining gap

G remains 3/8 accepted and preserved; two major blocker families remain open. B2
still requires complete package/composition/invalidation and malformed full-pack/cache
failure atomicity acceptance. B1 requires complete lifecycle/GC/root/effect/shutdown
acceptance. All six performance metrics and Node ratios remain unknown. No prior
producer's measurement is inherited by the new products.
