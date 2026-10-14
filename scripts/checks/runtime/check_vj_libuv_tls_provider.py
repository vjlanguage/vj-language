#!/usr/bin/env python3
"""Verify the project-owned mbedTLS provider build substrate for B05."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
CONFIG = ROOT / "src/stdlib/vj_mbedtls_config.hpp"
BUILD = ROOT / "build/compiler_core.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    config = CONFIG.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    for forbidden, label in (("MBEDTLS_SSL_VERIFY_NONE", "verification bypass"),
                             ("requests::", "libhv HTTP client"),
                             ("curl", "process fallback")):
        if forbidden in config or forbidden in build:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for snippet, label in (
        ("MBEDTLS_SSL_TLS_C", "TLS core"),
        ("MBEDTLS_SSL_CLI_C", "TLS client"),
        ("MBEDTLS_SSL_PROTO_TLS1_2", "TLS protocol bound"),
        ("MBEDTLS_X509_CRT_PARSE_C", "X509 certificate parsing"),
        ("MBEDTLS_FS_IO", "explicit certificate-file loading"),
        ("MBEDTLS_ECDH_C", "ECDH provider"),
        ("MBEDTLS_CTR_DRBG_C", "deterministic RNG provider"),
        ("MBEDTLS_ENTROPY_C", "entropy provider"),
        ("MBEDTLS_GCM_C", "GCM provider"),
        ("src/vendor/mbedtls/library/ssl_tls.c", "TLS implementation source"),
        ("src/vendor/mbedtls/library/ssl_tls12_client.c", "TLS client source"),
        ("src/vendor/mbedtls/library/x509_crt.c", "X509 implementation source"),
        ("src/vendor/mbedtls/library/ecdh.c", "ECDH implementation source"),
    ):
        require(config if snippet.startswith("MBEDTLS_") else build, snippet, label)
    print("PASS: project-owned mbedTLS TLS provider substrate is bounded and linked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
