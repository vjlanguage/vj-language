#!/usr/bin/env python3
"""Verify vj-server carries the target native-link dependency closure."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
RUNTIME = ROOT / "build/runtime.zig"


def main() -> int:
    source = RUNTIME.read_text(encoding="utf-8")
    required = (
        "vj_server.root_module.linkLibrary(vj_native_link_lib);",
        "vj_server.root_module.linkLibrary(vj_libuv_lib);",
        "linkStaticVjCoreExternalDependencies(b, vj_server, target.result, caf_build,",
    )
    if not all(item in source for item in required):
        raise SystemExit("FAIL: vj-server native-link closure is incomplete")
    mutated = source.replace("vj_server.root_module.linkLibrary(vj_libuv_lib);", "", 1)
    if all(item in mutated for item in required):
        raise SystemExit("FAIL: missing libuv closure mutation was accepted")
    print("VJ server native-link closure: missing-libuv negative PASS")
    print("VJ server native-link closure: libuv/crypto positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
