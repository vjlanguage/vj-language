#!/usr/bin/env python3
"""Check the LT-013.6 HTTP-as-library-layer boundary contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-network-http-library-boundary-2026-07-30.md"
SOCKET = ROOT / "engine/vj/cpp/std/socket.vj"
HTTP = ROOT / "engine/vj/cpp/std/http.vj"
NET = ROOT / "engine/vj/cpp/std/net.vj"
FIXTURE = ROOT / "tests/misc/testSocketHttpBoundary.vj"
GATE = ROOT / "scripts/checks/language/check_vj_socket_http_boundary_vm_native.sh"


def require(text: str, phrases: tuple[str, ...], label: str) -> list[str]:
    return [f"{label}: missing {phrase!r}" for phrase in phrases if phrase not in text]


def main() -> int:
    errors: list[str] = []

    contract = CONTRACT.read_text(encoding="utf-8")
    errors.extend(
        require(
            contract,
            (
                "VJLANG-LT-013.6",
                "std.socket",
                "std.http",
                "std.net",
                "Express",
                "library layer",
                "language identity",
                "server ids",
                "Silent cast",
                "Non-interchangeability",
                "Transport foundation",
                "Protocol library",
                "Application framework",
                "testSocketHttpBoundary.vj",
            ),
            "contract",
        )
    )

    socket_text = SOCKET.read_text(encoding="utf-8")
    errors.extend(
        require(
            socket_text,
            (
                "Transport socket foundation",
                "HTTP remains a separate",
                "library layer",
            ),
            "std.socket",
        )
    )

    http_text = HTTP.read_text(encoding="utf-8")
    errors.extend(
        require(
            http_text,
            (
                "import net from \"std.net\"",
                "Unified HTTP client and server interface",
                "export func listen",
                "export func poll",
                "export func stop",
            ),
            "std.http",
        )
    )
    if "import socket from" in http_text:
        errors.append("std.http: must remain a protocol facade, not import std.socket as identity")

    net_text = NET.read_text(encoding="utf-8")
    errors.extend(
        require(
            net_text,
            (
                "HTTP client/server",
                "WebSocket",
                "export func listen",
                "server ID",
            ),
            "std.net",
        )
    )

    fixture = FIXTURE.read_text(encoding="utf-8")
    errors.extend(
        require(
            fixture,
            (
                "import http from \"std.http\"",
                "import socket from \"std.socket\"",
                "http.listen",
                "socket.isListener(serverId)",
                "socket.close(serverId)",
                "http.stop(serverId)",
            ),
            "fixture",
        )
    )

    if not GATE.is_file():
        errors.append(f"missing gate script: {GATE}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ network HTTP boundary: transport vs protocol layers recorded")
    print("VJ network HTTP boundary: HTTP server ids remain non-interchangeable with std.socket")
    print("VJ network HTTP boundary: fixture and VM/native gate present")
    return 0


if __name__ == "__main__":
    sys.exit(main())
