#!/usr/bin/env python3
"""Serialize repository builds that share the canonical zig-out directory.

Release checks may run in parallel, but their Zig build steps must not rewrite
the same installed native archives while another check is linking them.
"""

from __future__ import annotations

import fcntl
import hashlib
import json
import math
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import TypedDict


class OwnershipReceipt(TypedDict, total=False):
    schema: str
    root: str
    ownerPid: int
    parentPid: int
    command: list[str]
    status: str
    childPid: int
    childPgid: int
    childExitCode: int | None
    childReaped: bool
    processGroupExited: bool
    failure: str


def publish(path: Path | None, receipt: OwnershipReceipt) -> None:
    if path is None:
        return
    with tempfile.NamedTemporaryFile(mode="w", dir=path.parent,
                                     prefix=path.name + ".", delete=False) as stream:
        temporary = Path(stream.name)
        stream.write(json.dumps(receipt, indent=2) + "\n")
    temporary.replace(path)


def terminate_group(pid: int, signum: signal.Signals) -> None:
    # Popen(start_new_session=True) establishes this group. Keep its identity
    # after the leader exits so its remaining children are still owned.
    try:
        os.killpg(pid, signum)
    except ProcessLookupError:
        pass
    except PermissionError:
        # A group can become unsignalable during exit. Confirm retirement;
        # permission failure while members remain is still a real failure.
        if group_alive(pid, 1):
            raise


def group_alive(pid: int, remaining: float) -> bool:
    # Most completed groups have already disappeared. Avoid a global process
    # scan in that case, especially when the machine is under build load.
    try:
        os.killpg(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        # Signal permission is not evidence of live members. Inspect the
        # group below, including the exit race after its leader is reaped.
        pass
    try:
        state = subprocess.run(["/bin/ps", "-axo", "pgid=,stat="], capture_output=True,
                               text=True, check=True, timeout=max(.001, min(1, remaining)))
    except subprocess.TimeoutExpired:
        # Observation failure does not prove retirement. Keep ownership and let
        # the existing bounded TERM/KILL retirement loop retry the observation.
        return True
    return any(parts[0] == str(pid) and not parts[1].startswith("Z")
               for line in state.stdout.splitlines() if len(parts := line.split()) == 2)


def retire(process: subprocess.Popen[bytes]) -> None:
    terminate_group(process.pid, signal.SIGTERM)
    deadline = time.monotonic() + 10
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        process.poll()
        if not group_alive(process.pid, remaining):
            process.wait(timeout=max(.001, remaining))
            return
        time.sleep(min(.05, remaining))
    terminate_group(process.pid, signal.SIGKILL)
    process.wait(timeout=5)
    deadline = time.monotonic() + 5
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise RuntimeError("owned build process-group retirement unconfirmed")
        if not group_alive(process.pid, remaining):
            return
        time.sleep(min(.05, remaining))


def free_space(root: str) -> int:
    output = subprocess.check_output(["df", "-Pk", root], text=True, timeout=5)
    return int(output.splitlines()[1].split()[3])


def acquire_cache_locks(environment: dict[str, str]) -> list[int]:
    identity = environment.get("VJ_ZIG_CACHE_IDENTITY", "")
    if not re.fullmatch(r".+-[0-9a-f]{20}", identity):
        return []
    bases = sorted({Path(value).expanduser().resolve()
                    for value in (environment.get("VJ_ZIG_LOCAL_CACHE_BASE_DIR"),
                                  environment.get("VJ_ZIG_GLOBAL_CACHE_BASE_DIR")) if value})
    descriptors: list[int] = []
    try:
        for base in bases:
            state = base / ".vj-zig-cache-state"
            state.mkdir(parents=True, exist_ok=True)
            lock = state / f"{identity}.lock"
            descriptor = os.open(lock, os.O_CREAT | os.O_RDWR, 0o600)
            fcntl.flock(descriptor, fcntl.LOCK_SH)
            descriptors.append(descriptor)
        return descriptors
    except BaseException:
        release_cache_locks(descriptors)
        raise


def release_cache_locks(descriptors: list[int]) -> None:
    while descriptors:
        descriptor = descriptors.pop()
        try:
            fcntl.flock(descriptor, fcntl.LOCK_UN)
        finally:
            os.close(descriptor)


def cleanup_ephemeral_cache(environment: dict[str, str]) -> None:
    if environment.get("VJ_ZIG_CACHE_MODE") != "ephemeral":
        return
    raw_root = environment.get("VJ_ZIG_CACHE_TEMP_ROOT")
    if not raw_root:
        return
    try:
        root = Path(raw_root).expanduser().resolve()
        temporary_base = Path(environment.get("TMPDIR") or tempfile.gettempdir()).expanduser().resolve()
    except OSError as error:
        print(f"with_vj_build_lock.py: cannot resolve ephemeral Zig cache path ({error})", file=sys.stderr)
        return
    if (not root.name.startswith("vj-zig-cache.") or temporary_base not in root.parents
            or root == temporary_base):
        print("with_vj_build_lock.py: refusing to remove an ephemeral Zig cache outside the designated temp root",
              file=sys.stderr)
        return
    if not root.exists():
        return
    try:
        shutil.rmtree(root)
    except OSError as error:
        print(f"with_vj_build_lock.py: could not remove ephemeral Zig cache {root} ({error})",
              file=sys.stderr)


def main() -> int:
    try:
        separator = sys.argv.index("--")
    except ValueError:
        print("usage: with_vj_build_lock.py -- command [args...]", file=sys.stderr)
        return 2
    command = sys.argv[separator + 1:]
    if not command:
        print("with_vj_build_lock.py: missing command", file=sys.stderr)
        return 2
    root = str(Path.cwd().resolve())
    key = hashlib.sha256(root.encode("utf-8")).hexdigest()[:16]
    lock_root = Path(os.environ.get("VJ_BUILD_LOCK_DIR", tempfile.gettempdir()))
    lock_path = lock_root / f"vj-build-{key}.lock"
    try:
        minimum_free_kb = int(os.environ.get("VJ_BUILD_MIN_FREE_KB", "36700160"))
        stop_free_kb = int(os.environ.get("VJ_BUILD_STOP_FREE_KB", "20971520"))
        timeout_seconds = float(os.environ.get("VJ_BUILD_TIMEOUT_SECONDS", "7200"))
        nice = int(os.environ.get("VJ_BUILD_NICE", "10"))
        if min(minimum_free_kb, stop_free_kb) < 0 or not math.isfinite(timeout_seconds) or timeout_seconds <= 0:
            raise ValueError("invalid build watermarks or timeout")
        lock_root.mkdir(parents=True, exist_ok=True)
    except (ValueError, OSError) as error:
        print(f"with_vj_build_lock.py: invalid build admission ({error})", file=sys.stderr)
        return 2
    parent_pid = os.getppid()
    def parent_lost() -> bool:
        # A detached build must not outlive the process that launched its guard.
        return parent_pid <= 1 or os.getppid() != parent_pid

    interrupted = 0
    def on_signal(signum: int, frame: object) -> None:
        nonlocal interrupted
        interrupted = signum
    signal.signal(signal.SIGINT, on_signal)
    signal.signal(signal.SIGTERM, on_signal)
    receipt_path = Path(os.environ["VJ_BUILD_PROCESS_RECEIPT"]).absolute() if os.environ.get("VJ_BUILD_PROCESS_RECEIPT") else None
    receipt: OwnershipReceipt = {"schema": "vj-build-process/v1", "root": root,
        "ownerPid": os.getpid(), "parentPid": parent_pid,
        "command": command, "status": "waiting-for-lock"}
    cache_lock_descriptors: list[int] = []
    ephemeral_cleanup_safe = True
    if receipt_path is not None:
        try:
            with receipt_path.open("x") as stream:
                stream.write(json.dumps(receipt, indent=2) + "\n")
        except OSError as error:
            print(f"with_vj_build_lock.py: cannot create fresh ownership receipt ({error})", file=sys.stderr)
            cleanup_ephemeral_cache(os.environ)
            return 2
    try:
        with lock_path.open("a+") as lock_file:
            while not interrupted:
                if parent_lost():
                    receipt["status"] = "parent-exited-before-launch"
                    publish(receipt_path, receipt)
                    return 143
                try:
                    fcntl.flock(lock_file.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                    break
                except BlockingIOError:
                    time.sleep(.1)
            if interrupted:
                receipt["status"] = "interrupted-before-launch"
                publish(receipt_path, receipt)
                return 128 + interrupted
            cache_lock_descriptors = acquire_cache_locks(os.environ)
            prune_status = auto_prune(root, prune_zig_cache=True)
            if prune_status != 0:
                receipt["status"] = "zig-cache-hard-limit"
                publish(receipt_path, receipt)
                return prune_status
            if interrupted:
                receipt["status"] = "interrupted-before-launch"
                publish(receipt_path, receipt)
                return 128 + interrupted
            if parent_lost():
                receipt["status"] = "parent-exited-before-launch"
                publish(receipt_path, receipt)
                return 143
            if free_space(root) < minimum_free_kb:
                receipt["status"] = "free-space-rejected"
                publish(receipt_path, receipt)
                print("with_vj_build_lock.py: insufficient free space; refusing build", file=sys.stderr)
                return 75
            process = subprocess.Popen(command, start_new_session=True,
                                       preexec_fn=lambda: os.nice(nice))
            result = 75
            try:
                receipt.update(childPid=process.pid, childPgid=process.pid, status="running")
                publish(receipt_path, receipt)
                deadline = time.monotonic() + timeout_seconds
                while True:
                    if parent_lost():
                        result = 143
                        receipt["status"] = "parent-exited"
                        break
                    if interrupted:
                        result = 128 + interrupted
                        receipt["status"] = "interrupted"
                        break
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        result = 124
                        receipt["status"] = "timed-out"
                        break
                    try:
                        result = process.wait(timeout=min(1, remaining))
                        receipt["status"] = "child-completed"
                        break
                    except subprocess.TimeoutExpired:
                        pass
                    available_kb = free_space(root)
                    if available_kb < stop_free_kb:
                        result = 75
                        receipt["status"] = "free-space-aborted"
                        receipt.update(availableFreeKB=available_kb, stopFreeKB=stop_free_kb)
                        print(f"with_vj_build_lock.py: stopped build: free space {available_kb} KB "
                              f"below stop watermark {stop_free_kb} KB", file=sys.stderr)
                        break
            finally:
                try:
                    retire(process)
                except BaseException as error:
                    ephemeral_cleanup_safe = False
                    # Even failed group inspection must submit a final kill.
                    try:
                        terminate_group(process.pid, signal.SIGKILL)
                    finally:
                        try:
                            process.wait(timeout=5)
                        finally:
                            receipt.update(status="retirement-unverified", failure=repr(error),
                                           childExitCode=process.returncode, childReaped=process.poll() is not None,
                                           processGroupExited=False)
                            publish(receipt_path, receipt)
                    raise
                receipt.update(childExitCode=process.returncode, childReaped=process.poll() is not None,
                               processGroupExited=True)
                publish(receipt_path, receipt)
            release_cache_locks(cache_lock_descriptors)
            auto_prune(root, prune_zig_cache=False)
            return result
    except (OSError, ValueError, IndexError, RuntimeError, subprocess.SubprocessError) as error:
        receipt.update(status="failed", failure=repr(error))
        publish(receipt_path, receipt)
        print(f"with_vj_build_lock.py: build ownership failed ({error})", file=sys.stderr)
        return 75
    finally:
        release_cache_locks(cache_lock_descriptors)
        if ephemeral_cleanup_safe:
            cleanup_ephemeral_cache(os.environ)
        elif os.environ.get("VJ_ZIG_CACHE_MODE") == "ephemeral":
            print("with_vj_build_lock.py: preserving ephemeral Zig cache because process retirement is unverified",
                  file=sys.stderr)


def auto_prune(root: str, *, prune_zig_cache: bool) -> int:
    if os.environ.get("VJ_BUILD_AUTO_PRUNE", "1") == "0":
        return 0
    guard = Path(root) / "scripts/maintenance/vj_dev_resource_guard.sh"
    if not guard.is_file():
        return 0
    environment = os.environ.copy()
    environment["VJ_DEV_RESOURCE_QUIET"] = "1"
    # A caller such as the release validator may own a temporary artifact
    # root beyond the guarded build process: it still has to inspect and stage
    # that root after this wrapper exits.  Keep fresh build-owned roots alive
    # for that explicit handoff while retaining the normal immediate-prune
    # policy for ordinary rebuildable temp trees.
    environment["VJ_DEV_TMP_MAX_AGE_DAYS"] = (
        "999999" if os.environ.get("VJ_BUILD_PRESERVE_TEMP_ROOTS") == "1" else "-1"
    )
    environment["VJ_ZIG_CACHE_PHASE"] = "before" if prune_zig_cache else "after"
    # Retain warm Zig outputs and let the target-aware cache manager reclaim
    # complete idle identities when its per-architecture budget is exceeded.
    environment.pop("VJ_DEV_PRUNE_ZIG_CACHE", None)
    result = subprocess.run(["bash", str(guard), "prune"], cwd=root, env=environment, check=False)
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
