#!/usr/bin/env python3
"""Keep the JWT threat matrix tied to executable tests and source invariants."""

from __future__ import annotations

import re
from pathlib import Path


def require(text: str, needle: str, label: str) -> None:
    if needle not in text:
        raise SystemExit(f"[FAIL] {label}: missing {needle!r}")


def main() -> int:
    root = Path(__file__).resolve().parents[4]
    worker = (root / "vjblog/client/src/authWorker.ts").read_text()
    api = (root / "vjblog/client/src/api.ts").read_text()
    jwt_test = (root / "vjblog/tests/integration/test_jwt_api_http.sh").read_text()
    api_source = (root / "vjblog/src/api/authLoginRoutes.vj").read_text()

    for source_name, source in (("Worker", worker), ("API client", api)):
        if re.search(r"\b(?:localStorage|sessionStorage|document\.cookie)\b", source):
            raise SystemExit(f"[FAIL] {source_name} contains persistent or ambient token storage")
    print("[PASS] browser token storage invariant")

    worker_request = worker.split("type WorkerRequest =", 1)[1].split("};", 1)[0]
    if re.search(r"\b(?:accessToken|refreshToken)\??\s*:", worker_request):
        raise SystemExit("[FAIL] Worker message contract exposes a token field")
    require(worker, 'credentials: "omit"', "Worker transport")
    require(worker, 'self.addEventListener("message"', "Worker message boundary")
    require(worker, "const apiBaseUrl = import.meta.env.VITE_API_BASE_URL", "Worker origin pin")
    print("[PASS] Worker message boundary and fixed API transport")

    require(jwt_test, "for mutation in unknown-kid none-algorithm tampered-claims tampered-signature", "JWT forgery matrix")
    print("[PASS] JWT forgery matrix")

    for needle, label in (
        ("Authorization header injection is rejected by the real listener", "authorization header injection"),
        ("attacker origin is rejected by the real listener", "CORS bypass"),
        ("refresh replay is rejected by the real listener", "refresh replay"),
        ("session without Bearer is rejected by the real listener", "missing authorization"),
        ("cookie-only mutation is rejected by the real listener", "ambient cookie rejection"),
        ("CORS origin is not exact", "CORS origin pinning"),
        ("Authorization CORS policy", "Authorization CORS policy"),
        ("production non-localhost HTTP is rejected by the real listener", "HTTPS boundary"),
    ):
        if needle not in jwt_test and needle not in api_source:
            raise SystemExit(f"[FAIL] {label}: focused regression assertion is missing")
        print(f"[PASS] {label}")

    require(api_source, "AUTH_FAILURE", "authentication failure telemetry")
    require(api_source, "missing_bearer", "stable authentication reason class")
    require(jwt_test, "real listener authentication telemetry has request id", "secret-safe telemetry integration")
    print("[PASS] stable auth telemetry and secret-safe log regression")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
