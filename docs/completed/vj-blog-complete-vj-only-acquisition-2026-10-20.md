# VJ Blog complete VJ-only acquisition

The current ReleaseSafe product completed the durable-effect Blog flow without
starting Node:

```text
python3 scripts/checks/product/check_vjblog_application_equivalence.py \
  --vj <ReleaseSafe>/bin/vj --vj-only \
  --output docs/plan/evidence/telemetry-sustained-20261020-blog-complete-v1
scope=VJ-only casesPerRuntime=75 nodeComparisons=not run
```

The flow creates its own migrated seed and validates public and administrative
responses, authentication and error paths, database effects, media/file effects,
route coverage, integrity checks, and clean shutdown. A separate seal verified
all consumed inputs and every retained file before releasing the 72,065,018-byte
expanded cohort. The compressed archive and manifest remain outside the
checkout. Cross-runtime equivalence, worker comparison, and quantitative
performance acceptance remain open.
