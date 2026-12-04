#!/usr/bin/env python3
"""Check Task settlement invariants and replay the missing-detachment fault."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tlc_jar", type=Path)
    jar = parser.parse_args().tlc_jar.resolve(strict=True)
    java_home = os.environ.get("JAVA_HOME")
    java = str(Path(java_home) / "bin/java") if java_home else "java"
    model = Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory(prefix="vj-task-settlement-") as directory:
        scratch = Path(directory)
        shutil.copyfile(model / "TaskSettlement.tla", scratch / "TaskSettlement.tla")
        cfg = (model / "TaskSettlement.cfg").read_text()
        (scratch / "TaskSettlement.cfg").write_text(cfg)
        (scratch / "Fault.cfg").write_text(
            cfg.replace("ClearWaiterDependency = TRUE", "ClearWaiterDependency = FALSE")
        )
        tlc = [java, "-XX:+UseParallelGC", "-cp", str(jar), "tlc2.TLC", "-workers", "1"]
        subprocess.run(
            [*tlc, "-dump", "dot,actionlabels", "graph.dot",
             "-config", "TaskSettlement.cfg", "TaskSettlement.tla"],
            cwd=scratch,
            check=True,
        )
        transitions = re.findall(
            r'^(-?\d+) -> (-?\d+) \[label="([^"]+)"',
            (scratch / "graph.dot").read_text(),
            re.MULTILINE,
        )
        late_completions = {end for _, end, action in transitions if action == "LateSettlement"}
        duplicate_noops = {
            end for start, end, action in transitions
            if action == "DuplicateCompletion" and start == end
        }
        if not late_completions & duplicate_noops:
            raise SystemExit("TLC did not reach a duplicate callback after late settlement.")

        failure = subprocess.run(
            [*tlc, "-config", "Fault.cfg", "TaskSettlement.tla"],
            cwd=scratch,
            capture_output=True,
            text=True,
        )
        expected_failure = "Invariant DependencyDetachedOnSettlement is violated."
        if not failure.returncode or expected_failure not in failure.stdout:
            raise SystemExit(failure.stdout + failure.stderr)
        print("TLC rejected the missing-detachment fault.")


if __name__ == "__main__":
    main()
