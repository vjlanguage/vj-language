#!/usr/bin/env python3
"""Move Express implementation code onto public std module boundaries."""

from __future__ import annotations

import argparse
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
EXPRESS_ROOT = ROOT / "stdlib" / "express"

MODULES = {
    "array": {
        "import": 'import * as array from "std.array";\n',
        "calls": {
            "_array_get_at": "array.getAt",
            "_array_contains": "array.contains",
            "_array_reverse": "array.reverse",
            "_array_push": "array.push",
            "_array_pop": "array.pop",
            "_array_set": "array.set",
            "_array_len": "array.len",
            "_array_new": "array.newArray",
            "_array_sort": "array.sort",
            "_array_get": "array.at",
        },
    },
    "env": {
        "import": 'import * as env from "std.env";\n',
        "calls": {
            "_getenv": "env.get",
            "_setenv": "env.set",
        },
    },
    "net": {
        "import": 'import * as net from "std.net";\n',
        "calls": {
            "_net_rate_limit_exceeded": "net.rateLimitExceeded",
            "_net_rate_limit_check": "net.rateLimitCheck",
            "_net_rate_limit_reset": "net.rateLimitReset",
            "_net_take_poll_body": "net.takePollBody",
            "_net_response_reset": "net.responseReset",
            "_net_response_sent": "net.responseSent",
            "_net_server_reply": "net.serverReply",
            "_net_server_poll": "net.serverPoll",
            "_net_server_stop": "net.serverStop",
            "_net_decode_url": "net.decodeUrl",
            "_net_last_error": "net.lastError",
            "_net_listen": "net.listen",
        },
    },
    "dispatch": {
        "import": 'import * as dispatch from "std.dispatch";\n',
        "calls": {
            "_dispatch_error_code_name": "dispatch.errorCodeName",
            "_dispatch_error_message": "dispatch.errorMessage",
            "_dispatch_error_clear": "dispatch.clearError",
            "_dispatch_error_kind": "dispatch.errorKind",
            "_dispatch_error_file": "dispatch.errorFile",
            "_dispatch_error_line": "dispatch.errorLine",
            "_dispatch_error_code": "dispatch.errorCode",
            "_dispatch_error_has": "dispatch.hasError",
            "_handler_exists": "dispatch.handlerExists",
        },
    },
    "expressRuntime": {
        "import": 'import * as expressRuntime from "express.runtime";\n',
        "calls": {
            "_mw_error_raise_parts": "expressRuntime.raiseError",
            "_mw_error_message": "expressRuntime.errorMessage",
            "_mw_error_details": "expressRuntime.errorDetails",
            "_mw_error_status": "expressRuntime.errorStatus",
            "_mw_error_clear": "expressRuntime.clearError",
            "_mw_error_code": "expressRuntime.errorCode",
            "_mw_error_has": "expressRuntime.hasError",
        },
    },
}


def migrate(path: Path) -> str | None:
    original = path.read_text()
    updated = original
    imports: list[str] = []
    for module in MODULES.values():
        used = False
        for private_name, public_name in sorted(
            module["calls"].items(), key=lambda item: len(item[0]), reverse=True
        ):
            if private_name in updated:
                updated = updated.replace(private_name, public_name)
                used = True
        if used and module["import"].strip() not in updated:
            imports.append(module["import"])
    if imports:
        updated = "".join(imports) + "\n" + updated
    return updated if updated != original else None


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()

    changed = 0
    for path in sorted(EXPRESS_ROOT.rglob("*.vj")):
        if path == EXPRESS_ROOT / "runtime.vj":
            continue
        updated = migrate(path)
        if updated is None:
            continue
        changed += 1
        print(path.relative_to(ROOT))
        if args.write:
            path.write_text(updated)
    print(f"{changed} file(s) {'changed' if args.write else 'would change'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
