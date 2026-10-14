# VJ Release Modularization Candidate Acceptance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-20  
Task: `MOD-007`  
Scope: the current three-target candidate: `linux-x86_64`, `linux-aarch64`,
and `macos-aarch64`.

## Candidate artifacts

The final package command used current staged artifacts, not checkout binaries:

```bash
VJ_RELEASE_CHANNEL=candidate VJ_RELEASE_SKIP_BUILD=1 VJ_RELEASE_USE_STAGED=1 \
VJ_RELEASE_STAGE_DIR="$PWD/dist/mod007-stage" \
VJ_RELEASE_OUTPUT_DIR="$PWD/dist/mod007-final" \
  bash scripts/build/release/package_artifacts.sh
(cd dist/mod007-final/candidate && shasum -a 256 -c SHA256SUMS)
```

The resulting checked archive digests were:

```text
71d09a4b9098a3881a3a9bbe03f9c8fb69ac4e0dacf72e9582c954323cba2a4d  vj-v0.2.0-beta.3-linux-x86_64.tar.gz
1a1818298e5f9d99062ba07f265fc61019dd49d76bbe1c5d13b7a0fc8fd19ef8  vj-v0.2.0-beta.3-linux-aarch64.tar.gz
09b83398a9e8fe2531b4cdcddf4c4bdd6223e58dbb28d3d9297fae50648f8ddc  vj-v0.2.0-beta.3-macos-aarch64.tar.gz
```

## Whole-package result

The before values are the comparable `MOD-001` whole-package baseline; the
after values are the newly packaged candidate reports under
[`evidence/vj-release-mod007-2026-07-20`](evidence/vj-release-mod007-2026-07-20).

| Target | Archive before -> after | Unpacked before -> after | Exact duplicate bytes before -> after |
| --- | ---: | ---: | ---: |
| macos-aarch64 | 70,460,134 -> 58,294,722 | 247,738,535 -> 189,444,820 | 649,648 -> 0 |
| linux-aarch64 | 142,981,034 -> 94,701,677 | 465,776,672 -> 324,908,471 | 154,543,576 -> 1,248 |
| linux-x86_64 | 149,820,015 -> 99,892,190 | 482,913,004 -> 334,361,738 | 161,618,136 -> 1,168 |

The direct package-size improvement is linker-runtime de-duplication, not a
claim that moving code out of `bin/vj` alone saved bytes. The final reports
also record each binary, segments/symbol information, loader traces, debug
information accounting, and exact duplicate groups.

## Archive and clean-host validation

- macOS aarch64: the native host passed stage, content, closure, stable-tool,
  extracted archive closure, and extracted archive clean-host run/build smoke.
- Linux aarch64: target-native ARM64 Docker Compose passed the corresponding
  stage gates, archive closure, and clean runtime-container smoke with no Zig,
  global LLVM, package manager, or checkout mounted.
- Linux x86_64: AMD64 Docker Compose passed the corresponding stage gates,
  archive closure, and clean runtime-container smoke. This is QEMU structural
  evidence on the ARM64 validation host, not native x86_64 acceptance.
- Every stage now requires `MODULES.sha256`, containing exactly the network
  and workflow module hashes generated after relocation and macOS signing.

## Optional module negative matrix

`scripts/checks/release/check_release_optional_backend_diagnostics.sh` passed against the
native macOS aarch64 stage, native Linux aarch64 stage, and Linux x86_64
structural stage. For both optional modules it verifies missing module, missing
API symbol, ABI mismatch, and corrupt `MODULES.sha256` rejection by the content
contract. Probes use temporary copies only. Network native calls preserve their
existing diagnostic-plus-`null` behavior; workflow CLI failures return nonzero.

## Checksums, SBOM, signing, and notarization

`scripts/checks/release/check_release_candidate_sbom.py` verified the final three archive
digests, each SPDX 2.3 annotation binding its archive SHA256, and every staged
file SHA256 against its SBOM record. Coverage is 135 files for each Linux
archive and 104 files for macOS aarch64; `MODULES.sha256` is included.

The macOS candidate stage signs nested dylibs, public tools, and private linker
after relocation; dependency closure verifies the ad-hoc candidate signatures.
`scripts/checks/general/check_native_release_notarization_contract.py` passed, so production
requires an `Accepted` notarization record inside the bundle. Actual Developer
ID signing and Apple submission remain intentionally open until credentials
are available.

## Startup timing

The timing JSON records five fresh-cache cold samples and five shared-cache
steady samples after one warm-up. It extracts each archive and runs `vj run`
with `PATH=/nonexistent`, no Zig path, and an isolated cache.

| Target | Cold median before -> after (ms) | Steady median before -> after (ms) | Acceptance classification |
| --- | ---: | ---: | --- |
| macos-aarch64 | 49.883 -> 13.617 | 50.160 -> 10.090 | Native pass |
| linux-aarch64 | 2.036 -> 1.271 | 1.403 -> 0.908 | Native pass |
| linux-x86_64 | 23.444 -> 30.408 | 23.100 -> 25.420 | QEMU observation only |

The Linux x86_64 timing is excluded from the release performance claim because
the host is ARM64 and the AMD64 service is emulated. Both native target medians
improve, so the candidate does not regress ordinary `vj run` startup.

## Remaining production boundary

`MOD-001` through `MOD-007` are complete for the current three-target
candidate. A four-target production release remains outside this conclusion
until native Intel macOS evidence and a real Developer ID/notarization result
are attached; neither may be fabricated from Docker, Rosetta, or ad-hoc
signing.
