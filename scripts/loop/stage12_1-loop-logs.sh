#!/usr/bin/env bash
set -euo pipefail

ROOT="$(git rev-parse --show-toplevel)"
LOG_DIR="$(python3 "${ROOT}/scripts/loop/loopctl.py" paths stage12_1 | awk -F= '$1=="logs" { print $2 }')"

latest_turn_log="$(ls -1t "${LOG_DIR}"/*-turn-*.log 2>/dev/null | head -n 1 || true)"
if [[ -z "${latest_turn_log}" ]]; then
  echo "stage12_1-loop-logs: no stage12_1 turn log yet in ${LOG_DIR}" >&2
  exit 1
fi

exec tail -f "${latest_turn_log}"
