#!/usr/bin/env python3
"""Create the first closure under a published optimized HTTP generation."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import time

from check_vj_http_server_lifecycle import ROOT, request, wait_until


SOURCE = ROOT / "tests/integration/http/deferredClosurePromotion.vj"


def check(runtime, entry, evidence, environment, *, require_promotion):
    evidence.mkdir()
    profile_path = evidence / "tiers.json"
    log_path = evidence / "server.log"
    with log_path.open("w") as log:
        process = subprocess.Popen(
            [runtime, "run", "--no-env", entry], cwd=ROOT,
            env=dict(environment, VJ_COMPONENT_TIER_COUNTER_FILE=str(profile_path)),
            stdout=log, stderr=subprocess.STDOUT,
        )
    try:
        def listening_port():
            for line in log_path.read_text().splitlines():
                if line.startswith("ready:"):
                    return int(line.split(":", 1)[1])
            return None

        port = wait_until(listening_port, process)
        # Startup makes the runtime hot. Leave the listener idle while that
        # generation is prepared so the first request can enter it directly.
        time.sleep(1)
        response = request(port, "/closure")
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=8)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
                raise

    profile = json.loads(profile_path.read_text())
    generation = profile["candidateGeneration"]
    requests = profile["requestTierEventAttribution"]["entries"]
    optimized_request = len(requests) == 1 and requests[0]["optimizedCandidate"]
    result = {
        "response": response,
        "exit": process.returncode,
        "submittedGenerations": generation["submitted"],
        "publishedGenerations": generation["published"],
        "lastCandidateFailure": generation["lastFailure"],
        "requests": requests,
    }
    (evidence / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    print(f"{entry.suffix}: response={response!r}, candidate publications={generation['published']}, "
          f"optimized first request={optimized_request}")
    completed = (response == [200, "41:42"] and process.returncode == 0 and
                 len(requests) == 1 and requests[0]["completed"])
    return completed and (not require_promotion or optimized_request and
                          generation["submitted"] == generation["published"] == 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    runtime = args.runtime.resolve()
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    artifact = evidence / "deferredClosurePromotion.vjp"
    environment = dict(os.environ, VJ_STDLIB_PATH=str(ROOT / "engine/vj/cpp/product/std"),
                       VJ_DISABLE_INSTALLED_PACKAGES="1", VJ_RUN_USE_ADJACENT_ARTIFACT="0",
                       VJ_HTTP_EXECUTION_WORKERS="1")
    subprocess.run([runtime, "build", SOURCE, "--emit", "program", "-o", artifact],
                   cwd=ROOT, env=environment, check=True)
    source = check(runtime, SOURCE, evidence / "source", environment, require_promotion=True)
    emitted = check(runtime, artifact, evidence / "program", environment, require_promotion=False)
    return int(not (source and emitted))


if __name__ == "__main__":
    raise SystemExit(main())
