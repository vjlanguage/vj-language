#!/usr/bin/env python3
"""Keep the local TLS OSS fixture alive for package browser acceptance."""
import shlex
import json
import signal
import sys
import threading
from pathlib import Path

from oss_fixture import endpoint


def main():
    directory = Path(sys.argv[1])
    directory.mkdir(parents=True, exist_ok=True)
    stopped = threading.Event()
    signal.signal(signal.SIGTERM, lambda _signal, _frame: stopped.set())
    with endpoint(directory, advertised_host="127.0.0.1", port=9443) as (fixture, environment):
        for name, value in environment.items():
            print(f"export {name}={shlex.quote(value)}")
        sys.stdout.flush()
        while not stopped.wait(0.5):
            pass
        (directory / "result.json").write_text(json.dumps({
            "privatePutCount": len(fixture.private_puts),
            "privatePuts": [[key, len(data), acl] for key, data, acl in fixture.private_puts],
            "presignedRequests": fixture.presigned_requests,
            "copies": fixture.copies,
        }, indent=2) + "\n")


if __name__ == "__main__":
    main()
