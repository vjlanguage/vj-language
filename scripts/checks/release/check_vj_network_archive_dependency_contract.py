#!/usr/bin/env python3
"""Verify that the maintained network archive build is libuv-owned."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
DEPENDENCIES = ROOT / "build/dependencies.zig"

FORBIDDEN = (
    "src/vendor/libhv/",
    "-DHV_STATICLIB",
    "-DHV_WITHOUT_SSL",
    "-DWITHOUT_HTTP_CONTENT",
    "src/vm/net_backend_libhv_client.cpp",
)
REQUIRED = (
    "third_party/vendor/libuv/include",
    "third_party/vendor/libuv/src",
    "src/vm/net_backend_libuv_http_client.cpp",
    "src/vm/net_backend_libuv_http_facade.cpp",
    "src/vm/net_backend_uws.cpp",
)


def validate(text: str) -> None:
    for phrase in FORBIDDEN:
        if phrase in text:
            raise ValueError(f"network archive retains legacy libhv build input: {phrase}")
    for phrase in REQUIRED:
        if phrase not in text:
            raise ValueError(f"network archive is missing libuv build input: {phrase}")


def main() -> int:
    text = DEPENDENCIES.read_text(encoding="utf-8")
    validate(text)
    mutated = text.replace(
        '"src/vm/net_backend_libuv_http_client.cpp",',
        '"src/vendor/libhv/http/client/HttpClient.cpp",\n            "src/vm/net_backend_libuv_http_client.cpp",',
        1,
    )
    if mutated == text:
        raise ValueError("negative legacy vendor-source mutation did not apply")
    try:
        validate(mutated)
    except ValueError:
        pass
    else:
        raise ValueError("negative legacy vendor-source mutation was accepted")
    print("VJ network archive dependency contract: libuv ownership PASS")
    print("VJ network archive dependency contract: legacy vendor-source negative PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
