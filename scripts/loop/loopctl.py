#!/usr/bin/env python3
from __future__ import annotations

import os
import json
import subprocess
import sys
import time
from pathlib import Path
from string import Template


ROOT = Path(__file__).resolve().parent.parent.parent
TEMPLATE_DIR = ROOT / "scripts" / "loop_templates"
STAGE_DIR = ROOT / "scripts" / "loop_stages"
RUNTIME_DIR = ROOT / "scripts" / "loop_runtime"
RUNNER = ROOT / "scripts" / "loop-runner.sh"


def parse_dotenv(path: Path) -> dict[str, str]:
    values: dict[str, str] = {}
    if not path.exists():
        return values

    for raw_line in path.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("export "):
            line = line[len("export ") :].strip()
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        key = key.strip()
        value = value.strip()
        if len(value) >= 2 and ((value[0] == value[-1] == '"') or (value[0] == value[-1] == "'")):
            value = value[1:-1]
        values[key] = value
    return values


def apply_env_file() -> None:
    protected = set(os.environ.keys())
    for key, value in parse_dotenv(ROOT / ".env").items():
        if key in protected:
            continue
        os.environ[key] = value


def env_default(env: dict[str, str], key: str, value: str) -> None:
    if not env.get(key, "").strip():
        env[key] = value


def resolve_path_from_env(name: str, default: Path) -> Path:
    raw = os.environ.get(name, "").strip()
    if not raw:
        return default
    path = Path(raw)
    if not path.is_absolute():
        path = ROOT / path
    return path


def load_stage(stage: str) -> dict:
    path = STAGE_DIR / f"{stage}.json"
    if not path.exists():
        raise SystemExit(f"unknown stage config: {path}")
    return json.loads(path.read_text(encoding="utf-8"))


def runtime_paths(stage_cfg: dict) -> dict[str, Path]:
    stage = stage_cfg["slug"]
    base = resolve_path_from_env(f"LOOP_RUNTIME_DIR_{stage.upper()}", RUNTIME_DIR / stage)
    logs = resolve_path_from_env("LOOP_LOG_DIR", ROOT / "logs" / f"{stage}-loop")
    return {
        "base": base,
        "prompt": base / "prompt.txt",
        "state": base / "state.md",
        "skill": base / "skill.md",
        "events": logs / f"{stage}-loop-events.log",
        "logs": logs,
    }


def numbered_block(items: list[str]) -> str:
    return "\n".join(f"{idx}. {item}" for idx, item in enumerate(items, start=1))


def bullet_block(items: list[str]) -> str:
    return "\n".join(f"- `{item}`" if not item.startswith("`") and "/" in item else f"- {item}" for item in items)


def rules_block(items: list[str]) -> str:
    return "\n".join(f"- {item}" for item in items)


def render_template(template_name: str, mapping: dict[str, str]) -> str:
    raw = (TEMPLATE_DIR / template_name).read_text(encoding="utf-8")
    normalized = raw.replace("{{", "${").replace("}}", "}")
    return Template(normalized).substitute(mapping)


def ensure_runtime(stage_cfg: dict) -> dict[str, Path]:
    paths = runtime_paths(stage_cfg)
    paths["base"].mkdir(parents=True, exist_ok=True)
    paths["logs"].mkdir(parents=True, exist_ok=True)

    mapping = {
        "stage_name": stage_cfg["stage_name"],
        "state_file": str(paths["state"].relative_to(ROOT)),
        "docs_block": bullet_block(stage_cfg["docs"]),
        "queue_block": numbered_block(stage_cfg["queue"]),
        "rules_block": rules_block(stage_cfg["rules"]),
        "execution_policy_block": rules_block(stage_cfg["execution_policy"]),
        "goal": stage_cfg["goal"],
        "active_item": stage_cfg["active_item"],
        "recent_result": stage_cfg["recent_result"],
        "blockers": stage_cfg["blockers"],
        "completion_signal": stage_cfg["completion_signal"],
        "intro": stage_cfg["intro"],
        "skill_name": stage_cfg["skill_name"],
        "skill_description": stage_cfg["skill_description"],
    }

    paths["prompt"].write_text(render_template("prompt.txt.tpl", mapping), encoding="utf-8")
    paths["skill"].write_text(render_template("skill.md.tpl", mapping), encoding="utf-8")
    if not paths["state"].exists():
        paths["state"].write_text(render_template("state.md.tpl", mapping), encoding="utf-8")
    return paths


def resolve_auto_env(stage_cfg: dict) -> tuple[dict[str, str], dict[str, Path]]:
    paths = ensure_runtime(stage_cfg)
    env = os.environ.copy()
    model = env.get("MODEL", "").strip() or env.get("LOOP_MODEL", "").strip() or "gpt-5.3-codex-spark"
    env_default(env, "LOOP_MODEL", model)
    env_default(env, "LOOP_FALLBACK_MODEL", "gpt-5.4")
    env_default(env, "LOOP_PROMPT_FILE", str(paths["prompt"]))
    env_default(env, "LOOP_STATE_FILE", str(paths["state"]))
    env_default(env, "LOOP_LOG_DIR", str(paths["logs"]))
    env_default(env, "LOOP_SKILL_FILES", str(paths["skill"]))
    env_default(env, "LOOP_COMPLETION_SIGNAL_TEXT", stage_cfg["completion_signal"])
    env_default(env, "LOOP_PAUSE_SECONDS", "1")
    env_default(env, "LOOP_TURN_TIMEOUT_SECONDS", "7200")
    env_default(env, "LOOP_HEARTBEAT_SECONDS", "300")
    env_default(env, "LOOP_STALL_SECONDS", "120")
    env_default(env, "LOOP_RETRY_SECONDS", "10")
    env_default(env, "LOOP_FAILURE_BACKOFF_THRESHOLD", "3")
    env_default(env, "LOOP_FAILURE_BACKOFF_SECONDS", "300")
    env_default(env, "LOOP_FAILURE_STOP_THRESHOLD", "6")
    env_default(env, "LOOP_COMPLETION_SIGNAL_THRESHOLD", "3")
    return env, paths


def run_auto(stage_cfg: dict) -> int:
    env, _paths = resolve_auto_env(stage_cfg)
    return subprocess.call([str(RUNNER)], cwd=str(ROOT), env=env)


def show_auto_preview(stage_cfg: dict) -> int:
    env, paths = resolve_auto_env(stage_cfg)
    print(f"stage={stage_cfg['slug']}")
    print(f"model={env['LOOP_MODEL']}")
    print(f"fallback_model={env['LOOP_FALLBACK_MODEL']}")
    print(f"completion_signal={env['LOOP_COMPLETION_SIGNAL_TEXT']}")
    print(f"prompt={env['LOOP_PROMPT_FILE']}")
    print(f"state={env['LOOP_STATE_FILE']}")
    print(f"skill={env['LOOP_SKILL_FILES']}")
    print(f"events={paths['events']}")
    print(f"logs={env['LOOP_LOG_DIR']}")
    print("mode=dry-run")
    return 0


def _read_text(path: Path) -> str:
    if not path.exists():
        return ""
    return path.read_text(encoding="utf-8", errors="replace")


def show_status(stage_cfg: dict) -> int:
    paths = ensure_runtime(stage_cfg)
    latest_log = None
    if paths["logs"].exists():
        logs = sorted(paths["logs"].glob("*-turn-*.log"), key=lambda p: p.stat().st_mtime, reverse=True)
        if logs:
            latest_log = logs[0].name
    events_text = _read_text(paths["events"])
    completion_hits = "0"
    consecutive_failures = "0"
    for line in events_text.splitlines():
        if "completion_hits=" in line:
            completion_hits = line.split("completion_hits=", 1)[1].split()[0]
        if "consecutive_failures=" in line:
            consecutive_failures = line.split("consecutive_failures=", 1)[1].split()[0]

    state_text = _read_text(paths["state"])
    active = "(unknown)"
    recent = "(unknown)"
    blockers = "(unknown)"
    for line in state_text.splitlines():
        if line.startswith("- Current active item: "):
            active = line.split(": ", 1)[1]
            break
    if "## Recent Result" in state_text:
        after = state_text.split("## Recent Result", 1)[1].strip().splitlines()
        if after:
            recent = after[0].lstrip("- ").strip()
    if "## Blockers" in state_text:
        after = state_text.split("## Blockers", 1)[1].strip().splitlines()
        if after:
            blockers = after[0].lstrip("- ").strip()

    running = False
    try:
        ps = subprocess.check_output(["ps", "-axo", "pid,command"], text=True)
        stage = stage_cfg["slug"]
        markers = (
            f"scripts/loop/loopctl.py auto {stage}",
            f"scripts/{stage}-loop-auto.sh",
            str(paths["prompt"]),
            str(paths["state"]),
        )
        running = any(marker in ps for marker in markers)
    except Exception:
        running = False

    print(
        f"stage={stage_cfg['slug']} state={'running' if running else 'not-running'} "
        f"latest={latest_log or '(none)'} failures={consecutive_failures} completion_hits={completion_hits}"
    )
    print(f"active_item={active}")
    print(f"recent_result={recent} | blocker={blockers}")
    return 0


def follow_events(stage_cfg: dict) -> int:
    paths = ensure_runtime(stage_cfg)
    paths["events"].parent.mkdir(parents=True, exist_ok=True)
    paths["events"].touch()
    with paths["events"].open("r", encoding="utf-8", errors="replace") as f:
        f.seek(0, os.SEEK_END)
        try:
            while True:
                line = f.readline()
                if line:
                    print(line, end="")
                else:
                    time.sleep(0.5)
        except KeyboardInterrupt:
            return 0


def print_usage() -> int:
    print(
        "usage: loopctl.py <render|auto|status|events|paths> [stage] [--dry-run]",
        file=sys.stderr,
    )
    print("stage comes from the argument or LOOP_STAGE in .env", file=sys.stderr)
    return 2


def main() -> int:
    if len(sys.argv) < 2:
        return print_usage()

    cmd = sys.argv[1]
    rest = sys.argv[2:]
    dry_run = False
    if rest and rest[-1] == "--dry-run":
        dry_run = True
        rest = rest[:-1]
    if len(rest) > 1:
        return print_usage()

    apply_env_file()
    stage = rest[0] if rest else os.environ.get("LOOP_STAGE", "").strip()
    if not stage:
        print("loopctl: missing stage; pass <stage> or set LOOP_STAGE in .env", file=sys.stderr)
        return 2
    stage_cfg = load_stage(stage)

    if cmd == "render":
        paths = ensure_runtime(stage_cfg)
        print(f"rendered stage={stage} prompt={paths['prompt']} state={paths['state']} skill={paths['skill']}")
        return 0
    if cmd == "auto":
        if dry_run:
            return show_auto_preview(stage_cfg)
        return run_auto(stage_cfg)
    if dry_run:
        return print_usage()
    if cmd == "status":
        return show_status(stage_cfg)
    if cmd == "events":
        return follow_events(stage_cfg)
    if cmd == "paths":
        paths = ensure_runtime(stage_cfg)
        for key, value in paths.items():
            print(f"{key}={value}")
        return 0

    return print_usage()


if __name__ == "__main__":
    raise SystemExit(main())
