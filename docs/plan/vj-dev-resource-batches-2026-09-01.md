# VJ Developer Resource Governance Batches

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

The Matrix in `docs/plan/vj-dev-resource-governance-matrix.md` is the sole
policy registry. This file only schedules execution and defines batch gates.

## Batch 0 — baseline and ownership

Matrix IDs: `RES-001`, `RES-002`, `RES-006`, `RES-008`, `RES-010`, `RES-011`

Entry: `make vj-dev-resource-report`

Exit conditions:

- filesystem, cache roots, temporary roots, and VJ/Zig writers are observable;
- every cleanup candidate has a named owner and rebuildability class;
- the report is repeatable without modifying repository source.
- user-level tool caches are separated from application and device data.

## Batch 1 — immediate host guard

Matrix IDs: `RES-001`, `RES-008`

Entry: `make vj-dev-resource-maintain`.

Exit conditions:

- only expired, named, un-open temporary trees are deleted;
- active VJ/Zig/compiler-service processes remain running;
- before/after `df` and cache evidence are recorded in the execution output.

## Batch 2 — process ownership and timeout

Matrix IDs: `RES-003`, `RES-004`

Entry: standard Make builds use `scripts/lib/maintenance/with_vj_build_lock.py`
with an owned process group, a 2-hour timeout, low CPU priority, and post-build
pruning. `compiler_service.py` terminates its full owned process group.

Exit conditions: compiler-service stop/replacement and standard build timeout/
interrupt reap descendants; direct non-Make test launchers use the same wrapper
or are explicitly non-executable documentation examples.

## Batch 3 — cache reuse and bounded concurrency

Matrix IDs: `RES-002`, `RES-005`

Entry: standard Make Zig lanes route through the existing build lock; the
wrapper now applies a 4-job native pipeline default and auto-prunes expired
temporary trees after completion. The audit also covers `.vj-cache/native`,
which is rebuildable but must remain untouched while Docker/VM handles it.

Exit conditions: repeated standard Make runs do not create concurrent writers,
native job count remains within the registered limit, cache profile reuse is
measured across repeated runs, and `.vj-cache/native` has a measured idle
reclaim path. Idle cache-object pruning remains an explicit maintenance action
because it must never race an active compiler or Docker VM.

## Batch 4 — disk watermarks and Docker boundary

Matrix IDs: `RES-006`, `RES-007`, `RES-010`, `RES-011`

Entry: enforce the free-space decision table before heavy batches.

Exit conditions: low-space mode blocks new heavy work, prunes only rebuildable
non-volume data, leaves volumes and application/device data for explicit review,
and identifies user-level tool caches with their owning cleanup command.

## Batch 5 — regression and maintenance cadence

Matrix IDs: `RES-008`, `RES-009` plus all prior IDs.

Entry: run report, lifecycle interruption, timeout, repeated-cache, low-space
simulations, and `python3 scripts/checks/maintenance/check_vj_build_entrypoints.py`.

Exit conditions: one compact evidence report proves process, disk, cache, and
cleanup behavior together.

## Audit snapshot — 2026-09-01

- Passed: standard build-entrypoint audit, shell/Python syntax checks, disk
  watermark behavior, owned process-group timeout/reap, and safe temporary-tree
  cleanup behavior.
- Open: `RES-002` / Batch 3 still needs an idle `.vj-cache/native` reclaim. The
  cache is currently about 36 GiB and the guard observed two open Docker VM
  handles, so it correctly reclaimed `0 KB`.
- Newly confirmed: `lsof +L1` finds deleted-but-open files held by the Docker VM; the report now separates `/tmp/vj-*`, `zig-out`, `.cache`, `.vj-run-cache`, `.vj-cache`, and `.git` checkpoint/metadata instead of labeling the whole repository as VJ cache. The latest grouped size-field sum is about 2.0 GiB, dominated by `/tmp/vj-*` and `zig-out`; ordinary `du` cannot see this space until the owning VM/process releases its handles.
- Whole-disk review also found a separate iOS Simulator APFS container using about 17.5 GiB; this is outside the VJ project and is review-only device data.
- Partial by policy: `RES-007` / Batch 4 reports about 5.4 GiB of unused Docker
  volumes, but volumes remain explicit-review data and are not auto-deleted.
  Read-only inspection classifies roughly 2.7 GiB of named `vj-choice-*`,
  `vj-race-*`, and `vj-linux-release-cache` volumes as rebuildable candidates;
  `lw-release-ops_miniodata` (~1.65 GiB), PostgreSQL, and ERPNext volumes remain
  data-bearing and must not be grouped with cache cleanup.
- Audited and partially reclaimed: `RES-010` / `RES-011` found user-level
  rebuildable caches; npm content cache was cleaned, while Gradle caches and
  Xcode DerivedData were moved to the user Trash after open-handle checks. The
  uv cache remains active and was not touched.
- Closed an entrypoint gap during audit: benchmark and profiler build scripts
  now use the guarded wrapper, and the entrypoint checker scans `tools/` in
  addition to `scripts/`, `tests/`, and `vjblog/`.
- Closed the remaining executable Python-entrypoint gap during audit: runtime,
  stage, and release contract checks that execute `zig build` now route through
  the guarded wrapper; the entrypoint audit and Python compile checks pass.
- Strengthened the audit itself: executable Python files are now checked for
  literal `subprocess.run(["zig", "build", ...])` bypasses, and the current
  repository scan passes with no such residual.
- Verified the wrapper boundary from an unrelated current directory (`/tmp`):
  it returns to the repository root before locking, and the owned timeout and
  free-space watermark simulations returned `124` and `75` respectively.
- Verified same-root concurrency with two simultaneous lock owners: both
  exited `0`, elapsed time was `2.13s` for two one-second critical sections,
  and exactly one shared lock file was created.
- Added an explicit Docker-cache action for the reviewed VJ cache-volume class;
  it matches only dangling `vj-choice-*`, `vj-race-*`, and
  `vj-linux-release-cache` volumes and refuses by default. The Make target was
  exercised without confirmation and returned exit `2` without deleting data.
- Rechecked all seven cache candidates with `docker volume inspect`: each is a
  local-scope volume with no labels and no container links, while data-bearing
  volumes remain outside the candidate set. Deletion is still intentionally
  confirmation-gated.
- Executed the explicitly approved VJ Docker cache cleanup: all seven reviewed
  dangling cache volumes were removed successfully. The remaining Docker
  volumes are data-bearing or otherwise outside the VJ cache allowlist.
- Reviewed user-level caches again under low-space pressure: `~/.cache/uv` was
  left untouched because it has active handles; idle `~/.cache/zig` and
  `~/.cache/codex-runtimes` were moved to the user Trash for recoverability.
  macOS will not reclaim their blocks until those specific Trash items are
  permanently emptied; the whole Trash was not touched.
- Permanently removed 170 Finder Trash items whose names were limited to
  `vj-*`, `zig`, or `codex-runtimes`, plus 10 `__pycache__` items. Personal
  videos, images, APKs, and unrelated Trash entries were left intact. Fresh
  `df` evidence rose from roughly 2.7 GiB to 5.8 GiB available; the standard
  20 GiB build watermark is therefore correctly blocking heavy new builds.
- Continued low-space cleanup after the historical scan: permanently removed
  the unheld Docker installer staging tree
  `~/Library/Application Support/com.docker.install/in_progress` (about 2.1
  GiB), plus unheld TypeScript, Bun, and CocoaPods caches. Fresh `df` rose to
  about 7.9 GiB available; active Google, ShipIt, Codex, and uv caches were
  intentionally retained.
- Expanded the read-only report to include repository generated outputs,
  project-local caches, user-level tool caches, Apple development data, Docker
  reclaim data, and native-cache handle counts; the report and whitespace
  checks pass on the current host.
- Added an optional periodic launchd installer/uninstaller for the safe prune
  action. It is now installed as `gui/501/com.vj.dev-resource-guard` for
  15-minute execution; its current launchd state is `not running` because
  the calendar trigger has not fired yet. The job never invokes Docker volume
  deletion.
- Re-ran the safe maintenance action against the current host: it returned
  `0`, removed no expired temporary tree, and correctly reported `0 KB`
  reclaim because the native cache still has two open Docker VM handles. A
  fresh report also returned `0` and reproduced the deleted-open Docker VM
  total of about `2080.58 MiB` in its aggregate view.
- Closed a cleanup coverage gap found during audit: the safe temporary-root
  action now handles both expired `vj-*` directories and explicitly named
  `vj-*`/`google-play-*`/`linkworld-*` regular files, while excluding build
  lock files and preserving the open-handle check. The current run found no
  expired unheld candidate to remove.
- Exercised that new file path with an old unheld file and an old file held by
  a live child: the unheld file was reclaimed, the held file was preserved,
  and it was reclaimed only after the child released it.
- Re-ran the guarded `-l` lane twice with auto-prune disabled: both runs
  returned `0`; elapsed time fell from `0.63s` to `0.39s`, and both resolved
  to the same artifact root. This supplies current cache-reuse evidence without
  claiming that the full repository build is green.
- Added a runtime ownership audit after observing a live `zig build run` whose
  parent chain bypassed the VJ wrapper. The report now surfaces unowned live
  builds without terminating them; static entrypoint coverage and runtime
  process ownership are separate gates.
- Added `make check-vj-live-build-ownership` as an explicit gate. The observed
  unowned build exited during recheck, and the current gate now returns
  `VJ live build ownership: PASS`; a future direct build will fail this gate
  without being killed automatically.
- Closed the scheduled-observability gap: launchd now invokes a bounded-log
  runner at `~/Library/Logs/vj-dev-resource-guard.log`, retaining at most one
  rotated log. A manual kickstart produced `last exit code = 0` and a dated
  `scheduled prune exit=0` record.
- Not closed: Batch 5 still needs the combined repeat-run, idle-cache, low-space
  simulation, and evidence-report gate. A clean build is also not currently
  green because the existing cmark-gfm generated headers are missing.
