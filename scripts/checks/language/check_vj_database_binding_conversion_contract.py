#!/usr/bin/env python3
"""Check the bounded LT-014.3 database binding/conversion contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-database-binding-conversion-contract-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-014.3",
        "execParams",
        "queryParams",
        "positional `?`",
        "VJ array",
        "null",
        "string",
        "int",
        "float",
        "bool",
        "SQL NULL",
        "resultFree",
        "next(result)",
        "getStr",
        "getInt",
        "0-based",
        "NULL→empty-string",
        "bind_array_params",
        "native_db_bind_array_params",
        "testDbExecParamsArrayContract.vj",
        "VJLANG-LT-014.2",
        "VJLANG-LT-014.4",
        "VJLANG-LT-014.5",
        "JSON-encoding",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: database binding/conversion contract is missing: {phrase}")
        return 1

    if "| VJ value | Bound SQL value |" not in text:
        print("ERROR: bind conversion table missing")
        return 1
    if "| `getStr(result, col)` |" not in text:
        print("ERROR: getter conversion table missing")
        return 1

    print("VJ database binding: positional array params and admitted conversions recorded")
    print("VJ database binding: result lifetime across next/getters/resultFree recorded")
    print("VJ database binding: NULL collapse and deferred typed getters recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
