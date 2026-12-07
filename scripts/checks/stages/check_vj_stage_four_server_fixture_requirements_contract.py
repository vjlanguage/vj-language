#!/usr/bin/env python3
"""Check LT-028.1 Stage Four server product fixture requirements."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-server-fixture-requirements-2026-07-30.md"
FOUNDATION = ROOT / "tests/misc/testServerProductFixture.vj"
SOCKET = ROOT / "engine/vj/cpp/std/socket.vj"
DB = ROOT / "engine/vj/cpp/std/db.vj"
TASK = ROOT / "engine/vj/cpp/std/task.vj"
DEFERRED = ROOT / "docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (CONTRACT, "028.1"),
        (FOUNDATION, "foundation server fixture"),
        (SOCKET, "std.socket"),
        (DB, "std.db"),
        (TASK, "std.task"),
        (DEFERRED, "Stage Two deferred matrix"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-028.1",
            "028.2",
            "028.3",
            "028.4",
            "028.5",
            "Configuration",
            "Logging",
            "Networking",
            "Database",
            "Task",
            "Shutdown",
            "std.socket",
            "listenTcp",
            "std.db",
            "std.task",
            "VJ_SERVER_CONFIG_PORT",
            "std.log",
            "std.config",
            "testStageFourServerProduct.vj",
            "testServerProductFixture.vj",
            "Non-goals",
            "hard-real-time",
            "HTTP",
        ):
            if phrase not in text:
                errors.append(f"028.1 contract missing: {phrase}")

    if SOCKET.is_file():
        sock = SOCKET.read_text(encoding="utf-8")
        for phrase in ("listenTcp", "acceptTcp", "readTcp", "writeTcp", "close"):
            if f"func {phrase}" not in sock and f"export func {phrase}" not in sock:
                errors.append(f"std.socket missing {phrase}")

    if DEFERRED.is_file():
        deferred = DEFERRED.read_text(encoding="utf-8")
        if "Public `std.log` implementation" not in deferred:
            errors.append("deferred matrix must still mark std.log deferred")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Four 028.1: server fixture requirements locked")
    print("VJ Stage Four 028.1: config/log/net/db/task/shutdown mapped to shipped std")
    print("VJ Stage Four 028.1: std.log/std.config/HTTP identity deferred")
    return 0


if __name__ == "__main__":
    sys.exit(main())
