import argparse
import json
import os
import subprocess
import tempfile
from pathlib import Path

ANY_CASES = {
    "integer": Path(__file__).with_name("templateAny.vj").read_text(),
    "boolean": 'func main() -> int { let v: any = true; if `${v}` != "true" { return 1; } return 0; }',
    "float": 'func main() -> int { let v: any = -1.25; if `${v}` != "-1.25" { return 1; } return 0; }',
    "string": 'func main() -> int { let v: any = "hello"; if `${v}` != "hello" { return 1; } return 0; }',
    "null": 'func main() -> int { let v: any = null; if `${v}` != "null" { return 1; } return 0; }',
    "array": 'func main() -> int { let v: any = [1, 2]; if `${v}` != "1,2" { return 1; } return 0; }',
    "bytes": 'import bytes from "std.bytes"; func main() -> int { let v: any = bytes.fromString("abc"); if `${v}` != "[bytes 3]" { return 1; } return 0; }',
    "struct": 'struct Point { x: int } func main() -> int { let v: any = Point { x: 1 }; if `${v}` != "[object Object]" { return 1; } return 0; }',
    "enum": 'enum Colour { Red, Blue } func main() -> int { let v: any = Colour::Red; if `${v}` != "[enum]" { return 1; } return 0; }',
    "payload_enum": 'enum Answer { Empty, Number(int) } func main() -> int { let v: any = Answer::Number(7); if `${v}` != "[enum]" { return 1; } return 0; }',
    "enum_return": 'enum X { A, B } func pick() -> any { return X::B; } func main() -> int { if `${pick()}` != "[enum]" { return 1; } return 0; }',
    "parameter": 'func show(v: any) -> string { return `${v}`; } func main() -> int { if show(3) != "3" || show("hello") != "hello" { return 1; } return 0; }',
    "return": 'func identity(v: any) -> any { return v; } func main() -> int { let v = identity(3); if `${v}` != "3" { return 1; } return 0; }',
    "forward_any": 'func identity(v: any) -> any { return v; } func main() -> int { let original: any = "kept"; let result = identity(original); if `${result}` != "kept" { return 1; } return 0; }',
    "mixed_arguments": 'func show(v: any) -> string { return `${v}`; } func main() -> int { let a: any = 1; let b: any = "x"; if show(a) != "1" || show(b) != "x" { return 1; } return 0; }',
    "array_of_any": 'func main() -> int { let a: [any] = [1, "hello"]; if `${a[0]} ${a[1]}` != "1 hello" { return 1; } return 0; }',
    "array_boxed_in_any": 'func main() -> int { let a: [any] = [1, "hello"]; let v: any = a; if `${v}` != "1,hello" { return 1; } return 0; }',
    "field_of_any": 'struct Box { value: any } func main() -> int { let b = Box { value: 3 }; if `${b.value}` != "3" { return 1; } return 0; }',
    "nested_field_any": 'struct Box { value: any } func main() -> int { let b = Box { value: "hi" }; let v: any = b.value; if `${v}` != "hi" { return 1; } return 0; }',
    "array_value_semantics": 'func main() -> int { let mut a = [1]; let v: any = a; a[0] = 2; if `${v}` != "1" { return 1; } return 0; }',
    "reassignment": 'func main() -> int { let mut v: any = 3; if `${v}` != "3" { return 1; } v = "text"; if `${v}` != "text" { return 2; } return 0; }',
    "callable": 'func inc(n: int) -> int { return n + 1; } func main() -> int { let v: any = inc; if `${v}` != "[function]" || (v as func(int) -> int)(2) != 3 { return 1; } return 0; }',
    "boxed_closure": 'func main() -> int { let offset = 2; let f: func(int) -> int = (v: int) => v + offset; let x: any = f; if `${x}` != "[function]" { return 1; } return 0; }',
    "callable_and_scalar": 'func inc(n: int) -> int { return n + 1; } func main() -> int { let mut v: any = inc; if `${v}` != "[function]" { return 1; } v = 3; if `${v}` != "3" { return 2; } return 0; }',
    "closure": 'func main() -> int { let v: any = "kept"; let read: func() -> string = () => `${v}`; if read() != "kept" { return 1; } return 0; }',
    "await": 'import clock from "std.clock"; async func main() -> int { let v: any = "kept"; await clock.sleep(1); if `${v}` != "kept" { return 1; } return 0; }',
    "task": 'async func f() -> int { return 1; } async func main() -> int { let task: any = f(); if `${task}` != "[task]" { return 1; } return 0; }',
    "await_array": 'import clock from "std.clock"; async func main() -> int { let a: [any] = [1, "ok"]; await clock.sleep(1); if `${a[0]} ${a[1]}` != "1 ok" { return 1; } return 0; }',
    "optional_in_any": 'func main() -> int { let a: int? = null; let b: any = a; if `${b}` != "null" { return 1; } return 0; }',
    "present_optional_in_any": 'func main() -> int { let a: int? = 7; let b: any = a; if `${b}` != "7" { return 1; } return 0; }',
}


def run(command, env=None):
    return subprocess.run(command, capture_output=True, text=True, check=False, env=env)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--engine", choices=("cpp", "rust"), required=True)
    parser.add_argument("--vj", type=Path, required=True)
    parser.add_argument("--any", action="store_true", help="also test interpolation of an any value")
    parser.add_argument("--gc", action="store_true", help="verify C++ Any survives an observed collection")
    args = parser.parse_args()
    executable = str(args.vj.resolve())
    fixture = Path(__file__).with_name("templateStrings.vj").read_text()

    with tempfile.TemporaryDirectory(prefix="vj-template-strings-") as directory:
        root = Path(directory)
        entry = root / "main.vj"
        (root / "vj.json").write_text(json.dumps({
            "manifestVersion": 1,
            "name": "template-strings-test",
            "version": "1.0.0",
            "entry": "main.vj",
            "exports": {".": "main.vj"},
        }))
        entry.write_text(fixture)
        result = run([executable, "run", str(entry)])
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert result.stdout == "template strings ok\n", result.stdout

        if args.engine == "cpp":
            package = root / "main.vjp"
            built = run([executable, "build", str(entry), "--emit", "program", "-o", str(package)])
            assert built.returncode == 0, (built.stdout, built.stderr)
            result = run([executable, "run", str(package)])
            assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
            assert result.stdout == "template strings ok\n", result.stdout

            entry.write_text('''import bytes from "std.bytes"
func main() -> int {
    let present: [int]? = [1, 2]
    let missing: [int]? = null
    let data: Bytes? = bytes.fromString("ab")
    let name = "VJ"
    if `${present}` != "1,2" || `${missing}` != "null" || `${data}` != "[bytes 2]" { return 1 }
    if "\\1 ${3}" != "1 3" || "\\x41 ${3}" != "x41 3" || "\\u0041 ${3}" != "A 3" { return 2 }
    if "${name}\\1" != "VJ1" || "\\01 ${name}" != ("\\01" + " VJ") { return 3 }
    if "\\b\\f\\v ${name}" != ("\\b\\f\\v" + " VJ") || "\\u12xz ${name}" != ("\\u12xz" + " VJ") { return 4 }
    return 0
}
''')
            result = run([executable, "run", str(entry)])
            assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
            built = run([executable, "build", str(entry), "--emit", "program", "-o", str(package)])
            assert built.returncode == 0, (built.stdout, built.stderr)
            result = run([executable, "run", str(package)])
            assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)

        for source in (
            "func main() -> int { let x = `open",
            "func main() -> int { let x = `${1` }",
            r"func main() -> int { let x = `\u12xz`; return 0; }",
            r"func main() -> int { let x = `\u{110000}`; return 0; }",
            r"func main() -> int { let x = `\xG0`; return 0; }",
            r"func main() -> int { let x = `\u{}`; return 0; }",
            r"func main() -> int { let x = `\uD800`; return 0; }",
            r"func main() -> int { let x = `\uD83D\u0041`; return 0; }",
            r"func main() -> int { let x = `\1`; return 0; }",
            r"func main() -> int { let x = `\8`; return 0; }",
            r"func main() -> int { let x = `\01`; return 0; }",
        ):
            entry.write_text(source)
            result = run([executable, "run", str(entry)])
            assert result.returncode != 0, (source, result.stdout, result.stderr)
            assert result.stderr, source

        if args.engine == "cpp":
            for source in (
                r"func main() -> int { let x = `abc\u12xz`; return 0; }",
                r"func main() -> int { let x = `abc${1}def\u12xz`; return 0; }",
                "func main() -> int {\n let x = `first\nsecond\\u12xz`; return 0; }",
            ):
                entry.write_text(source)
                result = run([executable, "run", str(entry)])
                offset = source.index("\\u12xz")
                line = source.count("\n", 0, offset) + 1
                column = offset - source.rfind("\n", 0, offset)
                assert result.returncode != 0 and f":{line}:{column}:" in result.stderr, (source, result.stderr)

        for source in (
            r"func main() -> int { let x = `\0`; return 0; }",
            r"func main() -> int { let x = `\q`; return 0; }",
        ):
            entry.write_text(source)
            result = run([executable, "run", str(entry)])
            assert result.returncode == 0, (source, result.stdout, result.stderr)

        if args.any:
            failures = []
            for name, source in ANY_CASES.items():
                entry.write_text(source)
                result = run([executable, "run", str(entry)])
                if result.returncode != 0:
                    failures.append((name, result.returncode, result.stdout, result.stderr))
                    continue
                if args.engine == "cpp":
                    built = run([executable, "build", str(entry), "--emit", "program", "-o", str(package)])
                    if built.returncode != 0:
                        failures.append((f"{name}:build", built.returncode, built.stdout, built.stderr))
                        continue
                    packaged = run([executable, "run", str(package)])
                    if packaged.returncode != 0:
                        failures.append((f"{name}:package", packaged.returncode, packaged.stdout, packaged.stderr))
            assert not failures, failures
            if args.engine == "cpp":
                entry.write_text('''func main() -> int {
    let value: any = 3
    let callback: func(int) -> int = value as func(int) -> int
    return callback(1)
}
''')
                result = run([executable, "run", str(entry)])
                assert result.returncode != 0 and "Any cast target differs from its dynamic type" in result.stderr, (result.stdout, result.stderr)

        if args.gc:
            if args.engine != "cpp":
                parser.error("--gc requires --engine cpp")
            gc_cases = (
                '''func main() -> int {
    let v: any = [1, 2, 3]
    mut i = 0
    while i < 200000 { let trash = `item ${i}`; i = i + 1; }
    if `${v}` != "1,2,3" { return 1; }
    return 0
}
''',
                '''func make() -> any { return `keep${1}`; }
func main() -> int {
    let v = make()
    mut i = 0
    while i < 200000 { let trash = `item ${i}`; i = i + 1; }
    if `${v}` != "keep1" { return 1; }
    return 0
}
''',
                '''async func work() -> int { return 7; }
async func main() -> int {
    let value: any = work()
    mut i = 0
    while i < 200000 { let trash = `item ${i}`; i = i + 1; }
    if `${value}` != "[task]" { return 1; }
    return 0
}
''',
                '''func main() -> int {
    let offset = 2
    let callback: func(int) -> int = (value: int) => value + offset
    let boxed: any = callback
    mut i = 0
    while i < 200000 { let trash = `item ${i}`; i = i + 1; }
    if `${boxed}` != "[function]" || (boxed as func(int) -> int)(1) != 3 { return 1; }
    return 0
}
''',
            )
            for index, source in enumerate(gc_cases):
                entry.write_text(source)
                trace = root / f"gc-{index}.trace"
                env = os.environ.copy()
                env["VJ_STARTUP_TRACE_FILE"] = str(trace)
                result = run([executable, "run", str(entry)], env=env)
                assert result.returncode == 0, (index, result.stdout, result.stderr)
                assert trace.exists() and "cpp.component-gc.collect.complete" in trace.read_text(), (index, "no collection observed")
                built = run([executable, "build", str(entry), "--emit", "program", "-o", str(package)])
                assert built.returncode == 0, (index, built.stdout, built.stderr)
                trace = root / f"gc-package-{index}.trace"
                env["VJ_STARTUP_TRACE_FILE"] = str(trace)
                result = run([executable, "run", str(package)], env=env)
                assert result.returncode == 0, (index, result.stdout, result.stderr)
                assert trace.exists() and "cpp.component-gc.collect.complete" in trace.read_text(), (index, "no package collection observed")

    print(f"{args.engine} template string integration passed")


if __name__ == "__main__":
    main()
