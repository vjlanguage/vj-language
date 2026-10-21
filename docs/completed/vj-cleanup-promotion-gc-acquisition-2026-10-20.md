# Cleanup promotion and GC acquisition

The current ReleaseSafe binary passed the VJ-only cleanup acquisition with
promotion and GC stress enabled:

```text
python3 scripts/checks/product/check_vj_cleanup_tiered_vj_only.py \
  <ReleaseSafe>/bin/vj \
  --evidence docs/plan/evidence/telemetry-sustained-20261020-cleanup-tiered-v1 \
  --promoted --gc-stress
status=passed-vj-only lanes=3
```

Source, checked-program, and AOT each completed 512 cancellation iterations,
early return, normal completion, nested LIFO cancellation, cleanup begin and
complete traces, GC root-domain traces, owned-file removal, and JIT-fallback
continuity. Node comparisons were not run.

The 49,129,927-byte expanded cohort was independently sealed and archived;
archive verification completed before source release. This is a scoped
cleanup/liveness qualification and does not establish full application
equivalence or performance acceptance.
