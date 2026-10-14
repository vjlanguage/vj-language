#!/usr/bin/env python3
"""Report live VJ/Zig builds whose process ancestry skips the build guard."""

from __future__ import annotations

import subprocess
import sys


def processes() -> dict[int, tuple[int, str]]:
    result = subprocess.run(
        ["ps", "-axo", "pid=,ppid=,command="],
        check=True,
        capture_output=True,
        text=True,
    )
    table: dict[int, tuple[int, str]] = {}
    for line in result.stdout.splitlines():
        fields = line.strip().split(None, 2)
        if len(fields) != 3:
            continue
        try:
            pid, ppid = int(fields[0]), int(fields[1])
        except ValueError:
            continue
        table[pid] = (ppid, fields[2])
    return table


def is_build(command: str) -> bool:
    return any(
        marker in command
        for marker in ("zig build", "/bin/vj run", "/bin/vj compiler-service")
    )


def has_guard_ancestor(pid: int, table: dict[int, tuple[int, str]]) -> bool:
    seen: set[int] = set()
    while pid not in seen and pid in table:
        seen.add(pid)
        ppid, command = table[pid]
        if "with_vj_build_lock.py" in command or "/vj_build.sh" in command:
            return True
        pid = ppid
    return False


def main() -> int:
    table = processes()
    unowned = []
    for pid, (ppid, command) in sorted(table.items()):
        if not is_build(command) or "check_vj_live_build_ownership.py" in command:
            continue
        if not has_guard_ancestor(pid, table):
            unowned.append((pid, ppid, command))

    if not unowned:
        print("VJ live build ownership: PASS")
        return 0
    for pid, ppid, command in unowned:
        print(f"UNOWNED pid={pid} ppid={ppid} {command}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
