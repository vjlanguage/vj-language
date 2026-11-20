#!/usr/bin/env python3
"""Exercise inline byte construction and slicing across suspension and GC stress."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FIXTURE = ROOT / "tests/fixtures/cppBytesInlineGc.vj"
BYTES_FROM_STRING_ID = "25"
BYTES_SLICE_ID = "28"
LANES = ("source", "program", "aot")


def run_lane(binary: Path, lane: str) -> None:
    with tempfile.TemporaryDirectory(prefix=f"vj-bytes-inline-gc-{lane}-") as temporary:
        root = Path(temporary).resolve()
        environment = {key: os.environ[key] for key in
                       ("PATH", "HOME", "LANG", "LC_ALL", "SYSTEMROOT") if key in os.environ}
        environment.update({
            "TMPDIR": str(root),
            "TMP": str(root),
            "TEMP": str(root),
            "VJ_VM_BASELINE_TIER": "1",
            "VJ_VM_MID_TIER": "1",
            "VJ_COMPONENT_GC_STRESS": "1",
            "VJ_ARTIFACT_ROOT": str(binary.parent.parent),
        })
        entry = FIXTURE
        if lane != "source":
            entry = root / (lane + ".vjp")
            command = [str(binary), "build", "--no-env", str(FIXTURE), "--emit", "program"]
            if lane == "aot":
                command.append("--aot")
            subprocess.run([*command, "-o", str(entry)], cwd=root, env=environment, check=True)
        profile = root / (lane + "-cost.json")
        run_environment = environment | {"VJ_COMPONENT_COST_PROFILE_FILE": str(profile)}
        result = subprocess.run(
            [str(binary), "run", "--no-env", str(entry)], cwd=root, env=run_environment)
        if result.returncode != 42:
            raise AssertionError(f"{lane} returned {result.returncode}, expected 42")
        data = json.loads(profile.read_text())
        inline = data["inlineHostEffects"]["byIdentity"].get(BYTES_FROM_STRING_ID, {}).get("calls", 0)
        inline_slices = data["inlineHostEffects"]["byIdentity"].get(BYTES_SLICE_ID, {}).get("calls", 0)
        if inline != 512 or inline_slices != 128:
            raise AssertionError(
                f"{lane}: expected 512 inline conversions and 128 inline slices, got "
                f"{inline} and {inline_slices}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--list-modules", action="store_true")
    selection.add_argument("--module")
    args = parser.parse_args()
    if args.list_modules:
        print("\n".join(LANES))
        return
    requested = args.module if args.module is not None else os.environ.get("VJ_GA_TEST_MODULE", "")
    if requested and requested not in LANES:
        parser.error(f"unknown bytes-inline-gc test module: {requested}")
    binary = args.binary.resolve(strict=True)
    lanes = (requested,) if requested else LANES
    for completed, lane in enumerate(lanes, start=1):
        print(f"running test module: {lane}", flush=True)
        run_lane(binary, lane)
        if requested:
            print(f"GA test module passed [+1/1]: {lane}", flush=True)
        else:
            print(f"GA test module passed [+1, {completed}]: {lane}", flush=True)
    print(f"GA test modules passed [+{len(lanes)}]", flush=True)


if __name__ == "__main__":
    main()
