---
name: vj-language-release
description: Build, stage, verify and deliver versioned VJ language CLI distributions (VJ 语言发行包、编译器打包) for Linux glibc and musl on x86_64 and ARM64 and macOS ARM64. Use vj-product-artifacts for Website or VJBlog deployments.
---

# VJ language release

Read VERSION and include/vj/version.hpp. Preserve the exact release tag including any prerelease suffix. Resolve mismatches before compiling. Keep repeat builds in separate run directories with the same canonical filenames. Record source revision, local inputs, target, owner, resource budget and cleanup criteria under docs/plan/evidence/ before building.

## Build each target

Read scripts/build/release/stage_manifest.sh and build/release.zig for the current matrix. Use the following target and triple pairs.

| Target | Triple | Builder |
| --- | --- | --- |
| linux-x86_64 | x86_64-linux-gnu.2.35 | Ubuntu amd64 |
| linux-aarch64 | aarch64-linux-gnu.2.35 | Ubuntu arm64 |
| linux-musl-x86_64 | x86_64-linux-musl | Alpine amd64 |
| linux-musl-aarch64 | aarch64-linux-musl | Alpine arm64 |
| macos-aarch64 | aarch64-macos.13.3.0 | Apple Silicon |

Use independent working directories from the same source snapshot. Use Apple Clang on macOS with a 13.3 minimum for floating-point std::to_chars. Include tests/doctest, vendored inputs, licenses and VERSION. Exclude build outputs and caches. Match OS, architecture and libc for linker staging. Check Zig 0.16.0, LLVM_CONFIG and VJ_LLD_BINDIR pointing to target-native llvm-config and the directory containing LLD. Linux needs patchelf and binutils. Use the repository release workflow for dependencies. Bound concurrent jobs by available RAM.

Run Bash in each source root with target, triple and an empty absolute VJ_RELEASE_STAGE_DIR set. Save the log for that invocation.

```bash
set -eo pipefail
export VJ_RELEASE_STAGE_DIR LLVM_CONFIG VJ_LLD_BINDIR
bash scripts/maintenance/vj_build.sh install-vj-release -Doptimize=ReleaseFast \
  -Dtarget="$triple" -Drelease_subpath="$target" -j3 2>&1 | tee "$target.log"
export VJ_ARTIFACT_ROOT="$(sed -n 's/^Artifact root: //p' "$target.log" | tail -1)"
test -x "$VJ_ARTIFACT_ROOT/$target/bin/vj"
test -x "$VJ_ARTIFACT_ROOT/$target/bin/vjpm"
bash scripts/build/release/stage_artifacts.sh "$target"
```

Require the LLVM-enabled root except for an explicitly selected Linux or macOS
ARM64 build with `-Dllvm=false`. A no-LLVM stage omits the private linker and
must pass standalone AOT execution on the matching target. For Linux, also run
`scripts/checks/release/test_no_llvm_linux.sh`. For public macOS signing configure
VJ_RELEASE_CODESIGN_IDENTITY and VJ_RELEASE_REQUIRE_DEVELOPER_ID=1 with the
authorized identity. Label default local ad hoc signatures accurately.

## Assemble and test

Transfer the five staged bundle directories preserving modes and required libc symlinks into one fresh absolute VJ_RELEASE_STAGE_DIR. Set VJ_RELEASE_OUTPUT_DIR to a fresh absolute run directory.

```bash
export VJ_RELEASE_OUTPUT_DIR VJ_RELEASE_STAGE_DIR
VJ_RELEASE_CHANNEL=production VJ_RELEASE_USE_STAGED=1 VJ_RELEASE_SKIP_BUILD=1 \
  bash scripts/build/release/package_artifacts.sh
(cd "$VJ_RELEASE_OUTPUT_DIR" && shasum -a 256 -c SHA256SUMS)
```

Extract each final archive into a clean matching environment outside the checkout. Check VERSION and exact `vjlanguage <tag>` from bin/vj --version, and the matching tag from bin/vjpm --version. Check bundled linker startup when the stage includes a linker. Run a std.io hello program from source, build it with `bin/vj build hello.vj -o checked` and run the result with `bin/vj run checked`. Build and execute both `--emit executable` and `--emit executable --aot` variants. Run `vjpm install` and `vjpm install --frozen` in a three-member local workspace, then execute its application with the bundled `vj`. Assert the expected output every time. Use clean Ubuntu and Alpine containers with explicit --platform, and native ARM64 macOS. Retain failures and rerun affected archive checks after changes.

Deliver verified archives, SHA256SUMS and sbom together in a versioned Downloads directory. Verify the copied manifest there. Report targets, signing status, emulation and any gaps. Keep logs and retire only owned temporary products under the repository lock. Publishing and tagging require explicit authorization.

## Binary-only publication rule

Source is private build input only. Ship bin/vj, bin/vj-run and bin/vjpm with their required compiled dependencies, binary stdlib, version, licenses and runtime inventory. Never include source, headers, nested source archives, examples, syntax guides, tutorials or repository documentation. Learning material belongs on the separate site. Run scripts/checks/release/check_release_stage_content_contract.sh on each clean extracted bundle before delivery or upload, including previously built archives. Block delivery if this check or any source-independent smoke test fails. Never restore source files to make a test pass.
