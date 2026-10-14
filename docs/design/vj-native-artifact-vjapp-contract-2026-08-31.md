# VJ native artifact and portable `vjapp` contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Native executable, portable bytecode, and prepared startup-image
`vjapp` launcher semantics accepted — 2026-09-10

This document closes the P0-03 definition task without claiming that the
current native executable is a cross-target package. The shipped `.vjapp`
launcher currently supports portable bytecode and prepared startup-image
entries; native executable packaging remains a separate contract.

## Artifact classes

| Class | Current entry | Portability | Startup owner | Source/compiler at startup |
|---|---|---|---|---|
| Development cache | internal cache files | machine/worktree scoped | `vj run` compiler/runtime | may compile and write cache |
| Portable bytecode | `.vjbc` | compatible VJ VM/bytecode ABI; relocatable path | VJ VM | no source parse or compiler |
| Native artifact | executable from `vj build --emit exe` | exact target triple, native ABI, and staged dependency set | generated native runtime | no VJ source parse or compiler |
| Portable `vjapp` | `.vjapp` bundle | same compatible VJ runtime contract, with explicit target variant when native code is included | `vj start` launcher | portable bytecode and prepared startup-image entries shipped; native variant remains separate |
| Startup image | `.vjimg` | exact authenticated image/runtime/target contract | startup-image VM restore path | no source compile; separate v1/v2 contract |

## Native executable semantics

`vj build <entry.vj> --emit exe -o <path>` produces one target-qualified
executable. Its correctness identity includes target triple, runtime/native
ABI, compiler implementation, optimization configuration, linked native
dependency identities, and package/runtime-root requirements. Starting that
file does not read the VJ source or invoke the development compiler. A release
bundle is publishable only after its staged libraries, package assets, manifest,
and real listener are validated for the same target.

A native executable is not `.vjbc`, `.vjimg`, a VM heap snapshot, or a portable
cross-target binary. Missing or mismatched staged dependencies are startup
errors; they are never repaired by compiling source or selecting a different
local library.

## Portable `vjapp` semantics

The `.vjapp` is an application bundle, not another cache directory. Its
schema-1 manifest must name the application identity/version, entry kind,
runtime and bytecode/native ABI, target variant, stdlib/dependency identities,
package-root policy, asset/resource inventory, launch entry, and content
digests. Every path inside the bundle is relative to the bundle root; runtime
configuration and mutable data directories are injected by the launcher.

The VM-portable variant contains either a compatible `.vjbc` entry or a
target-qualified `.vjimg` prepared startup-image entry, plus its declared
application/package closure. A native variant is target-qualified and contains
the matching executable and staged native dependency closure. A launcher must
validate the manifest and all digests before starting, select only the declared
entry, and reject an incompatible runtime, ABI, target, missing asset, or
changed payload. It must not invoke the compiler, search the repository, or
fall back to a different local `stdlib`/package copy.

`vj start app.vjapp` is a current CLI spelling for the shipped portable and
prepared-image variants. `--emit vjapp` remains unsupported and fails closed
rather than masquerading as native or bytecode execution. This is an explicit
product boundary, not a compatibility shim.

## Evidence boundary

The focused checker
`scripts/checks/runtime/check_vj_native_artifact_vjapp_contract.py` proves the
current bytecode and native artifact lanes from one VJ fixture, relocates the
bytecode run, runs the native file after deleting its source, rejects corrupted
bytecode, starts a prepared `.vjimg` bundle without source, and verifies that
unsupported or corrupted `.vjapp` operations fail without a compiler
fallback. It does not close native `.vjapp` packaging, clean-machine package,
target matrix, or full release gates.
