#!/usr/bin/env python3
import re
import sys
from pathlib import Path


ANSI_RE = re.compile(r"\x1b\[[0-9;]*m")
FALLBACK_PATTERNS = (
    "model is not supported when using codex with a chatgpt account",
    "selected model is at capacity",
    "you've hit your usage limit",
    "switch to another model now",
    "try again at",
)
AUTH_DRIFT_PATTERNS = (
    "no-stress stall",
    "explicit stress turn required",
    "explicitly authorized stress turn",
    "explicit stress authorization",
    "did not authorize",
    "authorization was not provided",
)


def load_text(path: str) -> str:
    return Path(path).read_text(encoding="utf-8", errors="replace")


def strip_ansi(text: str) -> str:
    return ANSI_RE.sub("", text)


def has_completion_signal(log_file: str, signal_text: str) -> int:
    text = strip_ansi(load_text(log_file))
    for raw_line in text.splitlines():
        if raw_line.strip() == signal_text:
            return 0
    return 1


def requests_model_fallback(log_file: str) -> int:
    text = strip_ansi(load_text(log_file)).lower()
    for pattern in FALLBACK_PATTERNS:
        if pattern in text:
            return 0
    return 1


def extract_current_state_window(state_text: str) -> str:
    lower = state_text.lower()
    parts = []

    for anchor in ("## queue", "## active item"):
        idx = lower.find(anchor)
        if idx == -1:
            continue
        next_idx = lower.find("\n## ", idx + 1)
        if next_idx == -1:
            next_idx = len(state_text)
        parts.append(state_text[idx:next_idx])

    most_idx = lower.find("## most recent result")
    if most_idx != -1:
        next_idx = lower.find("\n## ", most_idx + 1)
        if next_idx == -1:
            next_idx = len(state_text)
        section = state_text[most_idx:next_idx]
        lines = section.splitlines()
        captured = []
        first_bullet_seen = False
        for line in lines:
            stripped = line.strip()
            if not first_bullet_seen:
                captured.append(line)
                if stripped.startswith("- "):
                    first_bullet_seen = True
                continue
            if stripped.startswith("- "):
                break
            captured.append(line)
        parts.append("\n".join(captured))

    return "\n".join(parts).lower()


def has_policy_drift(log_file: str, state_file: str) -> int:
    state_text = load_text(state_file).lower()
    if "global authorization" not in state_text and "globally authorized" not in state_text:
        return 1

    current_window = extract_current_state_window(load_text(state_file))
    for pattern in AUTH_DRIFT_PATTERNS:
        if pattern in current_window:
            return 0
    return 1


def state_is_complete(state_file: str) -> int:
    text = load_text(state_file).lower()
    complete_markers = (
        "current active item: none; the stage 9 release queue is complete on the current documented scope",
        "current active item: none; the stage 10 product queue is complete on the current documented scope",
    )
    return 0 if any(marker in text for marker in complete_markers) else 1


def main() -> int:
    if len(sys.argv) < 3:
        print("usage: stage9-loop-log-check.py <completion|fallback|drift|state_complete> <log_file> [signal_text|state_file]", file=sys.stderr)
        return 2

    mode = sys.argv[1]
    log_file = sys.argv[2]

    if mode == "completion":
        if len(sys.argv) != 4:
            print("completion mode requires <signal_text>", file=sys.stderr)
            return 2
        return has_completion_signal(log_file, sys.argv[3])

    if mode == "fallback":
        return requests_model_fallback(log_file)

    if mode == "drift":
        if len(sys.argv) != 4:
            print("drift mode requires <state_file>", file=sys.stderr)
            return 2
        return has_policy_drift(log_file, sys.argv[3])

    if mode == "state_complete":
        if len(sys.argv) != 4:
            print("state_complete mode requires <state_file>", file=sys.stderr)
            return 2
        return state_is_complete(sys.argv[3])

    print(f"unknown mode: {mode}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
