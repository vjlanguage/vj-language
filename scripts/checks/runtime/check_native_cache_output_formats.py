#!/usr/bin/env python3
"""Exercise one native cache across object, assembly, IR, bitcode and linking."""

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]


def validate(kind: str, data: bytes) -> None:
    if kind == "obj":
        valid = data.startswith((b"\x7fELF", b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf"))
    elif kind == "llvm-bc":
        valid = data.startswith((b"BC\xc0\xde", b"\xde\xc0\x17\x0b"))
    elif kind == "llvm-ir":
        valid = b"define" in data and b"@main(" in data and b"target triple" in data
    else:
        valid = b"main:" in data and (b".text" in data or b".section" in data)
    if not valid:
        raise RuntimeError(f"Wrong {kind} format: prefix={data[:40]!r}")


def main() -> None:
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]).resolve() / "bin/vj"
    with tempfile.TemporaryDirectory(prefix="vj-cache-format-") as directory:
        root = Path(directory)
        source = root / "cacheFormat.vj"
        source.write_text("func main() -> int { return 0; }\n")
        env = dict(os.environ, VJ_CACHE=str(root / "cache"), VJ_NATIVE_PIPELINE_TRACE="1",
                   VJ_NATIVE_FEEDBACK="0")
        env.pop("VJ_NATIVE_PIPELINE_TRACE_FILE", None)

        def build(kind: str, name: str) -> tuple[bytes, str]:
            output = root / name
            result = subprocess.run(
                [str(binary), "build", str(source), "--emit", kind, "--opt", "0", "-o", str(output)],
                cwd=ROOT, env=env, capture_output=True, text=True, timeout=180,
            )
            if result.returncode:
                raise RuntimeError(f"{kind} build failed: {result.stdout}\n{result.stderr}")
            return output.read_bytes(), result.stdout + result.stderr

        originals = {}
        for kind in ("obj", "llvm-ir", "asm", "llvm-bc"):
            data, _ = build(kind, "cold." + kind)
            validate(kind, data)
            originals[kind] = data
        # Reverse order forces every read to cross another format's cache writes.
        for kind in reversed(originals):
            data, trace = build(kind, "warm." + kind)
            validate(kind, data)
            if data != originals[kind] or "llvm.translate: begin" in trace:
                raise RuntimeError(f"{kind} did not reuse its exact cached emission:\n{trace}")
        _, link_trace = build("exe", "application")
        if "llvm.translate: begin" not in link_trace:
            raise RuntimeError("Executable emission reused an inspection-only object")
        result = subprocess.run([str(root / "application")], timeout=15)
        if result.returncode:
            raise RuntimeError("Executable linked after mixed cache writes failed")
        for kind in originals:
            data, _ = build(kind, "after-link." + kind)
            validate(kind, data)
            if data != originals[kind]:
                raise RuntimeError(f"Linking polluted the {kind} cache")
    print("Native cache output formats: PASS (four formats, warm reuse, link, post-link reuse)")


if __name__ == "__main__":
    main()
