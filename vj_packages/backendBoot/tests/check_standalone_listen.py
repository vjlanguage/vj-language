"""Run the installed backendBoot source package without a Node process or adapter."""
import argparse
import http.client
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time


PACKAGE = Path(__file__).resolve().parents[1]
FIXTURE = PACKAGE / "tests/standaloneListen.vj"


def install(runtime, root, app, evidence, env, fixture):
    package = root / "registry/backendBoot"
    shutil.copytree(PACKAGE / "src", package / "src")
    shutil.copy2(PACKAGE / "vj.json", package)
    version = json.loads((package / "vj.json").read_text())["version"]
    manifest = {"manifestVersion": 1, "entry": fixture.name, "exports": {".": fixture.name},
                "name": "listenerTest", "version": "1.0.0", "dependencies": {"backendBoot": version}}
    (app / "vj.json").write_text(json.dumps(manifest))
    shutil.copy2(app / "vj.json", evidence / "install.json")
    with (evidence / "install.log").open("w") as log:
        subprocess.run([runtime.with_name("vjpm"), "install"], cwd=app, check=True, timeout=30,
                       env=dict(env, VJPM_REGISTRY=package.parent.as_uri()), stdout=log, stderr=log)
    shutil.copy2(app / "vj.lock", evidence)
    installed = app / "vj_packages/backendBoot"
    assert (installed / "src/application.vj").is_file()
    assert not (installed / "node").exists()
    assert json.loads((app / "vj.json").read_text()) == manifest
    shutil.copy2(app / "vj.json", evidence)
    shutil.copy2(fixture, app)
    shutil.copy2(fixture, evidence)


def request(conn, path, record):
    conn.request("GET", path)
    response = conn.getresponse()
    body = response.read()
    record["responses"].append(dict(path=path, status=response.status,
                                     headers=response.getheaders(), body=body.hex()))
    assert response.status == 200 and body == b"standalone"
    assert response.getheader("Keep-Alive") == "timeout=2"


def listener_port(process, log):
    deadline = time.monotonic() + 8
    while True:
        for line in log.read_text().splitlines():
            if line.startswith("READY "):
                return int(line.split()[1])
        if process.poll() is not None or time.monotonic() >= deadline:
            raise AssertionError(f"listener failed to start, see {log}")
        time.sleep(0.02)


def exercise(process, log, record):
    port = listener_port(process, log)
    record["port"] = port
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
    try:
        request(conn, "/health", record)
        first = conn.sock
        assert first is not None
        request(conn, "/health", record)
        assert conn.sock is first
        started = time.monotonic()
        assert first.recv(1) == b""
        record["idleMs"] = round(1000 * (time.monotonic() - started))
        assert 1850 <= record["idleMs"] < 2900, record
    finally:
        conn.close()
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=3)
    try:
        request(conn, "/stop", record)
    finally:
        conn.close()
    assert process.wait(timeout=3) == 0
    expected = ["returned", "listening", "connection", "handler:/health", "request-once",
                "request", "resumed", "handler:/health", "request", "resumed", "connection", "handler:/stop",
                "request", "close", "closed"]
    events = [line for line in log.read_text().splitlines() if line in expected]
    record["events"] = events
    assert events == expected, events


def run(runtime, entry, app, evidence, env, probe, separate_stderr=False):
    log = evidence / "server.log"
    cmd = [str(runtime), "run", "--no-env", entry.name]
    record = {"command": cmd, "responses": [], "passed": False}
    from contextlib import nullcontext
    with log.open("w") as output, (
        (evidence / "stderr.log").open("w") if separate_stderr else nullcontext(output)
    ) as diagnostics:
        process = subprocess.Popen(cmd, cwd=app, env=env, stdout=output, stderr=diagnostics)
        try:
            probe(process, log, record)
            record["passed"] = True
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
            record["exit"] = process.returncode
            (evidence / "result.json").write_text(json.dumps(record, indent=2) + "\n")


def run_consumer(fixture, probe, description, *, separate_stderr=False):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    out = args.evidence.resolve()
    out.mkdir(parents=True, exist_ok=False)
    runtime = args.runtime.resolve()
    failures = []
    with tempfile.TemporaryDirectory(prefix="standalone-listen-") as tmp:
        root = Path(tmp)
        app = root / "app"
        app.mkdir()
        env = dict(PATH="/usr/bin:/bin", HOME=tmp, VJ_RUN_USE_ADJACENT_ARTIFACT="0")
        install(runtime, root, app, out, env, fixture)
        for mode in ("source", "vjp"):
            evidence = out / mode
            evidence.mkdir()
            entry = app / fixture.name
            try:
                if mode == "vjp":
                    artifact = app / "listener.vjp"
                    with (evidence / "build.log").open("w") as log:
                        subprocess.run([runtime, "build", "--no-env", entry.name, "-o", artifact.name],
                                       cwd=app, env=env, stdout=log, stderr=log, check=True, timeout=30)
                    entry = artifact
                run(runtime, entry, app, evidence, env, probe, separate_stderr)
            except (AssertionError, OSError, subprocess.SubprocessError, http.client.HTTPException) as error:
                failures.append(f"{mode}: {error!r}")
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"Installed backendBoot {fixture.name} passed in source and VJP")


if __name__ == "__main__":
    run_consumer(FIXTURE, exercise, __doc__)
