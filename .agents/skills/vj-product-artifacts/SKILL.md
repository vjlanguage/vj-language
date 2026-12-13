---
name: vj-product-artifacts
description: Build and verify Linux deployment artifacts for VJ Blog or the vjlang.com website. Use when creating, auditing, or reproducing either product's packaged release; not for deploying a live service.
metadata:
  short-description: Package VJ product artifacts
---

# VJ product artifacts

Use the repository's maintained packager for the requested product and read
[`docs/guides/product-artifact-release-sop.md`](../../../docs/guides/product-artifact-release-sop.md)
for artifact identity, acceptance, evidence, and cleanup requirements.

## Release filenames

Name every handoff archive with the product, calendar release version, Ubuntu
target, and CPU architecture. The first package for a product on a date has no
revision suffix; each additional same-day package increments the revision in
the version immediately after the date:

```text
vjblog-vYYYY.MM.DD[-rN]-ubuntu24.04-amd64.tar.gz
vj-website-vYYYY.MM.DD[-rN]-ubuntu24.04-amd64.tar.gz
```

Use the release date in Asia/Singapore as `YYYY.MM.DD`. For a repeated package,
use `-r2`, then `-r3`, and continue incrementing for each same-day revision.
Choose the next number after checking both the evidence and Downloads
directories; never replace an existing archive. Keep the same basename in both
locations.

- VJ Blog: `scripts/product/vjblog/package_single_linux.sh` produces its
  embedded single executable package. Use `package_nodefree_linux.sh` only when
  both native architecture packages are required.
- Official website: build the public and admin assets with the website lockfiles,
  then use `scripts/product/website/package_single_linux.sh` to combine them
  with the checked VJ API, standalone runner, Nginx, systemd, and install guide.
- Preserve existing worktree changes and never overwrite an existing archive.
  Keep build inputs and evidence in a task-specific location, and clean up only
  resources created for that acquisition.
- Verify the actual archive and run acceptance on its declared Ubuntu and CPU
  target. Report build, package inspection, and runtime acceptance as separate
  evidence. A local archive does not mean a live service was deployed.

Use the deployment guide shipped by the selected product package to prepare a
host. Production installation, service restart, or publication requires a
separate user request.
