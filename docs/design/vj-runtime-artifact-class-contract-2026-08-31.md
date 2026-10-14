# VJ runtime artifact-class contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the first P2-01 separation slice — 2026-08-31

VJ keeps development compilation state, runnable bytecode, startup images,
and native executables as different artifact classes. A loader selects a class
from its owning format and never reinterprets one class as another.

| Class | On-disk identity | Owner | Startup rule |
|---|---|---|---|
| Development compile cache | `entry.manifest` with `artifact\tdevelopment-cache` and `cachemode` | `vj run` compiler/runtime | Mutable, source/toolchain scoped; may compile and publish cache state |
| Portable bytecode container | little-endian `BC_MAGIC` (`VJBC`, bytes `CJBV`) | VJ bytecode loader | Read-only VM load; no source parse or compiler |
| Startup image | little-endian `VJ_STARTUP_IMAGE_MAGIC` (`VJIM`, bytes `MIJV`) plus image header/flags | startup-image loader | Read-only image validation and VM restore; never a development cache |
| Native artifact | target executable format (Mach-O on macOS, ELF on Linux) | generated native runtime | Read-only process startup; no VJ source parse or compiler |

The cache manifest's `artifact` field is mandatory and currently accepts only
`development-cache`. It is covered by run-cache ABI version 23, so manifests
created before this discriminator are invalidated rather than guessed. The
`cachemode` field continues to describe the internal linked/split cache layout;
it is not an application artifact type.

`.vjbc` and `.vjimg` use different numeric magic values and headers. A native
executable is identified by the host executable format and target-qualified
build identity, not by either VM container magic. No class may be selected by
filename alone, and no invalid class may fall back to source compilation while
claiming a runnable artifact hit.

The focused
`scripts/checks/stages/check_stage12_2_artifact_class_boundary.py` gate proves
the four identities, executes relocated bytecode, startup-image, and native
artifacts from one VM/native fixture without source, and mutates the cache
manifest to verify an incorrect artifact class is rejected with source recovery
and an owning diagnostic.

This slice does not define the remaining startup-image header identity fields,
relocatable references, lazy restoration, size budget, or full clean-process
image gate; those remain separate P2-01 tasks.
