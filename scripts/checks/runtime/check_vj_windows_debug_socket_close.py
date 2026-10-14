#!/usr/bin/env python3
"""Verify the Windows debug server closes Winsock sockets through closesocket."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/debug/debug_server.cpp"


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    required = (
        "#ifdef _WIN32",
        "#include <winsock2.h>",
        "#define VJ_CLOSESOCKET closesocket",
        "VJ_CLOSESOCKET(",
    )
    def validate(candidate: str) -> bool:
        return all(phrase in candidate for phrase in required)

    if not validate(source):
        raise SystemExit("FAIL: Windows debug socket close contract is incomplete")

    mutated = source.replace("#define VJ_CLOSESOCKET closesocket", "#define VJ_CLOSESOCKET close", 1)
    if mutated == source:
        raise SystemExit("FAIL: debug socket close negative mutation did not apply")
    if not validate(mutated):
        print("VJ Windows debug socket close: wrong-close-function negative PASS")
    else:
        raise SystemExit("FAIL: wrong Windows socket close mutation was accepted")

    print("VJ Windows debug socket close: Winsock positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
