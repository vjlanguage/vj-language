#!/usr/bin/env python3
"""Verify B04 public HTTP server ABI ownership and libhv-server removal."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
FACADE = ROOT / "src/vm/net_backend_libuv_http_facade.cpp"
INTEROP = ROOT / "src/vm/net_backend_libuv_interop.cpp"
DEPENDENCIES = ROOT / "build/dependencies.zig"
TASK = ROOT / "src/stdlib/task_libuv.cpp"
SEMANTIC_PACK = ROOT / "src/module/module_semantic_pack.cpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    facade = FACADE.read_text(encoding="utf-8")
    interop = INTEROP.read_text(encoding="utf-8")
    dependencies = DEPENDENCIES.read_text(encoding="utf-8")
    task = TASK.read_text(encoding="utf-8")
    semantic_pack = SEMANTIC_PACK.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    start = test.index("static void test_libuv_http_server_public_facade")
    focused = test[start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", start)]

    for forbidden, label in (("libhv", "libhv dependency"),
                             ("hv::", "libhv type"),
                             ("uv_run(", "nested loop bypass")):
        if forbidden in facade:
            raise AssertionError(f"forbidden {label} in facade: {forbidden}")
    for forbidden, label in (
        ("vj::net::libhv::vj_backend_http", "legacy libhv client route"),
        ("requests::", "legacy vendor client route"),
    ):
        if forbidden in interop:
            raise AssertionError(f"forbidden {label} in interop: {forbidden}")
    for snippet, label in (
        ("server_poll_impl", "poll facade"),
        ("server_set_request_callback_impl", "callback facade"),
        ("server_reply_request_impl", "request reply facade"),
        ("server_stop_impl", "stop facade"),
        ("VJ_PENDING_REQUEST_ABI_VERSION", "stable request ABI"),
        ("vj_task_uv_run_once_for(timeout_ms)", "bounded owner wait"),
    ):
        require(facade, snippet, label)
    for snippet, label in (
        ("libuv_http::listen_impl", "libuv listen selection"),
        ("libuv_http::server_poll_impl", "libuv poll selection"),
        ("libuv_http::server_reply_impl", "libuv reply selection"),
        ("libuv_http::server_stop_impl", "libuv stop selection"),
        ("execute_libuv_http_request", "libuv client selection"),
    ):
        require(interop, snippet, label)
    for forbidden in (
        "src/vm/net_backend_libhv.cpp",
        "src/vendor/libhv/http/server/HttpServer.cpp",
        "src/vendor/libhv/http/server/HttpService.cpp",
        "src/vendor/libhv/http/server/HttpHandler.cpp",
        "src/vendor/libhv/http/server/HttpResponseWriter.cpp",
    ):
        if forbidden in dependencies:
            raise AssertionError(f"libhv HTTP server remains in target: {forbidden}")
    for snippet, label in (
        ("vj_task_uv_run_once_for_impl", "bounded loop API"),
        ("BoundedRunTimerRecord", "owned timeout handle"),
        ("register_handle(realm.get()", "central handle registration"),
        ("close_handle_once(realm.get()", "central handle close"),
    ):
        require(task, snippet, label)
    for snippet, label in (
        ("AST_TYPE_APPLIED", "applied return reconstruction"),
        ("type->as.structure.applied_args", "struct generic arguments"),
        ("type->as.interface_type.applied_args", "interface generic arguments"),
    ):
        require(semantic_pack, snippet, label)
    for snippet, label in (
        ("two concurrent real requests reach the listener", "concurrent requests"),
        ("delayed owner reply writes no early bytes", "delayed reply"),
        ("delayed replies are admitted exactly once", "duplicate reply negative"),
        ("callback dispatch and reply stay on owner thread", "owner callback"),
        ("stop-race client leaves an active partial request", "stop race"),
        ("VM destruction removes public server records", "VM shutdown"),
        ("native cleanup leaves no public server records", "native shutdown"),
        ("unsupported listen scheme fails closed", "invalid scheme negative"),
    ):
        require(focused, snippet, label)
    require(build, 'run_libuv_http_server_facade.addArg("--libuv-http-server-facade")',
            "focused build target")
    print("PASS: public HTTP server ABI is libuv-owned and libhv-server-free")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
