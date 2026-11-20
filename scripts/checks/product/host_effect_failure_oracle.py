"""Validate the controlled filesystem failure used by host-effect checks."""
from __future__ import annotations

import errno
import hashlib
import stat
from typing import Any

FAILURE_MARKER = "VJ_HOST_EFFECT_FAILURE_BEGIN\n"


def expected_failure(record: dict[str, Any]) -> bool:
    """A controlled mkdir failure must not be confused with success or a crash."""
    before, after = record.get("rootBefore"), record.get("rootAfter")
    diagnostics = {
        "vj": f"[component-http] filesystem_native_operation_failed:_{errno.ENOTDIR}\n"
              f"Error: filesystem native operation failed: {errno.ENOTDIR}\n",
        "node": "ENOTDIR\n",
    }
    return (type(record.get("exitCode")) is int and record["exitCode"] == 1 and
            record.get("rootIsFile") is True and record.get("childExists") is False and
            record.get("stdout") == FAILURE_MARKER and record.get("owner") in diagnostics and
            record.get("stderr") == diagnostics[record["owner"]] and
            isinstance(before, dict) and before == after and
            set(before) == {"device", "inode", "mode", "bytesSha256"} and
            all(type(before[key]) is int for key in ("device", "inode", "mode")) and
            stat.S_ISREG(before["mode"]) and
            before["bytesSha256"] == hashlib.sha256(b"root-file").hexdigest())
