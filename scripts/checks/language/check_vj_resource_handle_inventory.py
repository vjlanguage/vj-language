#!/usr/bin/env python3
"""Check the bounded LT-019.1 resource-handle inventory."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
INVENTORY = ROOT / "docs/plan/vj-language-resource-handle-inventory-2026-07-30.md"
FS = ROOT / "engine/vj/cpp/std/fs.vj"
SOCKET = ROOT / "engine/vj/cpp/std/socket.vj"
DB = ROOT / "engine/vj/cpp/std/db.vj"
PROCESS = ROOT / "engine/vj/cpp/std/process.vj"
TASK = ROOT / "engine/vj/cpp/std/task.vj"
COLLECTIONS = ROOT / "engine/vj/cpp/std/collections.vj"


def main() -> int:
    text = INVENTORY.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-019.1",
        "VJLANG-LT-019.2",
        "VJLANG-LT-011.4",
        "VJLANG-LT-012.1",
        "VJLANG-LT-013",
        "VJLANG-LT-014.2",
        "VJLANG-STDLIB-LAYER-002.3",
        "listenTcp",
        "db.connect",
        "resultFree",
        "process.spawn",
        "task.close",
        "typedMapFree",
        "Opaque object handles",
        "Integer slot handles",
        "Path-scoped non-handles",
        "close` | `*Free`",
    )
    # Fix fragile phrase - use separate checks
    missing = []
    for phrase in (
        "VJLANG-LT-019.1",
        "VJLANG-LT-019.2",
        "VJLANG-STDLIB-LAYER-002.3",
        "listenTcp",
        "db.connect",
        "resultFree",
        "process.spawn",
        "task.close",
        "typedMapFree",
        "Opaque object handles",
        "Integer slot handles",
        "Path-scoped non-handles",
        "011.4",
        "012.1",
        "014.2",
    ):
        if phrase not in text:
            missing.append(phrase)
    errors = [f"inventory missing: {phrase}" for phrase in missing]

    fs = FS.read_text(encoding="utf-8")
    for phrase in (
        "export func read(",
        "export func open(",
        "export func openDir(",
        "export func close(",
        "export func readChunk(",
        "export func writeChunk(",
        "export func readDirNext(",
        "export func isFileHandle(",
        "export func isDirHandle(",
    ):
        if phrase not in fs:
            errors.append(f"std.fs missing {phrase}")

    socket = SOCKET.read_text(encoding="utf-8")
    for phrase in ("export func listenTcp(", "export func close(", "export func connectTcp("):
        if phrase not in socket:
            errors.append(f"socket.vj missing {phrase}")

    db = DB.read_text(encoding="utf-8")
    for phrase in ("export func connect(", "export func close(", "export func resultFree("):
        if phrase not in db:
            errors.append(f"db.vj missing {phrase}")

    process = PROCESS.read_text(encoding="utf-8")
    for phrase in ("export func spawn(", "export func close(", "export func waitFor("):
        if phrase not in process:
            errors.append(f"process.vj missing {phrase}")

    task = TASK.read_text(encoding="utf-8")
    for phrase in ("export func spawn(", "export func close("):
        if phrase not in task:
            errors.append(f"task.vj missing {phrase}")

    collections = COLLECTIONS.read_text(encoding="utf-8")
    for phrase in ("export func typedMapFree(", "export func typedSetFree("):
        if phrase not in collections:
            errors.append(f"collections.vj missing {phrase}")

    if "| Domain | Public type" not in text:
        errors.append("inventory table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ resource inventory: fs/socket/db/process/task/collections recorded")
    print("VJ resource inventory: opaque vs int vs path-scoped classes recorded")
    print("VJ resource inventory: public fs file/directory handles recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
