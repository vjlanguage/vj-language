# VJ service correctness acquisition

The current ReleaseSafe product binary passed the scoped VJ service
correctness acquisition with coordinated diagnostic tiers:

```text
python3 scripts/checks/product/check_vj_service_correctness.py \
  <ReleaseSafe>/bin/vj \
  --evidence docs/plan/evidence/telemetry-sustained-20261020-service-correctness-v1 \
  --diagnostic-tiers --coordinated-tiers
status=passed-scoped
```

Source, checked-program, and AOT lanes each validated 8 Express responses and
94 VJ Blog responses across migration, API, and worker services. Input
stability and generated artifact identities were verified. The acquisition did
not run Node comparisons and explicitly retained metrics as unknown.

An independent seal re-hashed the full cohort before archival. The
213,518,722-byte expanded cohort was released from the checkout only after
archive verification; its compressed archive and manifest remain under the
external evidence archive root. This is scoped VJ service evidence, not proof
of complete cross-runtime equivalence or quantitative acceptance.
