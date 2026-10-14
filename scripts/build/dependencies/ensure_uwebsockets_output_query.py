#!/usr/bin/env python3
"""Apply the pinned uWebSockets output query before invoking a build command."""
import hashlib
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
HEADER = ROOT / "src/vendor/uWebSockets/src/HttpResponse.h"
BEFORE = 'a9bc6400c5b5f99489c39c3ca2e9ce7e153ba60fa35fabc90cb7813a5f31ffbb'
AFTER = '6dcda1762568ab770b2d7cacb069311f57141535645f06e7a1c0a437199aba4c'

def main():
    digest = hashlib.sha256(HEADER.read_bytes()).hexdigest()
    if digest == BEFORE:
        applied = subprocess.run(["git", "apply", str(pathlib.Path(__file__).with_name(
            "uwebsockets-output-query.patch"))], cwd=ROOT, capture_output=True, text=True)
        # Another configure may have applied the same pinned patch. Only the
        # exact final hash permits accepting that concurrent outcome.
        if applied.returncode and hashlib.sha256(HEADER.read_bytes()).hexdigest() != AFTER:
            raise RuntimeError("uWebSockets output query patch failed: " + applied.stderr)
        if hashlib.sha256(HEADER.read_bytes()).hexdigest() != AFTER:
            raise RuntimeError("uWebSockets output query patch produced an unexpected header")
    elif digest != AFTER:
        raise RuntimeError("uWebSockets HttpResponse header differs from the pinned patch contract")
    if len(sys.argv) > 1:
        if sys.argv[1] != "--" or len(sys.argv) == 2:
            raise RuntimeError("expected -- followed by the build command")
        return subprocess.run(sys.argv[2:], cwd=ROOT).returncode
    return 0

if __name__ == "__main__":
    sys.exit(main())
