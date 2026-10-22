"""Validate one non-secret environment fixture across product host languages."""

import argparse
import json
import os
import signal
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/env"))
from env_file import load_env, parse_env  # noqa: E402

EXPECTED = {
    "ENV_CONTRACT_PLAIN": "hello", "ENV_CONTRACT_HASH": "prefix",
    "ENV_CONTRACT_SINGLE": " a=b#c ", "ENV_CONTRACT_DOUBLE": "line1\nline2",
    "ENV_CONTRACT_MULTI": "first\nsecond", "ENV_CONTRACT_UNICODE": "厨房",
    "ENV_CONTRACT_EMPTY": "", "ENV_CONTRACT_DUPLICATE": "last",
    "ENV_CONTRACT_LITERAL": "${ENV_CONTRACT_PLAIN}", "ENV_CONTRACT_OVERRIDE": "file",
}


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


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve()
    fixture = ROOT / "tests/fixtures/env/portable.env"
    assert parse_env(fixture.read_text(encoding="utf-8")) == EXPECTED
    assert parse_env("export =ordinary\nexport KEY=exported\n") == {"export": "ordinary", "KEY": "exported"}
    for invalid in ["VALID=ok\ninvalid", "1BAD=no", "A='unterminated", "A='value' extra", "A=\0", "A= \t\nB=value", "A='bare\rreturn'", "export\tKEY=value"]:
        try:
            parse_env(invalid)
        except ValueError:
            pass
        else:
            raise AssertionError("malformed assignment accepted")
    target = {"ENV_CONTRACT_OVERRIDE": "process", "ENV_CONTRACT_EMPTY": ""}
    load_env(fixture, environment=target)
    assert target == dict(EXPECTED, ENV_CONTRACT_OVERRIDE="process")
    environment = {k: v for k, v in os.environ.items() if not k.startswith("ENV_CONTRACT_")}
    environment.pop("VJ_ENV_FILE", None)
    environment["ENV_CONTRACT_OVERRIDE"] = "process"
    environment["VJ_ARTIFACT_ROOT"] = str(binary.parent.parent)
    expected = dict(EXPECTED, ENV_CONTRACT_OVERRIDE="process")
    node = ("import {loadEnvFile} from 'node:process';"
            "loadEnvFile(process.argv[1]);"
            "console.log(JSON.stringify(Object.fromEntries(Object.entries(process.env)"
            ".filter(([k])=>k.startsWith('ENV_CONTRACT_')))));" )
    assert json.loads(checked(["node", "--input-type=module", "-e", node, str(fixture)], environment)) == expected
    package_node = node.replace("import {loadEnvFile} from 'node:process';loadEnvFile(process.argv[1]);",
        f"import {{loadPackageEnv}} from '{(ROOT / 'vjblog/scripts/env-file.mjs').as_uri()}';loadPackageEnv(process.cwd());")
    assert json.loads(checked(["node", "--input-type=module", "-e", package_node],
                             dict(environment, VJ_ENV_FILE=str(fixture)))) == expected
    manifest_probe = subprocess.run(
        ["node", str(ROOT / "vjblog/scripts/artifact-manifest.mjs")],
        cwd=ROOT / "vjblog",
        env=dict(environment, VJ_ENV_FILE=str(fixture),
                 VJBLOG_ARTIFACT_MANIFEST="from-shared-env.json"),
        capture_output=True, text=True, timeout=60,
    )
    assert manifest_probe.returncode != 0 and "from-shared-env.json" in manifest_probe.stderr
    empty_override = dict(environment, ENV_CONTRACT_OVERRIDE="")
    assert json.loads(checked(["node", "--input-type=module", "-e", node, str(fixture)], empty_override)) == dict(EXPECTED, ENV_CONTRACT_OVERRIDE="")
    python = ("import os,json;print(json.dumps({k:v for k,v in os.environ.items()"
              " if k.startswith('ENV_CONTRACT_')}))")
    launcher = ROOT / "scripts/env/run.py"
    assert json.loads(checked([sys.executable, str(launcher), "--env-file", str(fixture), "--",
                               sys.executable, "-c", python], environment)) == expected
    with tempfile.TemporaryDirectory(prefix="vj-env-contract-") as temporary:
        directory = Path(temporary)
        (directory / "vj.json").write_text('{"manifestVersion":1,"workspace":{"members":[]}}\n')
        env_path = directory / ".env"
        env_path.write_bytes(fixture.read_bytes())
        entry = directory / "envProbe.vj"
        output_lines = "\n".join(f'io.print(env.get("{key}"));' for key in EXPECTED)
        entry.write_text('import env from "std.env"\nimport io from "std.io"\n'
                         f'func main() -> int {{ io.print("env-contract-begin"); {output_lines} io.print("env-contract-end"); return 0; }}\n')
        wanted = "".join(value + "\n" for value in expected.values())
        actual = checked_vj([str(binary), "run", str(entry)], environment)
        assert actual == wanted, f"non-secret fixture output: {actual!r}; expected: {wanted!r}"
        assert checked_vj([str(binary), "run", "--env-file", str(fixture), str(entry)], environment) == wanted
        artifact = directory / ".vjbuild/envProbe"
        artifact.parent.mkdir()
        checked([str(binary), "build", str(entry), "--emit", "program", "-o", str(artifact)], environment)
        assert checked_vj([str(binary), "run", str(artifact)], environment) == wanted
        empty_override = dict(environment, ENV_CONTRACT_OVERRIDE="")
        assert checked_vj([str(binary), "run", str(entry)], empty_override) == "".join(
            ("" if key == "ENV_CONTRACT_OVERRIDE" else value) + "\n" for key, value in expected.items())
        env_path.write_text("VALID=ok\nBROKEN\n")
        invalid = subprocess.run([str(binary), "run", str(entry)], env=environment,
                                 capture_output=True, text=True, timeout=60)
        assert invalid.returncode != 0 and invalid.stdout == ""
        assert "line 2" in invalid.stderr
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
