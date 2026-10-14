#!/usr/bin/env python3
"""Verify the Windows network interop sees the project-owned error setter."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/net_backend_libuv_http_facade_impl.hpp"
INTEROP = ROOT / "src/vm/net_backend_libuv_interop.cpp"

DECLARATION = "void set_last_error_impl(const char* message);"
CALL = "vj::net::libuv_http::set_last_error_impl"


def validate(header: str, interop: str) -> None:
    if DECLARATION not in header:
        raise ValueError("libuv HTTP facade error setter declaration is missing")
    if CALL not in interop:
        raise ValueError("network ABI interop does not use the project-owned error setter")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    interop = INTEROP.read_text(encoding="utf-8")
    validate(header, interop)

    try:
        validate(header.replace(DECLARATION, "", 1), interop)
    except ValueError:
        print("VJ Windows network facade declaration: missing-declaration negative PASS")
    else:
        raise ValueError("missing-declaration negative was accepted")

    print("VJ Windows network facade declaration: project-owned setter PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
