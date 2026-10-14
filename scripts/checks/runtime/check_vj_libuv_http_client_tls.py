#!/usr/bin/env python3
"""Check the bounded libuv HTTP client TLS handshake contract for B05."""

from pathlib import Path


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

    forbidden = (
        "MBEDTLS_SSL_VERIFY_NONE",
        "requests::",
        "curl",
        "uv_loop_t",
        "uv_run(",
    )
    for snippet in forbidden:
        if snippet in source:
            raise AssertionError(f"forbidden TLS implementation path: {snippet}")

    for snippet, label in (
        ("TlsHandshaking", "TLS handshake state"),
        ("TlsTrustUnavailable", "missing trust error"),
        ("TlsCertificateFailed", "certificate verification error"),
        ("TlsHandshakeFailed", "handshake failure error"),
        ("TlsHandshakeEof", "handshake EOF error"),
        ("TlsApplicationWriteFailed", "encrypted write error"),
        ("TlsApplicationReadFailed", "encrypted read error"),
    ):
        require(header, snippet, label)

    for snippet, label in (
        ("mbedtls_x509_crt_parse_file", "explicit trust loading"),
        ("MBEDTLS_SSL_VERIFY_REQUIRED", "mandatory peer verification"),
        ("mbedtls_ssl_set_hostname", "hostname verification input"),
        ("mbedtls_ssl_handshake", "TLS handshake"),
        ("mbedtls_ssl_get_verify_result", "certificate verification result mapping"),
        ("tls_send", "libuv-backed TLS send callback"),
        ("tls_recv", "libuv-backed TLS receive callback"),
        ("net_libuv_transport_start_read_impl", "central transport read ownership"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("valid certificate completes handshake", "valid peer assertion"),
        ("encrypted application write is admitted", "encrypted write assertion"),
        ("decrypted response head reaches B03 parser", "decrypted head assertion"),
        ("decrypted response body reaches B03 decoder", "decrypted body assertion"),
        ("TLS handshake cancellation is terminal", "handshake cancellation assertion"),
        ("TLS encrypted IO cancellation is terminal", "encrypted IO cancellation assertion"),
        ("peer EOF maps to response EOF", "peer EOF assertion"),
        ("peer encrypted failure maps to read failure", "encrypted failure assertion"),
        ("peer write failure maps to write failure", "encrypted write failure assertion"),
        ("untrusted certificate fails closed", "untrusted peer assertion"),
        ("missing trust source fails before handshake", "missing trust assertion"),
        ("VM cleanup drains client realm", "VM cleanup assertion"),
        ("native cleanup drains client realm", "native cleanup assertion"),
    ):
        require(test, snippet, label)

    require(build, "test-libuv-http-client-tls", "focused TLS build target")
    print("PASS: libuv HTTP client TLS handshake contract is bounded and test-covered")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
