# GA experiment cleanup

`scripts/maintenance/cleanup_ga_metrics.py` archives untracked
files under `docs/plan/metrics/`, verifies every archived file by SHA-256, and
then releases the original files. The archive and manifest retain repository-relative
paths and hashes. Tracked files, other evidence directories, build
products, databases, and Git history are outside its scope. Review the preview:
metrics can include plans and reports as well as experiment output.

After GA, stop all metrics producers and consumers and avoid Git operations in
this worktree for the entire run. The flags below are operator attestations; the
script cannot establish GA status or prove that other processes are stopped.
Choose a new archive directory outside the repository on storage with sufficient
space. No archive directory is created during the preview.

```sh
python3 scripts/maintenance/cleanup_ga_metrics.py --archive-dir /path/to/new-ga-metrics-archive
python3 scripts/maintenance/cleanup_ga_metrics.py --archive-dir /path/to/new-ga-metrics-archive --apply --ga-complete --producers-stopped
```

Keep the resulting `metrics.tar.gz` and `manifest.json` together. If release is
interrupted, the archive remains; inspect it and remaining source files before
retrying with a new archive directory. The script refuses symlinks and stops if
the candidate set or source bytes change during archiving. A failure during
release can leave a partially released set; the verified archive remains intact.

For sealed cohorts in `docs/plan/evidence/`, use the separate
`scripts/maintenance/manage_evidence.py` inventory and archival workflow. Active,
unsealed, and ambiguous acquisitions require their owner's closeout and must not
be treated as disposable. Build caches and experiment products require their own
ownership, archive, and build-lock checks; this command does not clean them.
