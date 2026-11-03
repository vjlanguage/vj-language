# Linux Node checker dependency isolation

## Owning boundary and root cause

The Linux x86 checker container mounted the full macOS workspace. Its Node executable was ELF x86-64, but `benchmarks/http/node_modules/cmark-gfm/build/Release/binding.node` came from the host and was Mach-O ARM64. The first Blog Node process exited with `ERR_DLOPEN_FAILED` before readiness. A correct executable ISA does not establish the ISA of its transitive native dependencies.

This is checker infrastructure, not a VJ runtime change. Backend acceptance benefits from deterministic dependencies; agent diagnosis benefits from explicit target, version and lock identities. The placement is `scripts/maintenance/` and target-owned Docker storage. No core, standard-library or application behavior is added.

## Implemented boundary

The canonical Linux x86 checker container uses an independent named dependency volume keyed by Linux x86, Node 24 and the package-lock fingerprint. The installer uses the pinned Node 24.22.1 Linux x64 executable and existing Linux Clang. Acquisition mounts the populated volume read-only over the dependency path with `volume-nocopy`; it never installs into the host dependency tree. Networking is disabled for acquisition.

This follows [Docker volume mount and no-copy semantics](https://docs.docker.com/engine/storage/volumes/) and [npm ci's frozen lockfile contract](https://docs.npmjs.com/cli/v11/commands/npm-ci/). The design chooses platform-owned storage rather than import hooks, alternate application sources, or dependency-resolution adapters.

`check_node_dependency_target.py` rejects a relative Node path before Docker execution. A Python-only static phase checks Node SHA, canonical path, ELF class/ISA, lock identity and all active native builds and target prebuilds before running Node. Node platform/ISA/version must then match before native functional probes. The probes render Markdown and execute a SQLite query; every loaded native module must belong to the previously validated target inventory. npm's passive foreign prebuild files remain part of the package distribution inventory and cannot qualify as loaded target modules.

The host guard also requires the exact read-only named volume, matching target/lock labels, no nested mount override, and no native-module symlink escape. The x86 and ARM validators use distinct ELF machine identities. ARM execution or acceptance is not inferred from x86 results.

## Failure, lifetime and requalification

A mismatch fails before application acquisition. There is no host dependency fallback. The successful volume is reusable target infrastructure, not a new cache per run. Its owner, quota, lock and retirement policy are recorded in `current-linux-x86-node-dependencies-20261026T1/budget.json`. Installation caches and retired installer containers are disposable only after logs and identities are retained.

The failed Blog acquisition and preceding HTTP capture remain historical for the changed Node dependency environment. Reacquire all six paired application cohorts in a fresh namespace. The unchanged VJ producer, source graph, installed packages, verifier inputs and standalone computation observations must independently pass their existing authentication checks before reuse; the new runner performs those checks. A complete replacement gate must pass before any new Node performance acquisition.

## Acceptance evidence

The host dependency inventory contains 2,230 files and remains byte-identical. Linux installation contains 2,235 files using 51,074,835 bytes. Functional preflight loads the Linux x64 cmark and SQLite addons with Node ABI 137. Five unit tests cover ISA separation, foreign formats, read-only target mounts, nested overrides, relative executable rejection, and zero runtime-probe calls for foreign executable/addon identities. Current actual paired application acceptance is recorded separately; dependency preflight is not full language or GA acceptance.
