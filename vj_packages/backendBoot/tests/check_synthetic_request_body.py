"""Verify RequestView body reads on synthetic Requests in source and VJP."""
import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[3]
TESTS = Path(__file__).resolve().parent

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--evidence", type=Path, required=True)
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=False)

runtime = args.runtime.resolve()
entry = TESTS / "syntheticRequestBodyService.vj"
program = args.evidence / "syntheticRequestBodyService.vjp"
environment = dict(os.environ, VJ_DISABLE_INSTALLED_PACKAGES="1")
build = subprocess.run([str(runtime), "build", "--no-env", str(entry), "--emit", "program",
                        "-o", str(program)], cwd=ROOT, env=environment,
                       capture_output=True, text=True, timeout=60)
(args.evidence / "vjp-build.log").write_text(build.stdout + build.stderr)

lanes = []
if build.returncode == 0:
    for name, path in (("source", entry), ("vjp", program)):
        process = subprocess.run([str(runtime), "run", "--no-env", str(path)], cwd=ROOT,
                                 env=environment, capture_output=True, text=True, timeout=30)
        (args.evidence / f"{name}.log").write_text(process.stdout + process.stderr)
        lanes.append({"lane": name, "exitCode": process.returncode,
                      "stdout": process.stdout, "stderr": process.stderr,
                      "passed": process.returncode == 0 and
                      process.stdout.splitlines() == ["synthetic-body"]})

result = {"passed": build.returncode == 0 and len(lanes) == 2 and
          all(lane["passed"] for lane in lanes),
          "runtime": str(runtime), "buildExitCode": build.returncode, "lanes": lanes}
(args.evidence / "results.json").write_text(json.dumps(result, indent=2) + "\n")
if not result["passed"]:
    raise SystemExit("RequestView.readBodyBytes lost the synthetic Request body")
print("PASS RequestView.readBodyBytes preserves synthetic Request body in source and VJP")
