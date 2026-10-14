#!/usr/bin/env bash
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
exec python3 "${ROOT}/scripts/loop/loopctl.py" status stage12_1
