"""Compare extended query/form parsing and typed query callbacks against Express over TCP."""
import argparse
import json
import os
from pathlib import Path
import subprocess

from check_request import request, server


MERGES = [
    ("sparse array compaction", "a[3]=third&a[1]=first"),
    ("sparse array before unindexed duplicate", "a[5]=high&a[]=one&a[]=two"),
    ("unindexed duplicate before sparse array", "a[]=one&a[]=two&a[5]=high"),
    ("mixed collisions append at the current end", "a[0]=indexed&a[]=first&a[]=second&a[]=third"),
    ("nested mixed collisions", "a[b][0]=indexed&a[b][]=first&a[b][]=second"),
    ("repeated indexed key forms an array at that index", "a[3]=one&a[3]=two&a[]=three"),
    ("mixed object and array", "a[0]=first&a[b]=named"),
    ("mixed array of objects", "a[][name]=Ada&a[][role]=admin&a[4][name]=Grace"),
    ("nested array merge", "a[0][0]=indexed&a[0][]=one&a[0][]=two"),
    ("conflicting scalar appends after existing numeric keys", "a[z]=o&a=p&a[y]=q&a[2]=keep&[a]=r"),
    ("object before scalar", "a[b]=b&a=x"),
    ("scalar before object", "a=x&a[b]=b"),
    ("duplicate scalar merged with nested values", "a=x&a[b]=b&a=y"),
    ("noncanonical indices remain object keys", "a[0]=zero&a[01]=leading&a[-1]=negative"),
    ("prototype-named properties", "constructor[prototype][name]=Ada&toString=literal&a[__proto__][x]=ignored"),
    ("overflow source after scalar shifts indices", "a=x&a[105]=wide"),
    ("overflow left appends scalar at next index", "a[105]=wide&a=x"),
    ("overflow left survives a named property merge", "a[105]=wide&a[b]=named&a=x"),
    ("overflow duplicate at unindexed key", "&".join(f"a[]={index}" for index in range(21))),
]
CASES = []
for name, input_text in MERGES:
    CASES.append((f"query {name}", "GET", "/extended/?" + input_text, {}, None))
    CASES.append((f"form {name}", "POST", "/form",
                  {"Content-Type": "application/x-www-form-urlencoded"}, input_text))
CASES += [
    ("extended query depth tail", "GET", "/extended/?a[b][c][d][e][f][g][h]=tail", {}, None),
    ("extended sparse merge counts present elements", "GET", "/extended/?a[19]=x&a=y", {}, None),
    ("extended sparse concatenation overflows at the index limit", "GET", "/extended/?a=y&a[19]=x", {}, None),
    ("extended query index limit", "GET", "/extended/?a[19]=last&a[20]=overflow&a=x", {}, None),
    ("typed callback receives an empty query string", "GET", "/custom/", {}, None),
    ("typed object receives raw string", "GET", "/custom/?name=Ada+Lovelace&tag=%5Bx%5D", {}, None),
    ("typed array result", "GET", "/custom/?array", {}, None),
    ("typed string result", "GET", "/custom/?string", {}, None),
    ("typed number result", "GET", "/custom/?number", {}, None),
    ("typed boolean result", "GET", "/custom/?boolean", {}, None),
    ("typed null result", "GET", "/custom/?null", {}, None),
    ("pairs retain simple projection under typed callback", "GET", "/custom/pairs?tag=a&x=hello+world&tag=b", {}, None),
    ("mounted app defaults to simple query parsing", "GET", "/custom/child/?a[b]=x", {}, None),
    ("setting resets the typed callback", "GET", "/reset/?a[b]=x", {}, None),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("--node-path", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--program", action="store_true")
    args = parser.parse_args()
    args.evidence.mkdir(parents=True, exist_ok=False)
    environment = dict(os.environ, NODE_PATH=str(args.node_path.resolve()))
    resolve_versions = """const { createRequire } = require('node:module');
        const resolve = createRequire(require.resolve('express'));
        console.log(JSON.stringify({ express: resolve('express/package.json').version,
                                    qs: resolve('qs/package.json').version }));"""
    versions = json.loads(subprocess.check_output(["node", "-e", resolve_versions], env=environment))
    assert versions == {"express": "5.3.0", "qs": "6.17.1"}, versions
    runtime = str(args.runtime.resolve())
    entry = Path(__file__).with_name("extendedQueryService.vj").resolve()
    record = {"versions": versions, "runtime": runtime, "program": args.program, "cases": [], "passed": False}
    try:
        if args.program:
            program = args.evidence.resolve() / "extendedQueryService.vjp"
            build = subprocess.run([runtime, "build", "--no-env", str(entry), "--emit", "program", "-o", str(program)],
                                   env=environment, capture_output=True, text=True, timeout=30)
            (args.evidence / "build.log").write_text(build.stdout + build.stderr)
            assert build.returncode == 0, build.stderr
            entry = program
        oracle = Path(__file__).with_name("extendedQueryReference.cjs").resolve()
        record["command"] = [runtime, "run", "--no-env", str(entry)]
        with server(["node", str(oracle)], environment, args.evidence / "express.log") as expected_port:
            with server(record["command"], environment, args.evidence / "server.log") as actual_port:
                for name, method, path, headers, body in CASES:
                    expected = request(expected_port, method, path, headers, body)
                    actual = request(actual_port, method, path, headers, body)
                    record["cases"].append({"name": name, "expected": expected, "actual": actual, "passed": actual == expected})
        mismatches = [case for case in record["cases"] if not case["passed"]]
        assert not mismatches, json.dumps(mismatches, indent=2)
        record["passed"] = True
    finally:
        (args.evidence / "results.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"{len(CASES)} Express {versions['express']} extended query/form cases passed over TCP")


if __name__ == "__main__":
    main()
