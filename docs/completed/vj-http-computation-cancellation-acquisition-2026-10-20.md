# HTTP computation cancellation acquisition

The current ReleaseSafe product binary passed the scoped HTTP computation
cancellation acquisition:

```text
python3 scripts/checks/product/check_vj_http_computation_cancellation.py \
  <ReleaseSafe>/bin/vj \
  --evidence docs/plan/evidence/telemetry-sustained-20261020-computation-cancellation-v1
status=passed-scoped observations=9 validatedResponses=42
```

Source, checked-program, and AOT lanes each covered cancellation, aborted
drain, and completed drain. The acquisition validated the target computation's
actual tier execution, exact request admission/publication ordering, response
status/body/header checks, active shutdown behavior, and clean process exit.

An independent seal re-hashed the acquisition inputs, generated artifacts, raw
traces, and validated responses. The 188,181,296-byte expanded cohort was
verified and released from the checkout only after archival verification. The
compressed archive is retained under the external evidence archive root. This
seal explicitly does not claim independent replay or the full replacement gate;
Node comparisons and performance acceptance remain unrun and unknown.
