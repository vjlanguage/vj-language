#!/usr/bin/env python3
"""Check that the native HTTP client has one build-graph owner per image."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
COMPILER_CORE = ROOT / "build/compiler_core.zig"
RUNTIME = ROOT / "build/runtime.zig"
DEPENDENCIES = ROOT / "build/dependencies.zig"
CLIENT_SOURCE = "src/vm/net_backend_libuv_http_client.cpp"


def require(condition: bool, label: str) -> None:
    if not condition:
        raise AssertionError(label)


def section_after(text: str, marker: str, end_marker: str) -> str:
    start = text.index(marker)
    end = text.index(end_marker, start + len(marker))
    return text[start:end]


def main() -> int:
    compiler_core = COMPILER_CORE.read_text(encoding="utf-8")
    runtime = RUNTIME.read_text(encoding="utf-8")
    dependencies = DEPENDENCIES.read_text(encoding="utf-8")

    native_link = section_after(
        compiler_core,
        "pub fn addVjNativeLinkLibSources(",
        "\npub fn ",
    )
    direct_add = (
        'lib.root_module.addCSourceFile(.{ .file = '
        f'b.path("{CLIENT_SOURCE}"), .flags = rt_cpp_flags }});'
    )
    guard = "if (!minimal_startup) {"
    require(native_link.count(direct_add) == 1,
            "native-link helper must directly add the HTTP client exactly once")
    require(guard in native_link, "native-link helper must branch on minimal_startup")
    require(native_link.index(guard) < native_link.index(direct_add),
            "HTTP client direct add must be inside the non-minimal startup branch")
    require(not re.search(
        rf"(?m)^\s*{re.escape(direct_add)}\s*$",
        native_link[:native_link.index(guard)],
    ), "HTTP client must not be unconditionally added before the ownership guard")

    require(compiler_core.count(f'b.path("{CLIENT_SOURCE}")') >= 3,
            "compiler-core libuv submodule ownership references must remain present")

    require(runtime.count("compiler_core.addVjNativeLinkLibSources(") == 2,
            "runtime must configure exactly static and shared native-link images")
    require("caf_build,\n        false,\n    );" in runtime,
            "static native-link image must keep direct HTTP client ownership")
    require("caf_build,\n            true,\n        );" in runtime,
            "shared native-link image must use minimal startup ownership")
    shared = section_after(
        runtime,
        "const vj_native_link_shared_lib = b.addLibrary(.{",
        "    }\n\n    // Separate raylib submodule archive",
    )
    require(shared.count("linkLibrary(net_backend_lib);") == 1,
            "shared native-link image must link the backend archive exactly once")
    require(CLIENT_SOURCE not in runtime,
            "runtime must not directly compile a second HTTP client object")

    require(dependencies.count(f'"{CLIENT_SOURCE}"') == 1,
            "network backend archive must own the HTTP client source exactly once")

    print("PASS: native HTTP client build ownership is single-owner and negative-gated")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (AssertionError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
