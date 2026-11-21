#!/usr/bin/env python3
"""Check that developer tool installs stay outside target release bundles."""

from pathlib import Path


def main() -> int:
    root = Path(__file__).resolve().parents[3]
    checks = {
        "build.zig": (
            "tools.addAuxiliarySteps(",
        ),
        "build/tools.zig": (
            '{ vjfmt, vjpm, vjls, vjdoc }',
            "auxiliary.dependOn(&tool.install.step)",
            "if (base.install_aux_tools and base.release_subpath == null)",
            "b.getInstallStep().dependOn(auxiliary)",
        ),
        "build/release.zig": (
            'release_cmd.addArg(b.fmt("-Drelease_subpath={s}",',
            'release_cmd.addArg("install-vj-release")',
        ),
    }
    missing = []
    for path, anchors in checks.items():
        source = (root / path).read_text(encoding="utf-8")
        missing.extend(f"{path}: missing {anchor}" for anchor in anchors if anchor not in source)
    if missing:
        print("\n".join(missing))
        return 1
    print("Developer tools are opt-in and excluded from target release builds.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
