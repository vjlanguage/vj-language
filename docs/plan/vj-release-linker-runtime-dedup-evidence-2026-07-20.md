# VJ Release Linker Runtime Dedup Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-20
Task: `MOD-003`

## Direct cause and correction

Release staging copied the raw `libexec/vj-linker` tree before its canonical
bundle runtime was assembled. On Linux this retained a second full `libLLVM`
and ICU graph under the private linker directory. A later rpath rewrite changed
the copied ELF files before the first attempted hash comparison, so identical
payloads were no longer comparable by hash.

The fixed order is:

1. Stage canonical LLVM/runtime dependencies under `lib/`.
2. Remove byte-identical files from `libexec/vj-linker/lib/` before rpath
   relocation.
3. Make LLD and any remaining private linker library search the canonical
   bundle library directory through a package-relative rpath/RUNPATH.
4. Skip a recursive linker dependency copy when the matching canonical runtime
   already exists.
5. Reject a staged release if a private runtime still duplicates canonical
   `lib/` content or lacks the canonical runtime path.

The new gate is
[`scripts/checks/release/check_release_linker_runtime_dedup.py`](../../scripts/checks/release/check_release_linker_runtime_dedup.py)
and is invoked by `scripts/build/release/stage_artifacts.sh`.

## Before and after whole-package results

| Target | Archive before | Archive after | Archive delta | Unpacked before | Unpacked after | Unpacked delta | Exact duplicate bytes after |
|---|---:|---:|---:|---:|---:|---:|---:|
| macos-aarch64 | 70,460,134 | 70,461,102 | +968 | 247,738,535 | 247,740,728 | +2,193 | 0 |
| linux-aarch64 | 142,981,034 | 91,663,804 | -51,317,230 | 465,776,672 | 311,810,710 | -153,965,962 | 1,248 |
| linux-x86_64 | 149,820,015 | 96,911,951 | -52,908,064 | 482,913,004 | 321,812,680 | -161,100,324 | 1,168 |

The tiny remaining duplicate groups are release metadata copies, not linker
runtime libraries. The macOS change removes its small duplicate runtime but
does not materially change the compressed archive. Linux removes the actual
duplicated LLVM/ICU graph and produces the expected whole-package reduction.

## Verification

- `bash -n scripts/build/release/stage_artifacts.sh` and Python compilation passed.
- macOS aarch64: stage, CLI boundary gate, linker-runtime dedup gate, and the
  clean-PATH stable-tool smoke passed on the native host.
- Linux aarch64: stage, CLI boundary gate, linker-runtime dedup gate,
  dependency closure, and clean-PATH stable-tool smoke passed in the native
  ARM64 Docker Compose environment.
- Linux x86_64: the same stage/gate/closure/smoke commands passed through the
  `linux/amd64` Compose environment. On this ARM host that remains an emulated
  comparison run, not native x86_64 release acceptance.
- New archives, `SHA256SUMS`, and SPDX SBOM sidecars were produced from the
  verified three-target stage.
- The three post-fix raw reports are:
  [macos-aarch64.json](evidence/vj-release-bloat-mod003-2026-07-20/macos-aarch64.json),
  [linux-aarch64.json](evidence/vj-release-bloat-mod003-2026-07-20/linux-aarch64.json),
  and [linux-x86_64.json](evidence/vj-release-bloat-mod003-2026-07-20/linux-x86_64.json).

For every post-fix archive, loader traces show `vj run` and Workflow VM
execution succeed without loading `libLLVM` or `libvj_llvm_backend`; `vj build`
succeeds and loads both components only on the native-codegen path.

## Next decision

`MOD-004` is conditional. The baseline records a roughly 19 MB
`libnet_backend.a` native-link input, but that alone is not evidence that
ordinary execution owns or loads a network backend. The next task must first
measure its ownership and process-loading path before authorizing any network
module extraction.
