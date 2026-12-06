#!/usr/bin/env python3
"""Apply the pinned uWebSockets patches before invoking a build command."""
import hashlib
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
HEADER = ROOT / "src/vendor/uWebSockets/src/HttpResponse.h"
OUTPUT_QUERY_BEFORE = 'a9bc6400c5b5f99489c39c3ca2e9ce7e153ba60fa35fabc90cb7813a5f31ffbb'
OUTPUT_QUERY_AFTER = '185d0cdcea72d570ae9463fd18587d0ac9710a7c34aca83eec5c17b74c9b0ce4'
REQUEST_TRAILERS_AFTER = '678798bd509a52081a1e273a7190c3617c4a706c4c44f8ab5ea0952339632d37'
INFORMATION_RESPONSE_AFTER = 'b4227f2bf2ffc182071951f7e0bceeb91832a11178f05513eebf955e4733dd82'
RESPONSE_TRAILERS_AFTER = '9cbbc5154658811432ccee3b59400df7173918e46294677f4fb02c06aad6c1a4'

def apply_patch(patch_name, before, after, digest):
    if digest == after:
        return digest
    if digest != before:
        raise RuntimeError(f"uWebSockets {patch_name} input differs from its pinned patch contract")
    applied = subprocess.run(["git", "apply", str(pathlib.Path(__file__).with_name(patch_name))],
                             cwd=ROOT, capture_output=True, text=True)
    digest = hashlib.sha256(HEADER.read_bytes()).hexdigest()
    if applied.returncode and digest != after:
        raise RuntimeError(f"uWebSockets {patch_name} patch failed: {applied.stderr}")
    if digest != after:
        raise RuntimeError(f"uWebSockets {patch_name} patch produced an unexpected header")
    return digest

def main():
    digest = hashlib.sha256(HEADER.read_bytes()).hexdigest()
    if digest not in (REQUEST_TRAILERS_AFTER, INFORMATION_RESPONSE_AFTER, RESPONSE_TRAILERS_AFTER):
        digest = apply_patch("uwebsockets-output-query.patch", OUTPUT_QUERY_BEFORE, OUTPUT_QUERY_AFTER, digest)
    if digest not in (INFORMATION_RESPONSE_AFTER, RESPONSE_TRAILERS_AFTER):
        if digest == OUTPUT_QUERY_AFTER:
            digest = apply_patch("uwebsockets-request-trailers.patch", OUTPUT_QUERY_AFTER, REQUEST_TRAILERS_AFTER, digest)
        digest = apply_patch("uwebsockets-information-response.patch", REQUEST_TRAILERS_AFTER,
                             INFORMATION_RESPONSE_AFTER, digest)
    if digest != RESPONSE_TRAILERS_AFTER:
        digest = apply_patch("uwebsockets-response-trailers.patch", INFORMATION_RESPONSE_AFTER,
                             RESPONSE_TRAILERS_AFTER, digest)
    if len(sys.argv) > 1:
        if sys.argv[1] != "--" or len(sys.argv) == 2:
            raise RuntimeError("expected -- followed by the build command")
        return subprocess.run(sys.argv[2:], cwd=ROOT).returncode
    return 0

if __name__ == "__main__":
    sys.exit(main())
