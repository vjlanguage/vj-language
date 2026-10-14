#!/usr/bin/env bash
set -euo pipefail

ROOT="$(git rev-parse --show-toplevel)"
LOG_DIR="$(python3 "${ROOT}/scripts/loop/loopctl.py" paths stage9 | awk -F= '$1=="logs" { print $2 }')"

if [[ ! -d "${LOG_DIR}" ]]; then
  echo "stage9-loop-logs: no log directory yet: ${LOG_DIR}" >&2
  exit 1
fi

latest_log="$(ls -1t "${LOG_DIR}"/*.log 2>/dev/null | head -n 1 || true)"
if [[ -z "${latest_log}" ]]; then
  echo "stage9-loop-logs: no logs found in ${LOG_DIR}" >&2
  exit 1
fi

exec tail -f "${latest_log}"
