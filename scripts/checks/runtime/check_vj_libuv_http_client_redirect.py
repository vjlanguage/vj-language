#!/usr/bin/env python3
"""Check the B05 libuv HTTP client bounded redirect policy."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_client.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_client_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")

    for forbidden, label in (
        ("requests::", "vendor request path"),
        ("curl", "external process fallback"),
        ("uv_run(", "nested event loop"),
    ):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("VjNetLibuvHttpClientRedirectDecision", "redirect decision contract"),
        ("VJ_NET_LIBUV_HTTP_CLIENT_DEFAULT_REDIRECT_LIMIT", "bounded redirect limit"),
        ("RedirectMissingLocation", "missing Location error"),
        ("RedirectInvalidLocation", "invalid Location error"),
        ("RedirectCrossScheme", "cross-scheme error"),
        ("RedirectLimitExceeded", "redirect limit error"),
        ("net_libuv_http_client_redirect_impl", "owner redirect policy seam"),
    ):
        require(header, snippet, label)
    for snippet, label in (
        ("VjNetLibuvHttpClientRedirectDecision", "redirect decision implementation"),
        ("RedirectMissingLocation", "missing Location implementation"),
        ("RedirectInvalidLocation", "invalid Location implementation"),
        ("RedirectCrossScheme", "cross-scheme implementation"),
        ("RedirectLimitExceeded", "redirect limit implementation"),
        ("net_libuv_http_client_redirect_impl", "owner redirect policy implementation"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("is_redirect_status", "explicit redirect status set"),
        ("build_redirect_url", "relative Location resolution"),
        ("serialize_request", "successor request serialization"),
        ("next.method = \"GET\"", "303 method policy"),
        ("next.scheme != request.scheme", "cross-scheme rejection"),
        ("request.redirect_count >= request.redirect_limit", "loop limit enforcement"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("302 follows root-relative Location preserving body", "302 positive policy"),
        ("303 resolves relative Location and rewrites to GET", "303 positive policy"),
        ("non-redirect response is returned normally", "ordinary response policy"),
        ("missing Location fails closed", "missing Location negative"),
        ("malformed Location fails closed", "malformed Location negative"),
        ("cross-scheme Location fails closed", "cross-scheme negative"),
        ("redirect limit fails closed", "loop limit negative"),
        ("real peer redirect builds bounded successor", "real peer evidence"),
        ("VM owner applies policy", "VM evidence"),
        ("native owner applies policy", "native evidence"),
    ):
        require(test, snippet, label)

    require(build, "test-libuv-http-client-redirect", "focused redirect build target")
    print("PASS: libuv HTTP client redirect policy is bounded and evidence-covered")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
