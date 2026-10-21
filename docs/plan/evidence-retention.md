# Evidence retention and storage policy

Performance and correctness evidence remains the source of truth, but the
working checkout must not retain an unbounded number of expanded copies.
Evidence is managed by `scripts/maintenance/manage_evidence.py`.

The policy is deliberately fail-closed:

- A cohort is eligible only after its producer writes a verified `closeout.json`.
  Active markers, missing closeout records, invalid JSON, failed replay, and
  incomplete acquisitions remain in place and are reported as ineligible.
  A cryptographically sealed scoped acquisition may use `verifiedSeal: true`
  when it explicitly records that replay was not claimed; this preserves the
  distinction between archival integrity and semantic qualification.
- `archive` creates a gzip tar archive plus a manifest containing every source
  path, byte count, and SHA-256 digest. The archive is read back and verified
  before it is considered usable.
- The default command is a dry run. `--apply` is required for mutation.
  `--release-source` may be added only when the verified archive is outside the
  evidence root; source release happens after archive verification and records
  `sourceReleased` in the manifest.
- Failed and unsealed evidence is retained. It is never silently compacted or
  deleted because it may explain a later result or a failed acquisition.
- Archive roots should be placed on a separate volume when reclaiming local
  disk is important. The tool does not claim a space saving when archive and
  source are on the same filesystem until the source is released.

Typical operation:

```sh
python3 scripts/maintenance/manage_evidence.py inventory --json
python3 scripts/maintenance/manage_evidence.py verify --json
python3 scripts/maintenance/manage_evidence.py archive \
  --archive-root /Volumes/vj-evidence/archive --json
python3 scripts/maintenance/manage_evidence.py archive \
  --archive-root /Volumes/vj-evidence/archive --apply --release-source --json
```

The first `archive` command is a plan. The second performs the authenticated
archive and releases only sealed cohorts. Generated build products remain
owned by their experiment and are not deleted by this evidence tool; a product
may be released only by its owner after the archived manifest has preserved the
required evidence.

`verify` checks every retained archive's manifest digest and every member
digest in place. It does not extract the archive or recreate an evidence
cohort in the checkout.
