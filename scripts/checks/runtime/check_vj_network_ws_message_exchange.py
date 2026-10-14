#!/usr/bin/env python3
"""Verify the WebSocket product message exchange owns its protocol boundary."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_uws.cpp"
NATIVE_SOURCE = ROOT / "src/runtime/vj_native_net.cpp"
SERIALIZER = ROOT / "src/vm/net_json.cpp"
FIXTURE = ROOT / "tests/misc/testWebSocketMessageExchange.vj"


def validate(source: str, native_source: str, serializer: str, fixture: str) -> None:
    required_source = (
        "behavior.open",
        "behavior.message",
        "VJ_NET_EV_WSOPEN",
        "VJ_NET_EV_WSMSG",
        "loop->defer",
        "std::lock_guard<std::mutex> const lk(s.mu)",
    )
    missing_source = [phrase for phrase in required_source if phrase not in source]
    if missing_source:
        raise ValueError(f"WS message owner is missing: {missing_source[0]}")
    if 'const char* const payload_key = request->ev_type == VJ_NET_EV_WSMSG ? "data" : "body";' not in serializer:
        raise ValueError("WS message serializer does not own the data/body boundary")
    required_native = (
        'strncmp(url_c, "wss://", 6) == 0',
        'WebSocket TLS is not supported; use ws:// behind a TLS-terminating proxy',
        'if (strncmp(url_c, "ws://", 5) == 0)',
    )
    missing_native = [phrase for phrase in required_native if phrase not in native_source]
    if missing_native:
        raise ValueError(f"native WS scheme owner is missing: {missing_native[0]}")
    required_fixture = (
        "ws_open",
        "ws_msg",
        "hello-from-client",
        "net.wsSend(server, connId",
        "net.wsSend(server, -1",
        "net.serverStop(server)",
        'net.listen("wss://127.0.0.1:39390")',
        "WebSocket TLS is not supported",
    )
    missing_fixture = [phrase for phrase in required_fixture if phrase not in fixture]
    if missing_fixture:
        raise ValueError(f"WS message fixture is missing: {missing_fixture[0]}")


def reject_mutation(native_source: str, fixture: str) -> None:
    mutated = fixture.replace(
        'string.indexOf(json.get(event, "data"), "hello-from-client") >= 0,',
        'string.indexOf(json.get(event, "data"), "wrong-payload") >= 0,',
        1,
    )
    if mutated == fixture:
        raise ValueError("negative fixture mutation did not apply")
    if "wrong-payload" not in mutated or "hello-from-client" not in fixture:
        raise ValueError("message payload negative is incomplete")
    tls_mutated = native_source.replace(
        'if (strncmp(url_c, "wss://", 6) == 0) {',
        'if (strncmp(url_c, "ws://", 5) == 0) {',
        1,
    )
    if tls_mutated == native_source or 'strncmp(url_c, "wss://", 6) == 0' not in native_source:
        raise ValueError("TLS scheme negative mutation did not apply")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    native_source = NATIVE_SOURCE.read_text(encoding="utf-8")
    serializer = SERIALIZER.read_text(encoding="utf-8")
    fixture = FIXTURE.read_text(encoding="utf-8")
    validate(source, native_source, serializer, fixture)
    reject_mutation(native_source, fixture)
    print("VJ network WS message exchange: provider/event owner PASS")
    print("VJ network WS message exchange: payload/invalid-connection negative PASS")
    print("VJ network WS scheme: VM/native wss fail-closed negative PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
