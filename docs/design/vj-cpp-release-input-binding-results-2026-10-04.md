# C++ release input binding results

Status: actual native macOS ARM64 selected build and public staging entry verified.
Complete product cutover, formal release acceptance and new performance acceptance
remain incomplete. Rust and standard-library implementation are outside this slice.

## Root correction

The nested release product lives inside its independently resolved target and
configuration namespace, then its declared release subpath. It is not a target
subdirectory of the outer graph's root. The selected staging route now consumes
an explicit input map containing the exact content root. It never reconstructs
or searches for another root and never falls back to the legacy copier.

The selected CLI reports its resolved target/triple, optimization, VJ runtime
linkage, sanitizers and LLVM availability in additive `build-info` fields. The
native macOS build graph compares this identity with its own configuration and
writes `CPP-BUILD.json` after required runtime files are installed. The receipt
hashes those exact inputs, including both identical CLI aliases, server, provider
and the unchanged 21-module standard-library inventory.

The receipt's scope is runtime inputs. It explicitly does not authenticate clean
source provenance or accept a formal release. Runtime linkage describes the
`single_file_native` choice, not the absence of shared system libraries.

## Verified path

Actual selection: `cpp-native-baseline`, eager startup, ReleaseFast, static VJ
runtime linkage, no sanitizer, target `macos-aarch64`. Resolved triple is
`aarch64-macos.11.0...15.6-none`. The build uses the guarded `vj-compiler` step with
an explicit release subpath; it does not establish that the full install or all
public tools are accepted.

The public `stage_artifacts.sh --cpp-inputs` entry accepts the exact root recorded
by that build, stages and relocates its dependencies, then verifies staged
configuration and original input hashes. Both the installed prefix and application
working directory are outside the repository during execution checks.

Thirteen verification commands pass:

- Capture and revalidate the explicit build input map.
- Run the actual public staging entry.
- Verify relocated CLI identity and database write/transaction/close behavior.
- Reject an uncalled invalid function before its output effect.
- Resolve provider and transitive zstd symbols to staged files in a separate
  loader process; this is not a claim that baseline application execution loads LLVM.
- Reject formal-stage acceptance and runtime-only formal packaging before output
  creation.
- Run four component suites, totaling 20 test methods, covering input identity,
  staged source/configuration binding, package preflight and build ownership.

[Actual inputs, receipts, commands, outputs and source snapshots](../plan/evidence/cpp-release-input-binding-owned-2026-10-04/README.md) (unavailable).

## Build ownership correction

Review exposed an existing process ownership defect: the build lock starts the
actual build in a separate session, so killing an outer wrapper group could leave
Zig running. The lock now preserves the detached group identity after its leader
exits, handles TERM/INT, applies bounded termination and reaping, confirms group
absence before releasing the lock and optionally publishes a fresh ownership
receipt. Lock waiting is interruptible and free-space probes are bounded.

Four regression tests pass for remaining children after leader exit, timeout,
SIGTERM and preservation of an existing receipt. The actual revised build records
child group `17205`, exit zero, reaping and confirmed retirement. Auto-pruning is
disabled for these captures and tests. Its inherited unbounded subprocess remains
a separate maintenance limitation; no pruning policy or cleanup is introduced here.

The earlier successful capture lacks inner-group receipts and is retained as
supporting raw evidence. The revised capture includes ownership proof. Its exact
executed producer is archived as `build-executed.py`. Two later producer cleanup
fixes are preserved separately in `build.py`, with explicit source identities;
isolated checks exercise inner-cleanup failure and stale ownership-file refusal.
They are not attributed retroactively to the executed build.

## Unmet gates

- Full public interactive/debug execution ownership and artifact admission.
- Formal package scope, archive extraction, signing/notarization where applicable,
  and delivery through the default owner.
- Selected staging and acceptance on other architectures and Linux.
- Deployment to the declared minimum macOS version. Local LLVM objects warn that
  they were built for a newer macOS version; current-host success cannot prove
  macOS 11 compatibility.
- Equivalent performance on the exact delivered generation. No new benchmark was
  run, and the four existing scored write-p95 failures remain unresolved.

The implementation benefits backend deployment and agent verification. Its owner
is build/release infrastructure, not a new language feature. Standard-library
redesign remains deferred until engine product integration is complete.
