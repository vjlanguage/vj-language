#!/usr/bin/env python3
"""Verify that libuv realm lookup returns a lifetime lease across shutdown."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/stdlib/task_libuv.cpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")

    for forbidden, label in (
        ("std::unordered_map<VjVM*, std::unique_ptr<UvRealm>>", "unique registry ownership"),
        ("UvRealm* find_realm(", "unleased lookup result"),
        ("UvRealm* ensure_realm(", "unleased creation result"),
    ):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("using UvRealmRef = std::shared_ptr<UvRealm>;", "realm lease type"),
        ("UvRealmRef find_realm(VjVM* owner_vm)", "leased registry lookup"),
        ("UvRealmRef const realm = active_or_current_realm(false, false);",
         "wakeup lease"),
        ("erase_realm(vm, realm.get());", "erase after owner-held lease"),
        ("uv_wakeup_lease_hook().load", "deterministic race barrier"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("VM worker holds a realm lifetime lease", "VM positive race assertion"),
        ("leased VM wakeup observes Closed and fails safely", "VM negative race assertion"),
        ("native worker holds a realm lifetime lease", "native positive race assertion"),
        ("leased native wakeup observes Closed and fails safely",
         "native negative race assertion"),
        ("--libuv-shutdown-race", "focused race entry point"),
    ):
        require(test, snippet, label)

    print("PASS: libuv realm lookup is leased across wakeup/shutdown races")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
