# VJ Developer Resource Governance Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This is the single registry for long-running development resource ownership.
Batch documents may reference these IDs, but must not duplicate their policy.

| ID | Object | Owner | Lifecycle rule | Default guard | Reclaim/exit action | Evidence | Status |
|---|---|---|---|---|---|---|---|
| RES-001 | `/tmp/vj-*`, `google-play-*`, `linkworld-*`, and deleted-open temp files | test/script owner | Every test owns one temporary root; matching roots are removable immediately when no process has an open handle; deleted-open files require owner exit before space is released | immediate after owner exit | `make vj-dev-resource-prune` | report before/after, `lsof` clean, deleted-open grouped summary | active |
| RES-002 | `.zig-cache`, `.vj-cache/native`, `zig-out`, `dist`, and per-run Zig caches | build owner | Reuse a profile cache; never create an unowned permanent cache; native artifacts are rebuildable but may be held by Docker/VM processes; generated outputs are review-only unless their owning lane is known; deleted-open build files remain charged to the holding process | 10 GiB build-start watermark; 20 GiB cache maintenance watermark | auto-prune old temp trees after build; prune idle native/Zig objects only with no open handles; report generated outputs and deleted-open files separately | `du`, `df`, active-writer list, Docker VM handle check, `lsof +L1` | active |
| RES-003 | `vj compiler-service` | service launcher | Service is owned by a launcher/runtime root and must end with its owner | no orphan PPID 1 services | graceful process-group reap | PID file, identity, parent check | active |
| RES-004 | native/debug test and LLDB | test runner | Bounded timeout and process-group cleanup | 2 hour default build timeout | terminate owned group and auto-prune | timeout/reap log | active |
| RES-005 | parallel Zig/native jobs | build scheduler | Shared profile cache and bounded concurrency | 4 native pipeline jobs | serialize standard Make builds and cap native pipeline default | job count, CPU/RSS | active |
| RES-006 | disk capacity | host guard | 20/10/5 GiB free-space stages | standard builds refuse below 10 GiB | prune rebuildable caches only | `df -h`, decision log | active |
| RES-007 | Docker data | Docker owner | Images/containers/build cache are rebuildable; volumes are data-bearing | no automatic volume deletion | prune non-volume data only | `docker system df` | partial |
| RES-008 | resource observability | maintenance owner | Every batch emits resource evidence; periodic launchd maintenance keeps safe cleanup from depending on a build finishing and writes bounded evidence | report before/after | archive compact report; user launchd schedule with bounded log | report artifact, launchd status, bounded log | active |
| RES-009 | direct build entrypoints and live build ownership | maintenance owner | Scripts invoking Zig directly must call `scripts/maintenance/vj_build.sh`; live VJ/Zig builds must have the guarded wrapper in their process ancestry | bypass audit | migrate by script family; archive/vendor exempt; report unowned live processes | direct-call audit, live ancestry audit | active |
| RES-010 | user-level rebuildable tool caches | developer/tool owner | `~/.cache/zig`, `~/.cache/uv`, `~/.gradle/caches`, and `~/.npm/_cacache` are reportable; prune only with the owning tool and no active writer | 5 GiB review watermark | report automatically; cleanup requires an explicit tool-specific action | `du`, active-writer list, package-manager check | active |
| RES-011 | Apple development caches and device data | mobile/dev owner | Xcode DerivedData and unused simulator data are rebuildable; iOS DeviceSupport and app containers require version/data review | 10 GiB review watermark | never delete device support or app containers automatically | `du`, installed/runtime inventory, owner review | active |

## Current implementation boundary

`scripts/maintenance/vj_dev_resource_guard.sh` owns the first safe host
guard. It reports resources, prunes only old named temporary directories and
files without open handles, and lowers priority for VJ/Zig work. It does not kill processes or
delete Docker volumes. `make vj-dev-resource-maintain` is the repeatable manual
cadence; standard Make builds also run an immediate quiet prune after completion,
and the user launchd job repeats the same safe prune every 15 minutes. Standard
builds are serialized, bounded, reniced, and reaped as owned process groups.
Direct executable shell entrypoints are audited by
`scripts/checks/maintenance/check_vj_build_entrypoints.py`.
