#!/usr/bin/env python3
"""
Lock the documented release-target inventory to the real build graph.

This check keeps the Stage 9 release matrix honest by verifying that each
documented `release-*` target still maps to the canonical `src/main.cpp`
pipeline through `install-vj-release`, with the expected Makefile wrapper,
target triple, and output subpath. Release registration is owned by
`build/release.zig`; the executable and install seams are owned by
`build/runtime.zig` and `build/context.zig`.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


EXPECTED_CROSS_TARGETS: tuple[tuple[str, str], ...] = (
    ("linux-x86_64", "x86_64-linux-gnu.2.35"),
    ("linux-aarch64", "aarch64-linux-gnu.2.35"),
    ("linux-musl-x86_64", "x86_64-linux-musl"),
    ("linux-musl-aarch64", "aarch64-linux-musl"),
    ("macos-x86_64", "x86_64-macos.10.15.0"),
    ("macos-aarch64", "aarch64-macos.11.0.0"),
)

EXPECTED_MAKE_WRAPPERS: tuple[tuple[str, str], ...] = (
    ("release-all", "release-all"),
    ("release-linux", "release-linux-x86_64"),
    ("release-linux-arm", "release-linux-aarch64"),
    ("release-linux-musl", "release-linux-musl-x86_64"),
    ("release-linux-musl-arm", "release-linux-musl-aarch64"),
    ("release-macos", "release-macos-x86_64"),
    ("release-macos-arm", "release-macos-aarch64"),
)

REQUIRED_DOC_LINES: tuple[str, ...] = (
    "## Release Target Inventory",
    "All release-line targets build the same canonical `src/main.cpp`-backed `vj` executable through `install-vj-release`",
    "Run `make check-release-target-inventory` after editing this table, `build.zig`, or the release wrappers so the documented inventory stays locked to the real build graph.",
    "| `release-all` | `make release-all` | aggregate of all GA release triples |",
    "| `release-linux-x86_64` | `make release-linux` | `x86_64-linux-gnu.2.35` |",
    "| `release-linux-aarch64` | `make release-linux-arm` | `aarch64-linux-gnu.2.35` |",
    "| `release-linux-musl-x86_64` | `make release-linux-musl` | `x86_64-linux-musl` |",
    "| `release-linux-musl-aarch64` | `make release-linux-musl-arm` | `aarch64-linux-musl` |",
    "| `release-macos-x86_64` | `make release-macos` | `x86_64-macos.10.15.0` |",
    "| `release-macos-aarch64` | `make release-macos-arm` | `aarch64-macos.11.0.0` |",
)

REQUIRED_BUILD_LINES: tuple[object, ...] = (
    'default_canonical_release_cli_driver = "src/main.cpp"',
    'const install_vj_release_step = b.step("install-vj-release",',
    'release_cmd.addArg(b.fmt("-Drelease_subpath={s}", .{ct.name}));',
    'release_cmd.addArg("install-vj-release");',
    ('const vj_exe_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";',
     'const command_name = if (target.result.os.tag == .windows) "vj.exe" else "vj";'),
    ('.dest_sub_path = b.fmt("{s}/bin/{s}", .{ sub, vj_exe_name }),',
     'b.fmt("{s}/bin/{s}", .{ sub, command_name })'),
)


def fail(items: list[str]) -> int:
    print("status=FAILED")
    for item in items:
        print(item)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    build_sources = (
        repo_root / "build.zig",
        repo_root / "build/release.zig",
        repo_root / "build/runtime.zig",
        repo_root / "build/context.zig",
    )
    makefile = repo_root / "Makefile"
    release_doc = repo_root / "docs/project/RELEASE.md"
    missing: list[str] = []

    build_text = "\n".join(path.read_text(encoding="utf-8", errors="ignore") for path in build_sources)
    makefile_text = makefile.read_text(encoding="utf-8", errors="ignore")
    release_doc_text = release_doc.read_text(encoding="utf-8", errors="ignore")

    for line in REQUIRED_BUILD_LINES:
        if isinstance(line, tuple):
            print("required_build=release inventory anchor (legacy/current)")
            if not any(option in build_text for option in line):
                missing.append(f"missing build.zig release inventory anchor (legacy/current): {line[0]}")
        else:
            print(f"required_build={line}")
            if line not in build_text:
                missing.append(f"missing build.zig release inventory anchor: {line}")

    for line in REQUIRED_DOC_LINES:
        print(f"required_doc={line}")
        if line not in release_doc_text:
            missing.append(f"missing release inventory doc line: {line}")

    for wrapper, target in EXPECTED_MAKE_WRAPPERS:
        print(f"required_make_wrapper={wrapper}->{target}")
        wrapper_pattern = re.compile(
            rf"^{re.escape(wrapper)}:\n(?:\t[^\n]*\n)*\t@(?:\$\(ZIG\)|zig) build {re.escape(target)}$|"
            rf"^{re.escape(wrapper)}:\n(?:\t[^\n]*\n)*\t@\$\(VJ_BUILD\) {re.escape(target)}$",
            re.MULTILINE,
        )
        if not wrapper_pattern.search(makefile_text):
            missing.append(f"missing Makefile wrapper mapping: {wrapper} -> {target}")

    for name, triple in EXPECTED_CROSS_TARGETS:
        target_snippet = f'.{{ .name = "{name}", .triple = "{triple}",'
        print(f"required_cross_target={name}:{triple}")
        if target_snippet not in build_text:
            missing.append(f"missing cross-target inventory row in build.zig: {name} / {triple}")

    required_full_rows = (
        "| `release-linux-x86_64` | `make release-linux` | `x86_64-linux-gnu.2.35` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-x86_64 -Dtarget=x86_64-linux-gnu.2.35 install-vj-release` | `zig-out/linux-x86_64/` | `zig-out/linux-x86_64/bin/vj` | `src/main.cpp` |",
        "| `release-linux-aarch64` | `make release-linux-arm` | `aarch64-linux-gnu.2.35` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-aarch64 -Dtarget=aarch64-linux-gnu.2.35 install-vj-release` | `zig-out/linux-aarch64/` | `zig-out/linux-aarch64/bin/vj` | `src/main.cpp` |",
        "| `release-linux-musl-x86_64` | `make release-linux-musl` | `x86_64-linux-musl` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-musl-x86_64 -Dtarget=x86_64-linux-musl install-vj-release` | `zig-out/linux-musl-x86_64/` | `zig-out/linux-musl-x86_64/bin/vj` | `src/main.cpp` |",
        "| `release-linux-musl-aarch64` | `make release-linux-musl-arm` | `aarch64-linux-musl` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=linux-musl-aarch64 -Dtarget=aarch64-linux-musl install-vj-release` | `zig-out/linux-musl-aarch64/` | `zig-out/linux-musl-aarch64/bin/vj` | `src/main.cpp` |",
        "| `release-macos-x86_64` | `make release-macos` | `x86_64-macos.10.15.0` | `zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-x86_64 -Dtarget=x86_64-macos.10.15.0 install-vj-release` | `zig-out/macos-x86_64/` | `zig-out/macos-x86_64/bin/vj` | `src/main.cpp` |",
        "| `release-macos-aarch64` | `make release-macos-arm` | `aarch64-macos.11.0.0` | native host and cross-host runs use `zig build -Doptimize=ReleaseFast -Drelease_subpath=macos-aarch64 -Dtarget=aarch64-macos.11.0.0 install-vj-release` | `zig-out/macos-aarch64/` | `zig-out/macos-aarch64/bin/vj` | `src/main.cpp` |",
    )
    for row in required_full_rows:
        print(f"required_inventory_row={row}")
        if row not in release_doc_text:
            missing.append(f"missing release target inventory row: {row}")

    match = re.search(
        r"const cross_targets = \[_\]CrossTarget\{(?P<body>.*?)\n    \};",
        build_text,
        re.DOTALL,
    )
    if not match:
        missing.append("missing cross_targets array in build.zig")
    else:
        found_targets = re.findall(r'\.name = "([^"]+)", \.triple = "([^"]+)"', match.group("body"))
        print(f"found_cross_targets={len(found_targets)}")
        if tuple(found_targets) != EXPECTED_CROSS_TARGETS:
            missing.append(
                "cross_targets array drifted from expected release inventory: "
                + ", ".join(f"{name}:{triple}" for name, triple in found_targets)
            )
        candidate_targets = tuple(re.findall(
            r'\.name = "([^"]+)", \.triple = "[^"]+", \.arch = [^,]+, \.os = \.[^,]+, \.candidate = (true|false)',
            match.group("body"),
        ))
        expected_candidate_targets = (
            ("linux-x86_64", "true"),
            ("linux-aarch64", "true"),
            ("linux-musl-x86_64", "true"),
            ("linux-musl-aarch64", "true"),
            ("macos-x86_64", "false"),
            ("macos-aarch64", "true"),
        )
        if candidate_targets != expected_candidate_targets:
            missing.append(
                "candidate target set drifted from the declared three-target matrix: "
                + ", ".join(f"{name}={enabled}" for name, enabled in candidate_targets)
            )

    if missing:
        return fail(missing)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
