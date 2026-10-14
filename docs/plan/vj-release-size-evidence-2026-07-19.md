# VJ Three-Target Candidate Release Size Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-07-19

This records measurements from real candidate archives produced by
`scripts/build/release/package_artifacts.sh` with `VJ_RELEASE_CHANNEL=candidate`,
`VJ_RELEASE_SKIP_BUILD=1`, and verified target-native staged bundles. It is
not production acceptance and does not include the deferred `macos-x86_64`
target.

## Archive and unpacked sizes

| Target | Archive bytes | Unpacked bytes |
|---|---:|---:|
| linux-x86_64 | 148,166,008 | 476,237,824 |
| linux-aarch64 | 141,335,555 | 459,022,336 |
| macos-aarch64 | 57,070,008 | 185,335,808 |

## Shipped tool sizes (bytes)

| Target | vj | vjc | vjbuild | vjfmt | vjdoc |
|---|---:|---:|---:|---:|---:|
| linux-x86_64 | 12,475,192 | 62,320 | 50,288 | 308,296 | 193,936 |
| linux-aarch64 | 12,989,720 | 61,664 | 51,776 | 311,904 | 190,008 |
| macos-aarch64 | 1,420,736 | 74,704 | 72,032 | 124,352 | 124,544 |

## Bundled runtime-library sizes (bytes)

| Target | Library | Bytes |
|---|---|---:|
| linux-x86_64 | libLLVM-18.so.18.1 | 123,362,536 |
| linux-x86_64 | libicudata.so.70 | 29,479,648 |
| linux-x86_64 | libicuuc.so.70 | 2,240,408 |
| linux-x86_64 | libstdc++.so.6 | 2,600,304 |
| linux-x86_64 | libvj_core.so | 57,749,096 |
| linux-x86_64 | libvj_llvm_backend.so | 3,069,544 |
| linux-x86_64 | libnet_backend.a | 19,439,472 |
| linux-x86_64 | libvj_native_link.a | 15,183,258 |
| linux-x86_64 | libvj_stdlib_native.o | 1,616,280 |
| linux-x86_64 | remaining dynamic libraries | 3,934,072 |
| linux-aarch64 | libLLVM-18.so.18.1 | 116,173,792 |
| linux-aarch64 | libicudata.so.70 | 29,492,064 |
| linux-aarch64 | libicuuc.so.70 | 2,273,184 |
| linux-aarch64 | libstdc++.so.6 | 2,567,448 |
| linux-aarch64 | libvj_core.so | 57,363,776 |
| linux-aarch64 | libvj_llvm_backend.so | 3,202,952 |
| linux-aarch64 | libnet_backend.a | 19,823,048 |
| linux-aarch64 | libvj_native_link.a | 15,667,820 |
| linux-aarch64 | libvj_stdlib_native.o | 1,775,488 |
| linux-aarch64 | remaining dynamic libraries | 4,035,840 |
| macos-aarch64 | libLLVM.dylib | 126,559,728 |
| macos-aarch64 | libvj_core.dylib | 9,362,640 |
| macos-aarch64 | libvj_llvm_backend.dylib | 516,064 |
| macos-aarch64 | libnet_backend.a | 16,730,228 |
| macos-aarch64 | libvj_native_link.a | 11,775,936 |
| macos-aarch64 | libvj_stdlib_native.o | 1,172,048 |
| macos-aarch64 | libzstd.1.dylib | 649,648 |

The largest payload components are LLVM and ICU, followed by `libvj_core` and
the private native-link archives. The VJ CLI executable is not the dominant
source of release size.

## SHA256SUMS

```text
f642bd463bc1531804793bb5c8d86eb132da78c8ed9b6672a4dd10269ee4ed3f  vj-v0.2.0-beta.3-linux-x86_64.tar.gz
c940d0dd5845775d854d4d39fdd29544df703393c93a23a461a2dbeda506ad91  vj-v0.2.0-beta.3-linux-aarch64.tar.gz
b65156813d4f320c9532a113cd6d5df8d8fc389da6a3e36bd60caad85dea72ee  vj-v0.2.0-beta.3-macos-aarch64.tar.gz
```

## Verification provenance

- Each candidate archive passed the expanded unpacked-bundle clean-host gate:
  `vj --version`, `vj --help`, unknown-command rejection, `vj run`, `vj build`,
  generated-program execution, and `vjc`, `vjbuild`, `vjfmt`, and `vjdoc`
  `--version`. The observed tool version lines are `v0.2.0-beta.3` for all five
  tools. macOS aarch64 was exercised on the native host; Linux x86_64 and
  Linux aarch64 were each exercised in their matching Docker Compose runtime
  container without Zig, LLVM, or the repository checkout.
- macOS aarch64 stage: backend static contract, dependency closure, stable-tool
  smoke, and staged missing/incompatible-backend diagnostics passed.
- Linux x86_64 and aarch64 stages: Docker Compose target-native dependency
  closure, complete private linker sysroot, clean-PATH native-build smoke, and
  backend `$ORIGIN` runpath checks passed.
- Candidate package integration generated one SPDX 2.3 JSON SBOM beside each
  archive. Each SBOM binds the final archive SHA256, records source provenance
  and SPDX license expressions for VJ, LLVM, and bundled runtime components,
  and has complete staged-file SHA256 coverage: 145 files for each Linux target
  and 100 files for macOS aarch64.
