#!/usr/bin/env python3
"""Guard the run-cache directory owner against non-recursive creation."""

from pathlib import Path


SOURCE = Path("src/main.cpp")


def check(source: str) -> None:
    required = (
        "#include <filesystem>",
        "bool run_ensure_dir(const char* path)",
        "std::filesystem::create_directories(path, error)",
    )
    missing = [needle for needle in required if needle not in source]
    if missing:
        raise SystemExit("run-cache directory contract missing: " + ", ".join(missing))
    if "return MKDIR_IF_NEEDED(path) == 0;" in source:
        raise SystemExit("run-cache directory contract regressed to single-level mkdir")


def main() -> None:
    source = SOURCE.read_text(encoding="utf-8")
    check(source)
    mutated = source.replace(
        "std::filesystem::create_directories(path, error)",
        "MKDIR_IF_NEEDED(path)",
        1,
    )
    try:
        check(mutated)
    except SystemExit:
        print("PASS: positive recursive run-cache contract")
    else:
        raise SystemExit("negative mutation was not rejected")


if __name__ == "__main__":
    main()
