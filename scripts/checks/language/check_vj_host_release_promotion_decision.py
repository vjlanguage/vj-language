#!/usr/bin/env python3
"""Check HOST-005 host-library release promotion decision record."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
DECISION = ROOT / "docs/plan/vj-language-host-release-promotion-decision-2026-07-30.md"
DEFERRED = ROOT / "docs/plan/vj-language-stage-four-game-host-deferred-record-2026-07-30.md"
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-game-host-contracts-2026-07-30.md"


def main() -> int:
    errors: list[str] = []

    if not DECISION.is_file():
        errors.append("missing HOST-005 decision record")
    else:
        text = DECISION.read_text(encoding="utf-8")
        for phrase in (
            "HOST-005",
            "libvj_raylib.a",
            "Excluded",
            "portable",
            "Do not promote",
            "VERSION-NOTES.md",
            "hard-real-time",
            "FPS",
            "libvj_libuv.a",
            "libcaf_core.a",
            "check_vj_host_release_promotion_decision.py",
        ):
            if phrase not in text:
                errors.append(f"decision missing: {phrase}")

    if DEFERRED.is_file():
        text = DEFERRED.read_text(encoding="utf-8")
        if "HOST-005" not in text:
            errors.append("deferred record missing HOST-005")
        if "vj-language-host-release-promotion-decision-2026-07-30.md" not in text:
            errors.append("deferred record must link HOST-005 decision")
        # Require done marker near HOST-005 (finite closure).
        if "**done**" not in text or "HOST-005" not in text:
            errors.append("deferred record must mark HOST-005 done")
        host005_line = next((ln for ln in text.splitlines() if "`HOST-005`" in ln), "")
        if host005_line and "**done**" not in host005_line:
            errors.append("HOST-005 row must be marked **done**")
    else:
        errors.append("missing deferred record")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        if "Host libs are not implied in the portable language release bundle until promoted" not in text:
            errors.append("host contract packaging rule missing")
    else:
        errors.append("missing host contracts")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ HOST-005: raylib excluded from portable language release bundle")
    print("VJ HOST-005: promotion criteria recorded for future RLS owner task")
    return 0


if __name__ == "__main__":
    sys.exit(main())
