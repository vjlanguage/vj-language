#!/usr/bin/env python3
"""Load the shipped network plugin against the staged shared VJ core."""

from __future__ import annotations

import ctypes
from pathlib import Path
import sys


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <release-stage-root>", file=sys.stderr)
        return 2
    root = Path(sys.argv[1]).resolve()
    if sys.platform == "darwin":
        core = root / "lib/libvj_core.dylib"
        plugin = root / "lib/vj/libvj_network_backend.dylib"
    else:
        core = root / "lib/libvj_core.so"
        plugin = root / "lib/vj/libvj_network_backend.so"
    if not core.is_file() or not plugin.is_file():
        print(f"missing staged plugin inputs: {core} {plugin}", file=sys.stderr)
        return 1
    mode = getattr(ctypes, "RTLD_NOW", 2) | getattr(ctypes, "RTLD_GLOBAL", 0x100)
    ctypes.CDLL(str(core), mode=mode)
    loaded = ctypes.CDLL(str(plugin), mode=getattr(ctypes, "RTLD_NOW", 2))
    get_api = loaded.vj_network_backend_get_api
    get_api.argtypes = [ctypes.c_uint32]
    get_api.restype = ctypes.c_void_p
    if not get_api(4):
        print("network plugin returned a null ABI API pointer", file=sys.stderr)
        return 1
    print(f"release stage plugin load passed: {plugin}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except OSError as error:
        print(f"release stage plugin load failed: {error}", file=sys.stderr)
        raise SystemExit(1)
