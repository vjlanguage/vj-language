#!/usr/bin/env python3
"""Lock the B02 transport registry to the existing owner-scoped libuv realm."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
REALM = ROOT / "src/stdlib/task_libuv.cpp"
TRANSPORT = ROOT / "src/vm/net_backend_libuv_transport.cpp"
BUILD = ROOT / "build/compiler_core.zig"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    realm = REALM.read_text(encoding="utf-8")
    transport = TRANSPORT.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")

    for forbidden, label in (
        ("uv_loop_t loop", "second owned transport loop"),
        ("uv_loop_init", "second loop initialization"),
        ("::socket(", "POSIX socket bypass"),
        ("std::unique_ptr<TransportRealm>", "unleased transport registry"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("std::unordered_map<void*, VjTaskUvRealmResourceShutdownFn> resources",
         "realm resource registry"),
        ("realm->resources.emplace(resource, shutdown_fn).second",
         "unique resource admission"),
        ("realm->resources.clear();", "shutdown admission removal"),
        ("shutdown_fn(resource);", "owner shutdown callback"),
    ):
        require(realm, snippet, label)

    for snippet, label in (
        ("using TransportRealmRef = std::shared_ptr<TransportRealm>;",
         "leased transport registry"),
        ("vj_task_uv_register_realm_resource(realm.get(), shutdown_transport_realm)",
         "shared task realm attachment"),
        ("vj_task_uv_has_open_owner_realm()", "owner and phase gate"),
        ("transport_realms().erase(it);", "shutdown registry removal"),
    ):
        require(transport, snippet, label)

    if build.count('b.path("src/vm/net_backend_libuv_transport.cpp")') != 3:
        raise AssertionError("transport registry must be wired to runtime, tests, and native link")

    for snippet, label in (
        ("VM owner attaches transport to task realm", "VM positive assertion"),
        ("duplicate VM resource registration fails", "VM duplicate negative"),
        ("non-owner VM thread cannot attach or access registry", "VM negative assertion"),
        ("native host attaches to its task realm", "native positive assertion"),
        ("duplicate native resource registration fails", "native duplicate negative"),
        ("closing native realm rejects transport admission", "native negative assertion"),
        ("VM and native resources close exactly once", "exactly-once shutdown assertion"),
        ("--libuv-transport-registry", "focused test entry point"),
    ):
        require(test, snippet, label)

    print("PASS: libuv transport registry shares the task realm and owner lifecycle")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
