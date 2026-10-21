# Archived coordinated-tier audit

The tier coverage checker now accepts both expanded service cohorts and their
verified gzip archives. Auditing the sealed service archive directly passed:

```text
python3 scripts/checks/product/check_vj_tier_coverage.py \
  /Users/linkworld01/.local/share/vj/evidence-archive/telemetry-sustained-20261020-service-correctness-v1.tar.gz
```

The archive contains 12 authenticated observation files across source,
checked-program, and AOT lanes. All five coordinated tier records are present;
the audit reports 12 borrowed-overlap profiles. Node comparisons were not run
and performance remains unknown. Reading the archive directly avoids expanding
the 213 MiB cohort back into the checkout.
