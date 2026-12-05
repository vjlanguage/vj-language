"""Require plugin and bind failures to release previously acquired resources."""
import argparse
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("runtime", type=Path)
parser.add_argument("--evidence", type=Path, required=True)
parser.add_argument("--entry", type=Path, default=Path(__file__).with_name("service.vj"))
args = parser.parse_args()
args.evidence.mkdir(parents=True, exist_ok=True)
results = {}
for case in ("pluginFailure", "bindFailure"):
    with tempfile.TemporaryDirectory(prefix=f"backend-boot-{case}-") as directory, socket.socket() as listener:
        listener.bind(("0.0.0.0", 0))
        port = listener.getsockname()[1]
        if case == "bindFailure":
            listener.listen()
        else:
            listener.close()
        database = Path(directory) / "store.db"
        env = dict(os.environ, VJ_ENV_FILE=os.devnull, VJ_ROUTE_TEST_PORT=str(port),
                   BOOT_DATABASE=str(database), BOOT_FAIL_PLUGIN="1" if case == "pluginFailure" else "0")
        with (args.evidence / f"{case}.log").open("w") as log:
            process = subprocess.Popen([str(args.runtime.resolve()), "run", str(args.entry.resolve())],
                                       env=env, stdout=log, stderr=log)
            timed_out = False
            try:
                process.wait(timeout=6)
            except subprocess.TimeoutExpired:
                timed_out = True
                process.kill()
                process.wait()
        text = (args.evidence / f"{case}.log").read_text()
        with sqlite3.connect(database) as db:
            rows = db.execute("SELECT COUNT(*) FROM writes").fetchone()[0]
        results[case] = {"timedOut": timed_out, "exit": process.returncode, "writes": rows,
                         "cleanupCount": text.splitlines().count("storage-stopped"), "diagnostic": text}
(args.evidence / "results.json").write_text(json.dumps(results, indent=2) + "\n")
for case, result in results.items():
    assert not result["timedOut"], (case, result)
    assert result["exit"] > 0 and result["writes"] == 0 and result["cleanupCount"] == 1, (case, result)
    expected = "HTTP listener bind failed" if case == "bindFailure" else "unable to open database file"
    assert expected in result["diagnostic"], (case, result)
print("backendBoot startup failure cleanup passed")
