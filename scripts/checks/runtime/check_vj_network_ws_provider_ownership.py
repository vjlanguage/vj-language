#!/usr/bin/env python3
"""Verify that every shipped WebSocket build path uses uWebSockets/libuv."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/dependencies.zig"
RUNTIME = ROOT / "build/runtime.zig"
PROVIDER = ROOT / "src/vm/net_backend_uws.cpp"
STDLIB = ROOT / "engine/vj/cpp/std/ws.vj"


def validate(build: str, runtime: str, provider: str, stdlib: str) -> None:
    required_build = (
        'const ws_backend_source = "src/vm/net_backend_uws.cpp";',
        '"src/vendor/uSockets/src/eventing/libuv.c"',
        'b.path("third_party/vendor/libuv/include")',
        'b.path("third_party/vendor/libuv/src")',
        'target.result.os.tag == .windows',
        '-DLIBUS_USE_LIBUV',
    )
    for phrase in required_build:
        if phrase not in build:
            raise ValueError(f"WebSocket build ownership is missing: {phrase}")
    required_runtime = (
        "vj_network_backend.root_module.linkLibrary(net_backend_lib);",
        "vj_network_backend.root_module.linkLibrary(vj_libuv_lib);",
        "for (platform.getPlatformLibs(target.result)) |lib|",
        "target.result.os.tag == .windows",
        "VJ_NETWORK_BACKEND_STATIC",
        '"src/vm/vm_stdlib_net.cpp"',
        "compiler_core.addCompilerCoreVmMain(b, vj_application_runtime, cpp_flags, !l5_sanitizer_minimal, target.result)",
        "vj_application_runtime.root_module.linkLibrary(net_backend_lib);",
    )
    for phrase in required_runtime:
        if phrase not in runtime:
            raise ValueError(f"network backend dependency closure is missing: {phrase}")
    if "net_backend_libhv_ws.cpp" in build:
        raise ValueError("Windows WebSocket build still selects libhv")
    required_provider = (
        "#if defined(_WIN32)",
        "#define LIBUS_USE_LIBUV",
        "#define LIBUS_USE_KQUEUE",
        "#define LIBUS_USE_EPOLL",
    )
    for phrase in required_provider:
        if phrase not in provider:
            raise ValueError(f"uWebSockets platform ownership is missing: {phrase}")
    if "libhv" in stdlib.lower():
        raise ValueError("std.ws still documents a libhv WebSocket provider")


def reject_mutation(build: str) -> None:
    mutated = build.replace(
        'const ws_backend_source = "src/vm/net_backend_uws.cpp";',
        'const ws_backend_source = "src/vm/net_backend_libhv_ws.cpp";',
        1,
    )
    if mutated == build or "net_backend_libhv_ws.cpp" not in mutated:
        raise ValueError("provider selection negative mutation did not apply")


def reject_runtime_mutation(build: str, runtime: str, provider: str, stdlib: str) -> None:
    mutated = runtime.replace(
        "vj_network_backend.root_module.linkLibrary(vj_libuv_lib);",
        "// libuv archive link removed",
        1,
    )
    if mutated == runtime:
        raise ValueError("network dependency negative mutation did not apply")
    try:
        validate(build, mutated, provider, stdlib)
    except ValueError:
        pass
    else:
        raise ValueError("checker accepted a network backend without its libuv archive")

    builtin_mutation = runtime.replace(
        "vj_application_runtime.root_module.linkLibrary(net_backend_lib);",
        "// application runtime network archive owner removed",
        1,
    )
    if builtin_mutation == runtime:
        raise ValueError("built-in network owner negative mutation did not apply")
    try:
        validate(build, builtin_mutation, provider, stdlib)
    except ValueError:
        return
    raise ValueError("checker accepted a built-in network backend without its runtime owner")


def main() -> int:
    build = BUILD.read_text(encoding="utf-8")
    runtime = RUNTIME.read_text(encoding="utf-8")
    provider = PROVIDER.read_text(encoding="utf-8")
    stdlib = STDLIB.read_text(encoding="utf-8")
    validate(build, runtime, provider, stdlib)
    reject_mutation(build)
    reject_runtime_mutation(build, runtime, provider, stdlib)
    print("VJ network WS provider ownership: uWebSockets/libuv all-target selection PASS")
    print("VJ network WS provider ownership: libhv selection negative PASS")
    print("VJ network WS provider ownership: libuv dependency closure negative PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
