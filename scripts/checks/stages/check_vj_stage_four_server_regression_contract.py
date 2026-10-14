#!/usr/bin/env python3
"""Check LT-028.5 Stage Four server long-term regression preservation."""

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-server-regression-preservation-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testStageFourServerProduct.vj"
CLEAN = ROOT / "scripts/checks/stages/check_vj_stage_four_server_clean_env.sh"
MAKEFILE = ROOT / "Makefile"
FOUNDATION = ROOT / "tests/misc/testServerProductFixture.vj"


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (CONTRACT, "028.5"),
        (FIXTURE, "Stage Four server fixture"),
        (CLEAN, "028.4 clean-env script"),
        (MAKEFILE, "Makefile"),
        (FOUNDATION, "foundation server fixture"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-028.5",
            "testStageFourServerProduct.vj",
            "check-vj-stage-four-server",
            "check_vj_stage_four_server_clean_env.sh",
            "testServerProductFixture.vj",
            "Preservation rules",
            "Forbidden",
            "029",
            "030",
        ):
            if phrase not in text:
                errors.append(f"028.5 contract missing: {phrase}")

    if MAKEFILE.is_file():
        mk = MAKEFILE.read_text(encoding="utf-8")
        if "check-vj-stage-four-server:" not in mk:
            errors.append("Makefile missing check-vj-stage-four-server target")
        if "check_vj_stage_four_server_clean_env.sh" not in mk:
            errors.append("Makefile target must invoke clean-env script")

    if FIXTURE.is_file():
        fx = FIXTURE.read_text(encoding="utf-8")
        for phrase in ("028.3", "ERR 500", "listenTcp", "shutdown closes database"):
            if phrase not in fx:
                errors.append(f"fixture missing preserved surface: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("RUN scripts/checks/stages/check_vj_stage_four_server_clean_env.sh")
    rc = subprocess.run(["bash", str(CLEAN)], cwd=str(ROOT)).returncode
    if rc != 0:
        print("ERROR: Stage Four server clean-env regression gate failed")
        return rc

    print("VJ Stage Four 028.5: server regression identity preserved")
    print("VJ Stage Four 028.5: Makefile + clean-env gate wired")
    print("VJ Stage Four 028.5: completes VJLANG-LT-028")
    return 0


if __name__ == "__main__":
    sys.exit(main())
