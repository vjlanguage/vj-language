#!/usr/bin/env python3
"""Verify native regex engine entrypoints do not duplicate the public VM ABI."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
NFA = ROOT / "src/stdlib/regex_nfa_interop.cpp"
NATIVE = ROOT / "src/runtime/vj_native_regex.cpp"


def main() -> int:
    nfa = NFA.read_text(encoding="utf-8")
    native = NATIVE.read_text(encoding="utf-8")
    required = (
        "#define vj_regex_compile vj_regex_engine_compile",
        "#define vj_regex_error vj_regex_engine_error",
        "VjRegex* vj_regex_engine_compile",
        "VjRegex* regex = vj_regex_engine_compile",
    )
    if not all(item in nfa + native for item in required):
        raise SystemExit("FAIL: native regex engine owner contract is incomplete")
    mutated = nfa.replace("#define vj_regex_compile vj_regex_engine_compile", "#define vj_regex_compile", 1)
    if all(item in mutated + native for item in required):
        raise SystemExit("FAIL: public regex compile mutation was accepted")
    print("VJ native regex engine ownership: public-entrypoint negative PASS")
    print("VJ native regex engine ownership: internal-entrypoint positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
