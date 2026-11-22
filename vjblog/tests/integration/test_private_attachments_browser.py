"""Run an OSS browser test against the local HTTPS fixture."""

import argparse
import os
import sqlite3
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from test_nodefree_deployment import (
    ACCESS_KEY, BUCKET, IMAGE, PREFIX, REGION, ROLE, SECRET, acceptance_image,
    application, docker, extract, oss_fixture,
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="single executable Linux x86_64 release archive")
    parser.add_argument("--cleanup", action="store_true", help="exercise the admin OSS cleanup queue")
    args = parser.parse_args()
    archive = args.archive.resolve()
    spec_name = "ossCleanup.oss.mjs" if args.cleanup else "privateAttachments.oss.mjs"
    spec = Path(__file__).resolve().parents[2] / "client/tests" / spec_name
    with TemporaryDirectory(prefix="vjblog-oss-browser-") as scratch:
        work = Path(scratch)
        extract(archive, work)
        state = work / "state"
        state.mkdir()
        with oss_fixture(work) as fixture:
            image = acceptance_image("ubuntu:24.04", "amd64")
            setup = [
                "--platform", "linux/amd64", "-v", f"{work / 'vjblog'}:/release:ro",
                "-v", f"{state}:/state", "-v", f"{work / 'cert.pem'}:/trial-cert.pem:ro",
            ]
            endpoint = f"https://host.docker.internal:{fixture.server_port}"
            variables = {
                "VJ_ENV": "development", "VJBLOG_ROOT": "/state",
                "SSL_CERT_FILE": "/trial-cert.pem", "VJBLOG_API_HOST": "0.0.0.0",
                "VJBLOG_OSS_REGION": f"oss-{REGION}", "VJBLOG_OSS_BUCKET": BUCKET,
                "VJBLOG_OSS_PREFIX": PREFIX, "VJBLOG_OSS_ENDPOINT": endpoint,
                "VJBLOG_OSS_ACCESS_KEY_ID": ACCESS_KEY, "VJBLOG_OSS_ACCESS_KEY_SECRET": SECRET,
                "VJBLOG_OSS_ROLE_ARN": ROLE, "VJBLOG_OSS_STS_ENDPOINT": endpoint,
            }
            env = [arg for key, value in variables.items() for arg in ("-e", f"{key}={value}")]
            docker("run", "--rm", *setup, *env, image, "/release/vjblog", "migrate")
            if args.cleanup:
                with sqlite3.connect(state / "data/vjblog.db") as database:
                    database.executemany("INSERT INTO media_upload_reservations VALUES (?, 0)",
                                         [("retry-fixture.png",), ("batch-fixture.png",)])
                    database.execute("INSERT INTO media_cleanup_failures VALUES ('retry-fixture.png', unixepoch())")
                for key in ("retry-fixture.png", "batch-fixture.png"):
                    fixture.objects[f"/{BUCKET}/{PREFIX}/{key}"] = (IMAGE, "image/png")
            gateway = ["--add-host", "host.docker.internal:host-gateway"] if sys.platform == "linux" else []
            with application(setup, env, gateway, image, single=True) as (port, _):
                subprocess.run(
                    ["node", "--test", str(spec)], check=True,
                    env={**os.environ, "VJBLOG_BROWSER_URL": f"http://127.0.0.1:{port}"},
                )
            assert len(fixture.objects) == (0 if args.cleanup else 2) and not fixture.rejected
            if args.cleanup:
                with sqlite3.connect(state / "data/vjblog.db") as database:
                    assert database.execute("SELECT COUNT(*) FROM media_upload_reservations").fetchone() == (0,)
                    assert database.execute("SELECT COUNT(*) FROM media_cleanup_failures").fetchone() == (0,)


if __name__ == "__main__":
    main()
