#!/usr/bin/env python3
"""Check the bounded LT-013.1 network foundation types contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-network-types-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-013.1",
        "SocketAddress",
        "TcpListener",
        "TcpConnection",
        "UdpSocket",
        "SocketFamily",
        "ipv4",
        "ipv6",
        "opaque handle",
        "raw OS socket descriptor",
        "HTTP",
        "invalidHandle",
        "listen(address)",
        "accept(listener)",
        "connect(address)",
        "VJLANG-LT-013.2",
        "VJLANG-LT-013.6",
        "std.task",
        "finalizer may close",
        "new -> binding -> listening -> closed",
        "new -> connecting -> connected -> closing -> closed",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: network types contract is missing: {phrase}")
        return 1

    if text.count("| `") < 8:
        print("ERROR: network types tables are incomplete")
        return 1

    print("VJ network types: SocketAddress/TcpListener/TcpConnection/UdpSocket recorded")
    print("VJ network types: opaque handles reject raw fd and HTTP-as-identity alternatives")
    print("VJ network types: timeout, task, fixtures, and HTTP boundary remain deferred owners")
    return 0


if __name__ == "__main__":
    sys.exit(main())
