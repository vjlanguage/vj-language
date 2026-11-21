"""Validate one non-secret environment fixture across product host languages."""

import argparse
import http.client
import json
import os
import signal
import shlex
import shutil
import sqlite3
import socket
import time
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/env"))
from env_file import load_env, parse_env, require_env  # noqa: E402

EXPECTED = {
    "ENV_CONTRACT_PLAIN": "hello", "ENV_CONTRACT_HASH": "prefix",
    "ENV_CONTRACT_SINGLE": " a=b#c ", "ENV_CONTRACT_DOUBLE": "line1\nline2",
    "ENV_CONTRACT_MULTI": "first\nsecond", "ENV_CONTRACT_UNICODE": "厨房",
    "ENV_CONTRACT_EMPTY": "", "ENV_CONTRACT_DUPLICATE": "last",
    "ENV_CONTRACT_LITERAL": "${ENV_CONTRACT_PLAIN}", "ENV_CONTRACT_OVERRIDE": "file",
    "__proto__": "literal", "constructor": "plain",
}
SECRET_SENTINEL = "VJ_ENV_TEST_SECRET_SENTINEL_6f49d2"


def checked(command: list[str], environment: dict[str, str], *, cwd: Path = ROOT) -> str:
    result = subprocess.run(command, cwd=cwd, env=environment, capture_output=True,
                            text=True, timeout=60, check=False)
    if result.returncode:
        raise AssertionError(f"command failed ({result.returncode}): {command}\n{result.stderr}")
    return result.stdout


def checked_vj(command: list[str], environment: dict[str, str]) -> str:
    output = checked(command, environment)
    _, marker, values = output.partition("env-contract-begin\n")
    assert marker and values.endswith("env-contract-end\n")
    return values.removesuffix("env-contract-end\n")


def free_port() -> int:
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return int(probe.getsockname()[1])


def check_express_env_file(binary: Path, environment: dict[str, str], directory: Path,
                           *, aot: bool = False) -> None:
    """Exercise .env loading through the ordinary Express-shaped HTTP path."""
    environment = dict(environment)
    environment.pop("BENCHMARK_PORT", None)
    environment.pop("VJ_ENV_FILE", None)
    port = free_port()
    env_path = directory / "express.env"
    env_path.write_text(f"BENCHMARK_PORT={port}\n", encoding="utf-8")
    entry = ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj"
    if aot:
        artifact = directory / "express.vjp"
        checked([str(binary), "build", str(entry), "--emit", "program", "--aot", "-o", str(artifact)],
                environment)
        entry = artifact
    process = subprocess.Popen(
        [str(binary), "run", "--env-file", str(env_path), str(entry)],
        cwd=ROOT, env=environment, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, start_new_session=True,
    )
    try:
        deadline = time.monotonic() + 30.0
        while True:
            try:
                client = http.client.HTTPConnection("127.0.0.1", port, timeout=1.0)
                try:
                    client.request("GET", "/health")
                    response = client.getresponse()
                    assert response.status == 200 and json.loads(response.read().decode("utf-8")) == {"status": "ok"}
                    client.request("GET", "/api/items/a%20b")
                    response = client.getresponse()
                    assert response.status == 200 and json.loads(response.read().decode("utf-8")) == {"id": "a b", "status": "ok"}
                    client.request("GET", "/missing")
                    response = client.getresponse()
                    assert response.status == 404 and response.read().decode("utf-8") == "not found"
                    break
                finally:
                    client.close()
            except (ConnectionRefusedError, TimeoutError, OSError, http.client.HTTPException):
                if process.poll() is not None:
                    raise AssertionError(process.stderr.read())
                if time.monotonic() >= deadline:
                    raise AssertionError("Express-shaped .env service did not become ready")
                time.sleep(0.02)
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGTERM)
        process.wait(timeout=10)
        assert process.returncode == 0, process.stderr.read()


def check_vjblog_api_env_file(binary: Path, environment: dict[str, str], directory: Path,
                             *, aot: bool = False) -> None:
    """Exercise .env values through the real VJ Blog migration and API entry."""
    root = directory / "blog-api-root"
    port = free_port()
    env_path = directory / "blog-api.env"
    env_path.write_text(
        f"VJBLOG_ROOT={root}\nVJBLOG_PORT={port}\nVJ_ENV=development\n"
        "VJBLOG_JWT_ALLOW_EPHEMERAL=1\n",
        encoding="utf-8",
    )
    api_environment = dict(environment)
    for key in list(api_environment):
        if key.startswith("VJBLOG_") or key in {"VJ_ENV", "VJ_ENV_FILE"}:
            api_environment.pop(key)
    migration = checked(
        [str(binary), "run", "--env-file", str(env_path), str(ROOT / "vjblog/migrate.vj")],
        api_environment,
    )
    assert f"VJBlog schema ready: sqlite:{root}/data/vjblog.db" in migration
    database_path = root / "data/vjblog.db"
    assert database_path.is_file()
    with sqlite3.connect(database_path) as database:
        assert database.execute(
            "SELECT COUNT(*) FROM vjblog_schema_migrations WHERE id = 1 AND version = 1"
        ).fetchone()[0] == 1

    entry = ROOT / "vjblog/api.vj"
    if aot:
        artifact = directory / "blog-api.vjp"
        checked([str(binary), "build", str(entry), "--emit", "program", "--aot", "-o", str(artifact)],
                api_environment)
        entry = artifact
    process = subprocess.Popen(
        [str(binary), "run", "--env-file", str(env_path), str(entry)],
        cwd=ROOT, env=api_environment, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, start_new_session=True,
    )
    try:
        deadline = time.monotonic() + 45.0
        while True:
            try:
                client = http.client.HTTPConnection("127.0.0.1", port, timeout=2.0)
                try:
                    client.request("GET", "/health")
                    response = client.getresponse()
                    body = json.loads(response.read().decode("utf-8"))
                    assert response.status == 200, body
                    assert response.getheader("content-type") == "application/json; charset=utf-8"
                    assert response.getheader("x-content-type-options") == "nosniff"
                    assert response.getheader("x-frame-options") == "SAMEORIGIN"
                    assert body["status"] == "ok"
                    assert body["app"]["root_dir"] == str(root), (
                        f"VJ Blog API root from .env differs: {body['app']['root_dir']!r} "
                        f"!= {str(root)!r}"
                    )
                    assert body["app"]["env"] == "development"
                    assert body["database"]["url"] == f"sqlite:{root}/data/vjblog.db"
                    assert body["database"]["schema_ready"] is True
                    break
                finally:
                    client.close()
            except (ConnectionRefusedError, TimeoutError, OSError, http.client.HTTPException):
                if process.poll() is not None:
                    raise AssertionError(process.stderr.read())
                if time.monotonic() >= deadline:
                    raise AssertionError("VJ Blog API did not become ready from its .env configuration")
                time.sleep(0.025)
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGTERM)
        process.wait(timeout=10)
        assert process.returncode == 0, process.stderr.read()


def check_cpp_env_loader(environment: dict[str, str], directory: Path, fixture: Path) -> None:
    """Compile and run the standalone C++ loader against the shared fixture."""
    compiler = shlex.split(os.environ.get("CXX", "c++"))
    if not compiler or shutil.which(compiler[0]) is None:
        raise AssertionError("C++ compiler is unavailable for the shared environment contract")
    executable = directory / "shared-env-loader-probe"
    malformed = directory / "cpp-malformed.env"
    malformed.write_text(
        f"ENV_CPP_SECRET={SECRET_SENTINEL}\nBROKEN\n", encoding="utf-8"
    )
    checked(compiler + [
        "-std=c++20", "-Wall", "-Wextra", "-Wpedantic",
        "-I", str(ROOT / "include"), "-I", str(ROOT / "engine/cpp/include"),
        str(ROOT / "tests/unit/shared_env_loader_probe.cpp"), "-o", str(executable),
    ], environment)
    cpp_environment = dict(environment)
    cpp_environment.pop("ENV_CPP_PARTIAL", None)
    cpp_environment.pop("ENV_CPP_SECRET", None)
    checked([str(executable), str(fixture), str(malformed)], cpp_environment)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--http-aot", choices=("express", "blog"))
    args = parser.parse_args()
    binary = args.binary.resolve()
    if args.http_aot:
        check = {"express": check_express_env_file, "blog": check_vjblog_api_env_file}[args.http_aot]
        with tempfile.TemporaryDirectory(prefix=f"vj-env-{args.http_aot}-aot-") as temporary:
            check(binary, os.environ.copy(), Path(temporary), aot=True)
        print(f"shared env: {args.http_aot} AOT HTTP PASS")
        return
    fixture = ROOT / "tests/fixtures/env/portable.env"
    assert parse_env(fixture.read_text(encoding="utf-8")) == EXPECTED
    try:
        parse_env("ENV_CONTRACT_NUL=value\0tail")
    except ValueError as error:
        assert str(error) == "environment file contains NUL"
    else:
        raise AssertionError("Python parser accepted NUL in environment data")
    assert parse_env("export =ordinary\nexport KEY=exported\n") == {"export": "ordinary", "KEY": "exported"}
    special_keys = "__proto__=literal\nconstructor=plain\n"
    assert parse_env(special_keys) == {"__proto__": "literal", "constructor": "plain"}
    for invalid in ["VALID=ok\ninvalid", "1BAD=no", "A='unterminated", "A='value' extra", "A=\0", "A= \t\nB=value", "A='bare\rreturn'", "export\tKEY=value"]:
        try:
            parse_env(invalid)
        except ValueError:
            pass
        else:
            raise AssertionError("malformed assignment accepted")
    try:
        parse_env("VALID=ok\ninvalid")
    except ValueError as error:
        assert str(error) == "invalid environment assignment at line 2"
    else:
        raise AssertionError("malformed assignment did not produce a diagnostic")
    with tempfile.TemporaryDirectory(prefix="vj-env-secret-diagnostic-") as temporary:
        secret_path = Path(temporary) / "secret.env"
        secret_path.write_text(
            f"ENV_CONTRACT_SECRET={SECRET_SENTINEL}\nBROKEN\n", encoding="utf-8")
        secret_environment: dict[str, str] = {"UNRELATED": "kept"}
        try:
            load_env(secret_path, environment=secret_environment)
        except ValueError as error:
            assert str(error) == "invalid environment assignment at line 2"
            assert SECRET_SENTINEL not in str(error)
            assert secret_environment == {"UNRELATED": "kept"}
        else:
            raise AssertionError("Python loader accepted malformed secret-bearing environment data")
    target = {"ENV_CONTRACT_OVERRIDE": "process", "ENV_CONTRACT_EMPTY": ""}
    load_env(fixture, environment=target)
    assert target == dict(EXPECTED, ENV_CONTRACT_OVERRIDE="process")
    from env_file import lookup_env
    assert lookup_env("ENV_CONTRACT_EMPTY", environment=target) == ""
    assert lookup_env("ENV_CONTRACT_MISSING", environment=target) is None
    assert require_env("ENV_CONTRACT_EMPTY", environment=target) == ""
    try:
        require_env("ENV_CONTRACT_MISSING", environment=target)
    except ValueError as error:
        assert str(error) == "required environment variable is not set: ENV_CONTRACT_MISSING"
    else:
        raise AssertionError("Python required lookup accepted a missing key")
    environment = {k: v for k, v in os.environ.items() if not k.startswith("ENV_CONTRACT_")}
    environment.pop("VJ_ENV_FILE", None)
    environment.pop("__proto__", None)
    environment.pop("constructor", None)
    environment["ENV_CONTRACT_OVERRIDE"] = "process"
    environment["VJ_ARTIFACT_ROOT"] = str(binary.parent.parent)
    expected = dict(EXPECTED, ENV_CONTRACT_OVERRIDE="process")
    expected_host = {key: value for key, value in expected.items() if key.startswith("ENV_CONTRACT_")}
    node_loader = (ROOT / "vjblog/scripts/env-file.mjs").as_uri()
    node_special = (f"import {{parseEnvFile}} from '{node_loader}';"
                    f"console.log(JSON.stringify(parseEnvFile({json.dumps(special_keys)})));" )
    assert json.loads(checked(["node", "--input-type=module", "-e", node_special], environment)) == {
        "__proto__": "literal", "constructor": "plain"}
    node_lookup = (f"import {{lookupEnv,requireEnv}} from '{node_loader}';"
                   "const values={EMPTY:'',constructor:'own'};"
                   "if(lookupEnv('EMPTY',values)!==''||lookupEnv('MISSING',values)!==undefined||"
                   "lookupEnv('constructor',values)!=='own'||requireEnv('EMPTY',values)!=='')process.exitCode=1;"
                   "try{requireEnv('MISSING',values);process.exitCode=1;}catch(error){"
                   "if(error.message!=='required environment variable is not set: MISSING')process.exitCode=1;}")
    assert checked(["node", "--input-type=module", "-e", node_lookup], environment) == ""
    node = (f"import {{loadEnvFile}} from '{node_loader}';"
            "loadEnvFile(process.argv[1]);"
            "if(process.env['__proto__']!=='literal'||process.env.constructor!=='plain')process.exitCode=1;"
            "console.log(JSON.stringify(Object.fromEntries(Object.entries(process.env)"
            ".filter(([k])=>k.startsWith('ENV_CONTRACT_')))));" )
    assert json.loads(checked(["node", "--input-type=module", "-e", node, str(fixture)], environment)) == expected_host
    node_invalid_cases = ["VALID=ok\ninvalid", "1BAD=no", "A='unterminated",
                          "A='value' extra", "A= \t\nB=value", "export\tKEY=value"]
    node_invalid = (f"import {{parseEnvFile}} from '{node_loader}';"
                    f"for (const text of {json.dumps(node_invalid_cases)}) {{"
                    "try { parseEnvFile(text); process.exitCode = 1; } catch (_) {} }")
    assert checked(["node", "--input-type=module", "-e", node_invalid], environment) == ""
    node_diagnostic = (f"import {{parseEnvFile}} from '{node_loader}';"
                       "try { parseEnvFile('VALID=ok\\ninvalid'); process.exitCode = 1; }"
                       "catch (error) { if (error.message !== 'invalid environment assignment at line 2') process.exitCode = 1; }")
    assert checked(["node", "--input-type=module", "-e", node_diagnostic], environment) == ""
    with tempfile.TemporaryDirectory(prefix="vj-invalid-utf8-env-") as temporary:
        secret_env = Path(temporary) / "secret.env"
        secret_env.write_text(
            f"ENV_CONTRACT_SECRET={SECRET_SENTINEL}\nBROKEN\n", encoding="utf-8")
        node_secret = (f"import {{loadEnvFile}} from '{node_loader}';"
                       "let diagnostic='';"
                       "try { loadEnvFile(process.argv[1]); process.exitCode=1; }"
                       "catch (error) { diagnostic=error.message; }"
                       "if (diagnostic!=='invalid environment assignment at line 2'||"
                       f"diagnostic.includes('{SECRET_SENTINEL}')||"
                       "Object.hasOwn(process.env,'ENV_CONTRACT_SECRET')) process.exitCode=1;")
        assert checked(["node", "--input-type=module", "-e", node_secret,
                        str(secret_env)], environment) == ""
        invalid_utf8 = Path(temporary) / "invalid.env"
        invalid_utf8.write_bytes(b"ENV_CONTRACT_UTF8_PARTIAL=must-not-install\nBROKEN=\xff\n")
        node_invalid_utf8 = (f"import {{loadEnvFile}} from '{node_loader}';"
                             "try { loadEnvFile(process.argv[1]); process.exitCode = 1; } catch (error) {"
                             "if (error.message !== 'environment file is not valid UTF-8') process.exitCode = 1; }"
                             "if ('ENV_CONTRACT_UTF8_PARTIAL' in process.env) process.exitCode = 1;")
        assert checked(["node", "--input-type=module", "-e", node_invalid_utf8,
                        str(invalid_utf8)], environment) == ""
        try:
            load_env(invalid_utf8, environment={})
        except ValueError as error:
            assert str(error) == "environment file is not valid UTF-8"
        else:
            raise AssertionError("Python accepted invalid UTF-8 environment data")
    package_node = (f"import {{loadPackageEnv}} from '{node_loader}';"
                    "loadPackageEnv(process.cwd());"
                    "console.log(JSON.stringify(Object.fromEntries(Object.entries(process.env)"
                    ".filter(([k])=>k.startsWith('ENV_CONTRACT_')))));" )
    assert json.loads(checked(["node", "--input-type=module", "-e", package_node],
                             dict(environment, VJ_ENV_FILE=str(fixture)))) == expected_host
    manifest_probe = subprocess.run(
        ["node", str(ROOT / "vjblog/scripts/artifact-manifest.mjs")],
        cwd=ROOT / "vjblog",
        env=dict(environment, VJ_ENV_FILE=str(fixture),
                 VJBLOG_ARTIFACT_MANIFEST="from-shared-env.json"),
        capture_output=True, text=True, timeout=60,
    )
    assert manifest_probe.returncode != 0 and "from-shared-env.json" in manifest_probe.stderr
    empty_override = dict(environment, ENV_CONTRACT_OVERRIDE="")
    expected_empty_host = {key: value for key, value in dict(EXPECTED, ENV_CONTRACT_OVERRIDE="").items()
                           if key.startswith("ENV_CONTRACT_")}
    assert json.loads(checked(["node", "--input-type=module", "-e", node, str(fixture)], empty_override)) == expected_empty_host
    python = ("import os,json;print(json.dumps({k:v for k,v in os.environ.items()"
              " if k.startswith('ENV_CONTRACT_')}))")
    launcher = ROOT / "scripts/env/run.py"
    assert json.loads(checked([sys.executable, str(launcher), "--env-file", str(fixture), "--",
                               sys.executable, "-c", python], environment)) == expected_host
    with tempfile.TemporaryDirectory(prefix="vj-env-contract-") as temporary:
        directory = Path(temporary)
        check_cpp_env_loader(environment, directory, fixture)
        (directory / "vj.json").write_text('{"manifestVersion":1,"workspace":{"members":[]}}\n')
        env_path = directory / ".env"
        env_path.write_bytes(fixture.read_bytes())
        entry = directory / "envProbe.vj"
        output_lines = "\n".join(f'io.print(env.get("{key}"));' for key in EXPECTED)
        entry.write_text('import env from "std.env"\nimport io from "std.io"\n'
                         f'func main() -> int {{ io.print("env-contract-begin"); {output_lines} io.print("env-contract-end"); return 0; }}\n')
        for raw, diagnostic in ((b"ENV_CONTRACT_NUL=value\0tail\n", "environment file contains NUL"),
                                (b"ENV_CONTRACT_UTF8=\xff\n", "environment file is not valid UTF-8")):
            malformed_env = directory / "malformed.env"
            malformed_env.write_bytes(raw)
            malformed = subprocess.run(
                [str(binary), "run", "--env-file", str(malformed_env), str(entry)],
                cwd=ROOT, env=environment, capture_output=True, text=True, timeout=60,
            )
            assert malformed.returncode != 0 and malformed.stdout == ""
            assert diagnostic in malformed.stderr
        wanted = "".join(value + "\n" for value in expected.values())
        actual = checked_vj([str(binary), "run", str(entry)], environment)
        assert actual == wanted, f"non-secret fixture output: {actual!r}; expected: {wanted!r}"
        assert checked_vj([str(binary), "run", "--env-file", str(fixture), str(entry)], environment) == wanted
        priority_probe = directory / "envPriorityProbe.vj"
        priority_probe.write_text('import env from "std.env"\nimport io from "std.io"\n'
                                  'func main() -> int { io.print("env-contract-begin"); '
                                  'io.print(env.get("ENV_CONTRACT_OVERRIDE")); '
                                  'io.print("env-contract-end"); return 0; }\n')
        cli_env = directory / "cli-priority.env"
        cli_env.write_text("ENV_CONTRACT_OVERRIDE=cli-file\n", encoding="utf-8")
        selected_env = directory / "selected-priority.env"
        selected_env.write_text("ENV_CONTRACT_OVERRIDE=selected-file\n", encoding="utf-8")
        selected_file_environment = dict(environment, VJ_ENV_FILE=str(selected_env))
        selected_file_environment.pop("ENV_CONTRACT_OVERRIDE", None)
        assert checked_vj([str(binary), "run", "--env-file", str(cli_env), str(priority_probe)],
                          selected_file_environment) == "cli-file\n"
        process_override_environment = dict(selected_file_environment, ENV_CONTRACT_OVERRIDE="process")
        assert checked_vj([str(binary), "run", "--env-file", str(cli_env), str(priority_probe)],
                          process_override_environment) == "process\n"
        empty_process_override_environment = dict(selected_file_environment, ENV_CONTRACT_OVERRIDE="")
        assert checked_vj([str(binary), "run", "--env-file", str(cli_env), str(priority_probe)],
                          empty_process_override_environment) == "\n"
        disabled_environment = dict(environment, VJ_ENV_FILE=str(selected_env))
        disabled_environment.pop("ENV_CONTRACT_OVERRIDE", None)
        assert checked_vj([str(binary), "run", "--no-env", "--env-file", str(cli_env),
                           str(priority_probe)], disabled_environment) == "\n"
        disabled_with_process_environment = dict(disabled_environment, ENV_CONTRACT_OVERRIDE="process")
        assert checked_vj([str(binary), "run", "--no-env", "--env-file", str(cli_env),
                           str(priority_probe)], disabled_with_process_environment) == "process\n"
        lookup_fixture = ROOT / "tests/fixtures/stdEnvLookup.vj"
        lookup_environment = dict(environment, VJ_ENV_LOOKUP_EMPTY="")
        lookup_environment.pop("VJ_ENV_LOOKUP_MISSING", None)
        checked([str(binary), "run", str(lookup_fixture)], lookup_environment)
        lookup_artifact = directory / ".vjbuild/stdEnvLookup.vjp"
        lookup_artifact.parent.mkdir(parents=True, exist_ok=True)
        checked([str(binary), "build", str(lookup_fixture), "--emit", "program", "-o",
                 str(lookup_artifact)], lookup_environment)
        checked([str(binary), "run", str(lookup_artifact)], lookup_environment)
        checked([str(binary), "run", "--aot", str(lookup_fixture)], lookup_environment)
        checked([str(binary), "run", "--aot", str(lookup_artifact)], lookup_environment)
        artifact = directory / ".vjbuild/envProbe"
        artifact.parent.mkdir(parents=True, exist_ok=True)
        checked([str(binary), "build", str(entry), "--emit", "program", "-o", str(artifact)], environment)
        assert checked_vj([str(binary), "run", str(artifact)], environment) == wanted
        # Exercise the real VJ Blog worker through source, checked-program,
        # and AOT entry paths.  The fixture intentionally has no schema, so
        # the worker must fail at its documented readiness boundary while
        # still printing the .env-provided root.  This verifies configuration
        # loading without turning a missing database into a false success.
        worker_env = directory / "worker.env"
        worker_root = directory / "worker-root"
        worker_env.write_text(f"VJBLOG_ROOT={worker_root}\nVJBLOG_WORKER_INTERVAL_MS=0\n")
        worker_source = ROOT / "vjblog/worker.vj"
        def checked_worker(command: list[str]) -> str:
            result = subprocess.run(command, cwd=ROOT, env=environment,
                                    capture_output=True, text=True, timeout=60, check=False)
            assert result.returncode == 1 and result.stderr == ""
            assert f"Root: {worker_root}" in result.stdout
            assert "VJBlog schema is not ready" in result.stdout
            return result.stdout
        checked_worker([str(binary), "run", "--env-file", str(worker_env), str(worker_source)])
        worker_artifact = directory / ".vjbuild/worker.vjp"
        worker_artifact.parent.mkdir(exist_ok=True)
        checked([str(binary), "build", "--env-file", str(worker_env), str(worker_source),
                 "--emit", "program", "-o", str(worker_artifact)], environment)
        checked_worker([str(binary), "run", "--env-file", str(worker_env), str(worker_artifact)])
        checked_worker([str(binary), "run", "--aot", "--env-file", str(worker_env), str(worker_source)])
        checked_worker([str(binary), "run", "--aot", "--env-file", str(worker_env), str(worker_artifact)])
        check_express_env_file(binary, environment, directory)
        check_vjblog_api_env_file(binary, environment, directory)
        empty_override = dict(environment, ENV_CONTRACT_OVERRIDE="")
        assert checked_vj([str(binary), "run", str(entry)], empty_override) == "".join(
            ("" if key == "ENV_CONTRACT_OVERRIDE" else value) + "\n" for key, value in expected.items())
        env_path.write_text(f"ENV_CONTRACT_SECRET={SECRET_SENTINEL}\nBROKEN\n")
        invalid = subprocess.run([str(binary), "run", str(entry)], env=environment,
                                 capture_output=True, text=True, timeout=60)
        assert invalid.returncode != 0 and invalid.stdout == ""
        assert "line 2" in invalid.stderr
        assert SECRET_SENTINEL not in invalid.stdout and SECRET_SENTINEL not in invalid.stderr
        assert checked_vj([str(binary), "run", "--no-env", str(entry)], environment) == "".join(
            ("process" if key == "ENV_CONTRACT_OVERRIDE" else "") + "\n" for key in EXPECTED)
        unchanged = {"UNRELATED": "kept"}
        try:
            load_env(env_path, environment=unchanged)
        except ValueError:
            pass
        else:
            raise AssertionError("malformed file accepted")
        assert unchanged == {"UNRELATED": "kept"}
        python_invalid = subprocess.run([sys.executable, str(launcher), "--env-file", str(env_path), "--",
                                         sys.executable, "-c", "print('application-ready')"],
                                        env=environment, capture_output=True, timeout=60)
        assert python_invalid.returncode != 0 and python_invalid.stdout == b""
        assert python_invalid.stderr == b"invalid environment assignment at line 2\n"
        assert SECRET_SENTINEL.encode() not in python_invalid.stdout
        assert SECRET_SENTINEL.encode() not in python_invalid.stderr
        env_path.write_bytes(b'A="left\rright"\n')
        try:
            load_env(env_path, environment={})
        except ValueError:
            pass
        else:
            raise AssertionError("bare CR silently translated")
        env_path.write_bytes(b'\xef\xbb\xbfA=one\r\nB="first\r\nsecond"\r\n')
        normalized: dict[str, str] = {}
        load_env(env_path, environment=normalized)
        assert normalized == {"A": "one", "B": "first\nsecond"}
        env_path.unlink()
        load_env(env_path, environment={})
        for command in [[str(binary), "run", "--env-file", str(env_path), str(entry)],
                        [str(binary), "run", "--env-file", "", str(entry)],
                        [sys.executable, str(launcher), "--env-file", "", "--", sys.executable, "-c", "print('application-ready')"],
                        [sys.executable, str(launcher), "--env-file", str(env_path), "--", sys.executable, "-c", "raise SystemExit(0)"]]:
            missing = subprocess.run(command, env=environment, capture_output=True, timeout=60)
            assert missing.returncode != 0 and missing.stdout == b""
        status = subprocess.run([sys.executable, str(launcher), "--", sys.executable, "-c", "raise SystemExit(7)"],
                                cwd=directory, env=environment, timeout=60)
        assert status.returncode == 7
        terminated = subprocess.run([sys.executable, str(launcher), "--", sys.executable, "-c",
                                     "import os,signal;os.kill(os.getpid(),signal.SIGTERM)"],
                                    cwd=directory, env=environment, timeout=60)
        assert terminated.returncode == -signal.SIGTERM
    print("shared env: Python, Node, C++/VJ source and artifact values, overrides and failure boundaries PASS")


if __name__ == "__main__":
    main()
