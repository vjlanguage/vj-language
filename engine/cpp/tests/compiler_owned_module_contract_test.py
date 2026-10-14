"""Check compiler-owned wrapper admission through an ordinary C++ product."""
import argparse
import os
from pathlib import Path
import subprocess
import shutil
import tempfile


def run_case(binary, name, wrapper, source, expected_success, marker=None):
    with tempfile.TemporaryDirectory(prefix="vj-host-owner-") as directory:
        root = Path(directory)
        stdlib = root / "stdlib" / "std"
        shutil.copytree(Path(__file__).resolve().parents[2] / "stdlib" / "std", stdlib)
        (root / "vj.json").write_text('{"manifestVersion":1,"workspace":{"members":[]}}\n', encoding="utf-8")
        (stdlib / "ownerProbe.vj").write_text(wrapper, encoding="utf-8")
        entry = root / "entry.vj"
        entry.write_text(source, encoding="utf-8")
        environment = dict(os.environ, VJ_STDLIB_PATH=str(stdlib),
                           VJ_STDLIB_OWNER_DEBUG="1", VJ_INTRINSIC_OWNER_DEBUG="1",
                           VJ_DISABLE_INSTALLED_PACKAGES="1", VJ_RUN_USE_ADJACENT_ARTIFACT="0")
        for variable in ("VJ_STDLIB_SEMANTIC_PACK", "VJ_APPLICATION_SEMANTIC_PACK"):
            environment.pop(variable, None)
        result = subprocess.run([str(binary), "run", str(entry)], env=environment,
                                capture_output=True, text=True, timeout=60)
        if (result.returncode == 0) != expected_success:
            raise AssertionError(f"{name}: exit={result.returncode}\n"
                                 f"stdout={result.stdout}\nstderr={result.stderr}")
        if expected_success and marker is None and result.stdout.count("owner-ready\n") != 1:
            raise AssertionError(f"{name}: output mismatch: {result.stdout!r}")
        if not expected_success and "owner-ready" in result.stdout:
            raise AssertionError(f"{name}: rejected source produced an effect")
        if name == "exact" and "[VJ_STDLIB_OWNER_REJECT]" in result.stderr:
            raise AssertionError(f"{name}: exact wrapper lost direct owner\nstderr={result.stderr}")
        if marker and marker not in result.stderr:
            raise AssertionError(f"{name}: missing {marker}\nstderr={result.stderr}")
        print(f"{name}: passed")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve()
    imported = 'import { writeStdout as runtimeWrite } from "intrinsic.io"\n'
    entry = ('import { write } from "std.ownerProbe"\n'
             'func main() -> int { write("owner-ready\\n"); return 0; }\n')
    for name, declaration, expected in [
        ("exact", "export func write(text: string) -> void { runtimeWrite(text); }", True),
        ("wrongParameter", "export func write(text: int) -> void { runtimeWrite(text); }", False),
        ("wrongReturn", "export func write(text: string) -> int { runtimeWrite(text); }", False),
        ("partialInvalid", "export func write(text: string) -> void { runtimeWrite(text); }\n"
         "export func bad(text: int) -> void { runtimeWrite(text); }", False),
    ]:
        run_case(binary, name, imported + declaration + "\n", entry, expected)
    # A supported nullable widening changes the ABI and must retain its source body.
    run_case(binary, "optionalSourceReturn",
             'import { unixSeconds } from "intrinsic.clock"\n'
             'export func seconds() -> int? { return unixSeconds(); }\n',
             'import { seconds } from "std.ownerProbe"\n'
             'func main() -> int { let value: int? = seconds(); '
             'let normalized: int = value ?? 0; if (normalized >= 0) { return 0; } return 1; }\n',
             True, "signature-contract-mismatch")
    run_case(binary, "numericSourceConversion",
             'import { writeStdout as runtimeWrite } from "intrinsic.io"\n'
             'export func asFloat(value: int) -> float { return value; }\n',
             'import { asFloat } from "std.ownerProbe"\n'
             'import { writeStdout as runtimeWrite } from "intrinsic.io"\n'
             'func main() -> int { let value: float = asFloat(1); '
             'if (value > 0.5) { runtimeWrite("owner-ready\\n"); return 0; } return 1; }\n',
             True)


if __name__ == "__main__":
    main()
