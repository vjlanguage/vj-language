"""Compare installed VJ listener mutations against a separately recorded Express server."""
import json
from pathlib import Path
import sys

from check_standalone_listen import run_consumer


def exercise(process, log, record):
    assert process.wait(timeout=8) == 0, log
    actual = [line[4:] for line in log.read_text().splitlines() if line.startswith("OBS ")]
    record["events"] = actual
    expected = json.loads(reference.read_text())
    assert expected and actual == expected, (actual, expected)


if __name__ == "__main__":
    if sys.argv[-2] != "--reference":
        raise SystemExit("Pass --reference with the JSON output from standaloneEmitter.cjs")
    reference = Path(sys.argv[-1])
    del sys.argv[-2:]
    run_consumer(Path(__file__).with_name("standaloneEmitter.vj"), exercise, __doc__)
