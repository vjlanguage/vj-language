#!/usr/bin/env python3
"""Verify the maintained component HTTP transport body and abort boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "engine/cpp/src/http_transport.cpp"
HEADER = ROOT / "engine/cpp/include/vj/http_transport.hpp"
TEST = ROOT / "engine/cpp/tests/http_transport_test.cpp"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")

    for forbidden, label in (
        ("src/vm/net_http_protocol.cpp", "retired VM HTTP owner"),
        ("libhv", "retired HTTP fallback"),
        ("strlen(", "unbounded body scan"),
    ):
        if forbidden in source or forbidden in header or forbidden in test:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("std::size_t body_limit", "explicit listen body limit"),
        ("response->onData", "streaming request callback"),
        ("413 Payload Too Large", "oversized request rejection"),
        ("connection->request.body.append(bytes)", "bounded body ownership"),
        ("response->onAborted", "client abort callback"),
    ):
        require(source, snippet, label)
    require(test, "void test_bind_failure_and_body_limit()", "body-limit fixture")
    require(test, "void test_client_abort_invalidates_response()", "abort fixture")

    print("PASS: component HTTP transport body limits and client aborts are bounded and owned")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
