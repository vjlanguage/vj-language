#!/usr/bin/env python3
"""Verify the public JSON ABI crosses the Windows runtime DLL boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/json.hpp"
DECLARATIONS = (
    "VJ_API VjJsonResult vj_json_parse(",
    "VJ_API VjJsonValue* vj_json_object(",
    "VJ_API bool vj_json_object_set(",
    "VJ_API VjJsonValue* vj_json_object_get(",
    "VJ_API char* vj_json_stringify(",
    "VJ_API bool vj_json_is_object(",
    "VJ_API const char* vj_json_get_string(",
    "VJ_API void vj_json_free(",
    "VJ_API VjJsonValue* vj_json_clone(",
)


def validate(header: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported JSON declaration: {declaration}")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    validate(header)
    mutation = header.replace(DECLARATIONS[0], DECLARATIONS[0].removeprefix("VJ_API "), 1)
    try:
        validate(mutation)
    except ValueError:
        print("VJ Windows JSON facade: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a JSON facade without VJ_API")
    print("VJ Windows JSON facade: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
