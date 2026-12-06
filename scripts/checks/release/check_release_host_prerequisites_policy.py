#!/usr/bin/env python3
"""
Lock the shared maintainer-host baseline for Stage 9 release packaging.

This focused checker keeps the release contract honest by ensuring every
packaging claim starts from one explicit baseline host-prerequisites list
before later host-family-specific SDK/runtime requirements are layered on top.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Release Host Prerequisites",
    "Before claiming any native-host or cross-built release packaging evidence, the maintainer host must satisfy this shared baseline:",
    "- Zig `0.16.0` or later must be installed and callable as `zig`, because every documented `release-*` wrapper runs through `zig build`.",
    "- A working C++20 toolchain path for Zig's C/C++ compile steps must be available on that host, because the shipped `vj` artifact is built from `src/main.cpp` and the shared compiler core rather than from a prebuilt binary blob.",
    "- The archive/checksum tools used by the documented packaging examples must be present on the validation host: `tar` for non-Windows archive staging, `zip` for Windows archive staging, `rsync` for filtered documentation staging, and `shasum -a 256` for the `SHA256SUMS` manifest generation and verification contract.",
    "- The release checkout must contain the checked-in payload inputs that the current bundle and smoke contracts package directly: `examples/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.",
    "These are the minimum host prerequisites for any release packaging claim at all; later host-family sections may add stricter SDK or native-runtime requirements for specific targets, but they do not replace this shared baseline.",
    "Run `make check-release-host-prerequisites` after editing this section, release packaging prerequisites, or the documented archive/checksum tool assumptions so baseline host requirements stay locked to one contract.",
    "### macOS Host-Specific Prerequisites",
    "For any macOS native packaging claim or same-SDK-family macOS cross-build packaging claim, the maintainer host must also satisfy these target-family requirements:",
    "- The maintainer host itself must be macOS, because same-SDK-family macOS packaging evidence only exists when the host OS family matches the target `macos` family rather than crossing in from Linux or Windows.",
    "- A resolvable macOS SDK path must be available through `SDKROOT` or `xcrun --sdk macosx --show-sdk-path`, because the macOS target-family link path still depends on a real host SDK instead of a repo-shipped SDK bundle.",
    "- Xcode Command Line Tools or full Xcode must be installed far enough that the host can provide the Apple C/C++ toolchain path Zig uses for the `src/main.cpp`-backed release binary, including the `clang`/`clang++` and linker tooling that the macOS target-family build delegates to.",
    "- Native-host proof for a macOS release target still requires the host `arch` to match the target `arch`; when only the OS family matches, the result is same-SDK-family cross-built packaging evidence rather than native-host runtime proof.",
    "On the current `Darwin arm64` validation host, these rules mean `release-macos-aarch64` is the native-host packaging lane, while `release-macos-x86_64` remains same-SDK-family cross-built packaging evidence only until a matching macOS x86_64 host records the native smoke and runtime proof.",
    "### Linux And Windows Cross-Target SDK/Toolchain Prerequisites",
    "For any Linux or Windows packaging claim made from a maintainer host whose OS family does not match the target OS family, the host must also satisfy these target-family requirements before the result counts as cross-built packaging evidence at all:",
    "- The host must provide a target-family SDK/toolchain path that Zig can actually resolve for the requested `-Dtarget=<triple>` release wrapper, because `release-linux-x86_64`, `release-linux-aarch64`, and `release-windows-x86_64` do not reuse the current `Darwin arm64` host SDK family the way the macOS lanes do.",
    "- Linux-target packaging claims must provide the target Linux libc/sysroot inputs for the exact release triple being built (`x86_64-linux-gnu` or `aarch64-linux-gnu`), including the target-family headers, startup objects, and linker-visible runtime libraries that Zig's C/C++ link step consumes for the `src/main.cpp`-backed `vj` binary.",
    "- Linux musl releases must be built and staged on a musl Linux host so the bundled linker and runtime dependencies come from a matching musl environment; the target sysroot, startup objects, loader, and shared-library closure must match `x86_64-linux-musl` or `aarch64-linux-musl`.",
    "- Windows-target packaging claims must provide a Windows GNU target toolchain path for `x86_64-windows-gnu`, including the MinGW-w64 or equivalent Windows import libraries, startup objects, and PE/COFF linker-visible runtime inputs that Zig delegates to for the shipped `vj.exe` artifact.",
    "- These non-matching-host Linux/Windows builds remain packaging-only evidence even after the target SDK/toolchain is present; they do not become native-host smoke or runtime proof until a matching Linux or Windows host reruns the same `release-*` target and records the shipped smoke/runtime evidence on that native host.",
    "On the current `Darwin arm64` validation host, these rules mean `release-linux-x86_64`, `release-linux-aarch64`, and `release-windows-x86_64` only count as cross-built packaging evidence when the corresponding target SDK/toolchain path is installed and the documented `zig build ... install-vj-release` wrapper succeeds through that external target-family toolchain lane.",
)

REQUIRED_CONTRIBUTING_LINES: tuple[str, ...] = (
    "- Run `make check-release-host-prerequisites` after editing release host-prerequisite docs, packaging tool assumptions, or release payload-input requirements.",
    "- Treat `docs/project/RELEASE.md#release-host-prerequisites` as the canonical owner for the shared maintainer-host baseline required before any native or cross-built release packaging claim.",
    "- Treat Zig 0.16.0+, a working C++20 toolchain path for Zig's compile steps, the documented archive/checksum tools (`tar`, `zip`, `rsync`, and `shasum -a 256`), and the checked-in release payload inputs (`examples/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`) as the shared baseline host prerequisites for any release packaging claim.",
    "- Treat `docs/project/RELEASE.md#macos-host-specific-prerequisites` as the canonical owner for macOS native packaging and same-SDK-family macOS cross-build host requirements.",
    "- For any macOS packaging claim, require a macOS host plus a resolvable macOS SDK path through `SDKROOT` or `xcrun --sdk macosx --show-sdk-path`; do not present Linux or Windows cross-target builds as same-SDK-family macOS evidence.",
    "- For any macOS packaging claim, require Xcode Command Line Tools or full Xcode to provide the Apple `clang`/`clang++` and linker path Zig uses for the `src/main.cpp`-backed release binary.",
    "- Treat matching `os` plus matching `arch` as the only native-host proof for macOS release targets; if only the OS family matches, keep the result classified as same-SDK-family cross-built packaging evidence until a matching native macOS host records smoke and runtime proof.",
    "- Treat `docs/project/RELEASE.md#linux-and-windows-cross-target-sdktoolchain-prerequisites` as the canonical owner for Linux and Windows target-family SDK/toolchain requirements when the maintainer host OS family does not match the release target.",
    "- For any Linux or Windows packaging claim from a non-matching host OS family, require a target-family SDK/toolchain path that Zig can resolve for the exact `-Dtarget=<triple>` release wrapper before the build counts as packaging evidence at all.",
    "- For Linux cross-target packaging claims, require the exact target libc/sysroot inputs (`x86_64-linux-gnu` or `aarch64-linux-gnu`), including target headers, startup objects, and linker-visible runtime libraries for the `src/main.cpp`-backed `vj` binary.",
    "- For Windows cross-target packaging claims, require a Windows GNU target toolchain path for `x86_64-windows-gnu`, including MinGW-w64 or equivalent import libraries, startup objects, and PE/COFF linker-visible runtime inputs for the shipped `vj.exe` artifact.",
    "- Treat non-matching-host Linux/Windows builds as packaging-only evidence even when the target SDK/toolchain is present; they do not become native-host smoke or runtime proof until a matching Linux or Windows host reruns the same `release-*` target and records shipped smoke/runtime evidence.",
)


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    required_make_line = "check-release-host-prerequisites:"
    print(f"required_make={required_make_line}")
    if required_make_line not in makefile_text or "\t@python3 scripts/checks/release/check_release_host_prerequisites_policy.py" not in makefile_text:
        failures.append("missing Makefile target: check-release-host-prerequisites")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release host-prerequisites line: {line}")

    for line in REQUIRED_CONTRIBUTING_LINES:
        print(f"required_contributing={line}")
        if line not in contributing_text:
            failures.append(f"missing contributing host-prerequisites line: {line}")

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
