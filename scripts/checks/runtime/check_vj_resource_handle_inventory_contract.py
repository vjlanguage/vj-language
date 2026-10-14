#!/usr/bin/env python3
"""Check the P3-02 externally-owned resource handle inventory."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-resource-handle-inventory-contract-2026-08-31.md"
LEGACY_INVENTORY = ROOT / "docs/plan/vj-language-resource-handle-inventory-2026-07-30.md"


SOURCE_ANCHORS: dict[str, tuple[tuple[str, str], ...]] = {
    "filesystem": (
        ("include/vj/value.hpp", "struct VjFileObject"),
        ("src/runtime/vj_native_fs.cpp", "struct NativeFsHandleRecord"),
        ("src/runtime/vj_native_fs.cpp", "fs_handle_cleanup_impl"),
    ),
    "socket": (
        ("include/vj/value.hpp", "struct VjSocketObject"),
        ("src/runtime/vj_native_socket.cpp", "struct NativeSocketRecord"),
        ("src/runtime/vj_native_socket.cpp", "native_socket_close_impl"),
    ),
    "network": (
        ("src/runtime/vj_native_net.cpp", "native_net_server_stop_impl"),
        ("src/runtime/vj_native_net.cpp", "native_net_tcp_close_impl"),
    ),
    "process": (
        ("include/vj/value.hpp", "struct VjProcessObject"),
        ("src/runtime/vj_native_process.cpp", "struct NativeProcessRecord"),
        ("src/runtime/vj_native_process.cpp", "process_close_impl"),
    ),
    "database": (
        ("include/vj/db.hpp", "struct VjDbConnection"),
        ("include/vj/db.hpp", "struct VjDbResult"),
        ("src/vm/vm_stdlib_db.cpp", "static VjDbConnection* g_db_conns"),
        ("src/runtime/vj_native_db.cpp", "native_db_cleanup_impl"),
    ),
    "ffi": (
        ("include/vj/ffi.hpp", "struct FFILibrary"),
        ("include/vj/ffi.hpp", "struct FFIFunction"),
        ("src/runtime/ffi_interop.cpp", "ffi_library_close"),
    ),
    "async": (
        ("include/vj/async.hpp", "struct VjFuture"),
        ("include/vj/async.hpp", "struct VjAsyncExecutor"),
        ("include/vj/runtime/vj_native_task_runtime_impl.hpp", "struct VjNativeTaskRecord"),
        ("src/runtime/vj_native_task.cpp", "native_task_runtime_cleanup_impl"),
    ),
    "event-loop": (
        ("src/vm/vm_stdlib_event_loop.cpp", "using OwnedEnqueueFn"),
    ),
    "workers": (
        ("src/compiler/compiler_worker.cpp", "struct WorkerHandle"),
        ("src/compiler/compiler_worker.cpp", "vj_compiler_worker_pool_destroy"),
    ),
    "watcher": (
        ("src/runtime/hot_reload.cpp", "struct VjFileWatcher"),
        ("src/runtime/hot_reload_interop.cpp", "vj_file_watcher_destroy"),
    ),
    "debug-server": (
        ("include/vj/debug_server.hpp", "struct VjDebugServer"),
        ("src/debug/debug_server.cpp", "VJ_CLOSESOCKET"),
    ),
}


REQUIRED_ROWS = (
    "| File and directory handles |",
    "| VM sockets |",
    "| Native HTTP/TCP server resources |",
    "| Child processes and channels |",
    "| Database connection, statement, result, and pool handles |",
    "| FFI context, library, function, type, and signature objects |",
    "| Async futures, promises, tasks, and executors |",
    "| Event-loop callbacks |",
    "| Compiler workers |",
    "| File watcher and hot-reload state |",
    "| Debug server streams and sockets |",
)


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    errors: list[str] = []

    for row in REQUIRED_ROWS:
        if row not in text:
            errors.append(f"missing inventory row: {row}")
    for phrase in (
        "## Inventory",
        "## Boundary exclusions",
        "GCObject*",
        "Startup images and snapshots contain no live",
        "Vendor and `third_party` implementations are outside",
        "positive and negative VM/native or C++ boundary tests",
        "P3-02 children still",
    ):
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    if not LEGACY_INVENTORY.is_file():
        errors.append("legacy public VJ resource inventory is missing")

    for owner, anchors in SOURCE_ANCHORS.items():
        for relative_path, anchor in anchors:
            path = ROOT / relative_path
            if not path.is_file():
                errors.append(f"{owner}: source file missing: {relative_path}")
                continue
            if anchor not in path.read_text(encoding="utf-8", errors="ignore"):
                errors.append(f"{owner}: source anchor missing: {relative_path}: {anchor}")

    # Negative guard: exclusions must stay exclusions rather than becoming
    # accidental rows in the project-owned external-resource inventory.
    for forbidden in ("| GCObject* |", "| Startup snapshot handle |", "| Vendor handle |"):
        if forbidden in text:
            errors.append(f"excluded class was promoted to an inventory row: {forbidden}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ P3-02 inventory: all maintained externally-owned handle classes recorded")
    print("VJ P3-02 inventory: source owner and release anchors verified")
    print("VJ P3-02 inventory: GC, snapshot, and vendor exclusions enforced")
    return 0


if __name__ == "__main__":
    sys.exit(main())
