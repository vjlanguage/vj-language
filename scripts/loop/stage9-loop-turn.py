#!/usr/bin/env python3
from __future__ import annotations

import os
import signal
import subprocess
import sys
import threading
import time


RESET = "\033[0m"
BOLD = "\033[1m"
CYAN = "\033[36m"
GREEN = "\033[32m"
YELLOW = "\033[33m"
RED = "\033[31m"
MAGENTA = "\033[35m"


def color(text: str, code: str) -> str:
    return f"{code}{text}{RESET}"


def main() -> int:
    if len(sys.argv) != 7:
        print(
            "usage: stage9-loop-turn.py <model> <root> <prompt_file> "
            "<turn_timeout_seconds> <heartbeat_seconds> <stall_seconds>",
            file=sys.stderr,
        )
        return 2

    model = sys.argv[1]
    root = sys.argv[2]
    prompt_path = sys.argv[3]
    timeout_seconds = int(sys.argv[4])
    heartbeat_seconds = int(sys.argv[5])
    stall_seconds = int(sys.argv[6])

    with open(prompt_path, "r", encoding="utf-8") as f:
        prompt = f.read()

    skill_files_env = os.getenv("LOOP_SKILL_FILES", "").strip()
    if skill_files_env:
        local_skill_paths = [item for item in skill_files_env.split(os.pathsep) if item]
    else:
        local_skill_paths = [
            os.path.join(root, ".codex", "skills", "codex-loop-engineering", "SKILL.md"),
            os.path.join(root, ".codex", "skills", "loop-builder", "SKILL.md"),
            os.path.join(root, ".codex", "skills", "loop-checker", "SKILL.md"),
            os.path.join(root, ".codex", "skills", "stage9-loop-engineering", "SKILL.md"),
        ]

    missing = [path for path in local_skill_paths if not os.path.exists(path)]
    if missing:
        print("missing project-local skill mirrors:", file=sys.stderr)
        for path in missing:
            print(f"  - {path}", file=sys.stderr)
        return 2

    skill_chunks = []
    for path in local_skill_paths:
        with open(path, "r", encoding="utf-8") as f:
            content = f.read().strip()
        if content:
            skill_chunks.append(content)
    if skill_chunks:
        prompt = (
            "\n\n".join(skill_chunks)
            + "\n\nGENERATED LOOP SKILLS ARE REQUIRED FOR THIS TURN.\n\n"
            + prompt
        )

    cmd = [
        "codex",
        "exec",
        "--cd",
        root,
        "--model",
        model,
        "--sandbox",
        "danger-full-access",
        "-",
    ]

    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
        start_new_session=True,
    )

    def stream_output() -> None:
        assert proc.stdout is not None
        for line in proc.stdout:
            mark_output()
            print(line, end="", flush=True)

    start = time.monotonic()
    last_output = {"time": start}
    output_lock = threading.Lock()
    next_heartbeat = start + heartbeat_seconds
    timed_out = False
    stalled_out = False

    def mark_output() -> None:
        with output_lock:
            last_output["time"] = time.monotonic()

    reader = threading.Thread(target=stream_output, daemon=True)
    reader.start()

    assert proc.stdin is not None
    proc.stdin.write(prompt)
    proc.stdin.close()

    while True:
        rc = proc.poll()
        now = time.monotonic()
        if rc is not None:
            break

        if now >= next_heartbeat:
            elapsed = int(now - start)
            print(
                color(
                    f"[stage9-loop-auto] heartbeat: turn running for {elapsed}s "
                    f"(timeout {timeout_seconds}s)",
                    CYAN,
                ),
                flush=True,
            )
            next_heartbeat = now + heartbeat_seconds

        with output_lock:
            last_seen = last_output["time"]
        if stall_seconds > 0 and now - last_seen >= stall_seconds:
            stalled_out = True
            elapsed = int(now - start)
            since_output = int(now - last_seen)
            print(
                color(
                    f"[stage9-loop-auto] ALERT stall: no output for {since_output}s "
                    f"(elapsed {elapsed}s, stall threshold {stall_seconds}s), "
                    "restarting current turn",
                    RED + BOLD,
                ),
                flush=True,
            )
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                proc.wait(timeout=15)
            except subprocess.TimeoutExpired:
                print(color("[stage9-loop-auto] stall: forcing kill", YELLOW), flush=True)
                try:
                    os.killpg(proc.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                proc.wait()
            break

        if now - start >= timeout_seconds:
            timed_out = True
            print(
                color(
                    f"[stage9-loop-auto] ALERT timeout: turn exceeded {timeout_seconds}s, "
                    "restarting current turn",
                    RED + BOLD,
                ),
                flush=True,
            )
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                proc.wait(timeout=15)
            except subprocess.TimeoutExpired:
                print(color("[stage9-loop-auto] timeout: forcing kill", YELLOW), flush=True)
                try:
                    os.killpg(proc.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                proc.wait()
            break

        time.sleep(1)

    reader.join()
    rc = proc.returncode if proc.returncode is not None else proc.wait()
    if stalled_out:
        return 125
    if timed_out:
        return 124
    return rc


if __name__ == "__main__":
    raise SystemExit(main())
