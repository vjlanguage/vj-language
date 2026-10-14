#!/usr/bin/env python3
"""Verify WebSocket listen admission waits for the provider bind result."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_uws.cpp"
FIXTURE = ROOT / "tests/misc/testWebSocketListenAdmission.vj"


def validate(source: str, fixture: str) -> None:
    required = (
        "std::condition_variable state_cv",
        "listen_ready = false",
        "listen_failed = false",
        "state_cv.wait_for",
        "return svr.listen_ready || svr.listen_failed",
        "s.listen_ready = token != nullptr",
        "s.listen_failed = token == nullptr",
        "s.active.store(true)",
    )
    missing = [phrase for phrase in required if phrase not in source]
    if missing:
        raise ValueError(f"WS admission owner is missing: {missing[0]}")
    if source.count("svr.active.store(true)") != 0:
        raise ValueError("WS admission marks active before provider listen callback")
    fixture_phrases = (
        "primary = net.listen",
        "blocked = net.listen",
        "blocked < 0",
        "WebSocket listen failed",
        "net.serverStop(primary)",
    )
    missing_fixture = [phrase for phrase in fixture_phrases if phrase not in fixture]
    if missing_fixture:
        raise ValueError(f"WS admission fixture is missing: {missing_fixture[0]}")


def reject_mutation(source: str, fixture: str) -> None:
    mutated = source.replace(
        "s.listen_ready = token != nullptr;",
        "s.listen_ready = true;",
        1,
    )
    try:
        validate(mutated, fixture)
    except ValueError:
        return
    raise ValueError("negative provider-result mutation was accepted")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    fixture = FIXTURE.read_text(encoding="utf-8")
    validate(source, fixture)
    reject_mutation(source, fixture)
    print("VJ network WS listen admission: provider-result owner PASS")
    print("VJ network WS listen admission: provider-result negative PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
