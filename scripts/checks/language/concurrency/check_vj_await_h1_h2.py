#!/usr/bin/env python3
"""H1/H2 machine checks: async-main waitSettled + unhandled-rejection flush."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
SEMANTIC = ROOT / "src" / "semantic" / "semantic_analyzer.cpp"
MAIN = ROOT / "src" / "main.cpp"
VM_EVENT_LOOP_HOST = ROOT / "src" / "runtime" / "vm_event_loop_host.cpp"
RUNTIME_BUILD = ROOT / "build" / "runtime.zig"
JS_PROMISE = ROOT / "src" / "runtime" / "js_promise.cpp"
JS_PROMISE_INTEROP = ROOT / "src" / "runtime" / "js_promise_interop.cpp"
PROCESS_VJ = ROOT / "stdlib" / "std" / "process.vj"


def main() -> int:
    semantic = SEMANTIC.read_text(encoding="utf-8")
    if "waitSettled" not in semantic or "is_async_main" not in semantic:
        print("ERROR: async main must lower onto promise.waitSettled", file=sys.stderr)
        return 1
    if "task.waitFor" in semantic and "waitSettled" not in semantic:
        print("ERROR: async main must not identity as task.waitFor", file=sys.stderr)
        return 1

    main_cpp = MAIN.read_text(encoding="utf-8")
    if "vj_vm_drain_event_loop_until_idle" not in main_cpp:
        print("ERROR: CLI must drain through the application-runtime owner", file=sys.stderr)
        return 1
    host = VM_EVENT_LOOP_HOST.read_text(encoding="utf-8")
    if "event_loop_drain_until_idle_impl" not in host:
        print("ERROR: application-runtime VM host must drainUntilIdle", file=sys.stderr)
        return 1
    if "js_promise_flush_unhandled_rejections_impl" not in host:
        print("ERROR: application-runtime VM host must flush unhandled rejections", file=sys.stderr)
        return 1
    runtime_build = RUNTIME_BUILD.read_text(encoding="utf-8")
    if '"src/runtime/vm_event_loop_host.cpp"' not in runtime_build:
        print("ERROR: VM event-loop host must be owned by vj_application_runtime", file=sys.stderr)
        return 1

    js = JS_PROMISE.read_text(encoding="utf-8")
    interop = JS_PROMISE_INTEROP.read_text(encoding="utf-8")
    if (
        "js_promise_flush_unhandled_rejections_impl" not in js
        and "vj_js_promise_flush_unhandled_rejections" not in interop
    ):
        print("ERROR: unhandled rejection flush missing", file=sys.stderr)
        return 1
    if "UnhandledPromiseRejection" not in js:
        print("ERROR: default unhandled rejection message missing", file=sys.stderr)
        return 1

    process = PROCESS_VJ.read_text(encoding="utf-8")
    if "onUnhandledRejection" not in process:
        print("ERROR: process.onUnhandledRejection missing", file=sys.stderr)
        return 1

    print("PASS: H1/H2 machine checks (async main + unhandledRejection)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
