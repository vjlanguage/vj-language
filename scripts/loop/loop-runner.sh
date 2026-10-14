#!/usr/bin/env bash
set -euo pipefail

ROOT="$(git rev-parse --show-toplevel)"
PROMPT_FILE="${LOOP_PROMPT_FILE:-${ROOT}/scripts/loop/stage9-loop.prompt.txt}"
MODEL="${LOOP_MODEL:-gpt-5.3-codex-spark}"
MODEL="${MODEL,,}"
FALLBACK_MODEL="${LOOP_FALLBACK_MODEL:-gpt-5.4}"
FALLBACK_MODEL="${FALLBACK_MODEL,,}"
LOG_DIR="${LOOP_LOG_DIR:-${ROOT}/logs/stage9-loop}"
EVENTS_LOG="${LOG_DIR}/$(basename "${LOG_DIR}")-events.log"
STATE_FILE="${LOOP_STATE_FILE:-${ROOT}/scripts/loop/stage9-loop-state.md}"
PAUSE_SECONDS="${LOOP_PAUSE_SECONDS:-1}"
TURN_TIMEOUT_SECONDS="${LOOP_TURN_TIMEOUT_SECONDS:-7200}"
HEARTBEAT_SECONDS="${LOOP_HEARTBEAT_SECONDS:-300}"
STALL_SECONDS="${LOOP_STALL_SECONDS:-120}"
RETRY_SECONDS="${LOOP_RETRY_SECONDS:-10}"
FAILURE_BACKOFF_THRESHOLD="${LOOP_FAILURE_BACKOFF_THRESHOLD:-3}"
FAILURE_BACKOFF_SECONDS="${LOOP_FAILURE_BACKOFF_SECONDS:-300}"
FAILURE_STOP_THRESHOLD="${LOOP_FAILURE_STOP_THRESHOLD:-6}"
COMPLETION_SIGNAL_THRESHOLD="${LOOP_COMPLETION_SIGNAL_THRESHOLD:-3}"
COMPLETION_SIGNAL_TEXT="${LOOP_COMPLETION_SIGNAL_TEXT:-STAGE9_COMPLETE}"
LOG_CHECK_SCRIPT="${LOOP_LOG_CHECK_SCRIPT:-${ROOT}/scripts/loop/stage9-loop-log-check.py}"

mkdir -p "${LOG_DIR}"
touch "${EVENTS_LOG}"

if [[ -t 1 ]]; then
  RESET=$'\033[0m'
  BOLD=$'\033[1m'
  CYAN=$'\033[36m'
  GREEN=$'\033[32m'
  YELLOW=$'\033[33m'
  RED=$'\033[31m'
  MAGENTA=$'\033[35m'
else
  RESET=""
  BOLD=""
  CYAN=""
  GREEN=""
  YELLOW=""
  RED=""
  MAGENTA=""
fi

if [[ ! -f "${PROMPT_FILE}" ]]; then
  echo "loop-runner: missing prompt file: ${PROMPT_FILE}" >&2
  exit 1
fi

if [[ ! -f "${LOG_CHECK_SCRIPT}" ]]; then
  echo "loop-runner: missing log check script: ${LOG_CHECK_SCRIPT}" >&2
  exit 1
fi

run_turn() {
  local turn="$1"
  local stamp
  local log_file
  local status

  stamp="$(date +%Y%m%d-%H%M%S)"
  log_file="${LOG_DIR}/${stamp}-turn-${turn}.log"

  set +e
  {
    printf '%s=== loop turn %s ===%s\n' "${BOLD}${CYAN}" "${turn}" "${RESET}"
    printf '%stimestamp:%s %s\n' "${MAGENTA}" "${RESET}" "${stamp}"
    printf '%smodel:%s %s\n' "${GREEN}" "${RESET}" "${MODEL}"
    printf '%sfallback model:%s %s\n' "${GREEN}" "${RESET}" "${FALLBACK_MODEL}"
    printf '%sroot:%s %s\n' "${CYAN}" "${RESET}" "${ROOT}"
    printf '%sstate:%s %s\n' "${MAGENTA}" "${RESET}" "${STATE_FILE}"
    printf '%sturn timeout:%s %s seconds\n' "${YELLOW}" "${RESET}" "${TURN_TIMEOUT_SECONDS}"
    printf '%sheartbeat interval:%s %s seconds\n' "${YELLOW}" "${RESET}" "${HEARTBEAT_SECONDS}"
    printf '%sstall watchdog:%s %s seconds\n' "${YELLOW}" "${RESET}" "${STALL_SECONDS}"
    printf '\n'
    python3 "${ROOT}/scripts/loop/stage9-loop-turn.py" \
      "${MODEL}" \
      "${ROOT}" \
      "${PROMPT_FILE}" \
      "${TURN_TIMEOUT_SECONDS}" \
      "${HEARTBEAT_SECONDS}" \
      "${STALL_SECONDS}"
  } 2>&1 | tee "${log_file}"
  status="${PIPESTATUS[0]}"
  set -e

  LAST_TURN_LOG_FILE="${log_file}"
  printf '\n%s[loop-runner]%s wrote log: %s\n' "${GREEN}" "${RESET}" "${log_file}"
  return "${status}"
}

turn_has_completion_signal() {
  python3 "${LOG_CHECK_SCRIPT}" completion "$1" "$2"
}

turn_requests_model_fallback() {
  python3 "${LOG_CHECK_SCRIPT}" fallback "$1"
}

turn_has_policy_drift() {
  python3 "${LOG_CHECK_SCRIPT}" drift "$1" "${STATE_FILE}"
}

state_is_complete() {
  python3 "${LOG_CHECK_SCRIPT}" state_complete "${EVENTS_LOG}" "${STATE_FILE}"
}

if state_is_complete; then
  printf '%sevent=already_complete level=INFO%s state=%s timestamp=%s\n' \
    "${GREEN}${BOLD}" "${RESET}" \
    "${STATE_FILE}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
  printf '\n%s[loop-runner]%s queue already complete; stopping without launching a new turn\n' \
    "${GREEN}${BOLD}" "${RESET}"
  exit 0
fi

turn=1
consecutive_failures=0
completion_hits=0
while true; do
  if run_turn "${turn}"; then
    if turn_has_policy_drift "${LAST_TURN_LOG_FILE}"; then
      printf '%sevent=drift level=ALERT%s turn=%s log=%s timestamp=%s\n' \
        "${RED}${BOLD}" "${RESET}" \
        "${turn}" "${LAST_TURN_LOG_FILE}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      printf '\n%s[loop-runner]%s policy drift detected; stopping loop for manual correction\n' \
        "${RED}${BOLD}" "${RESET}"
      exit 1
    fi

    consecutive_failures=0
    if state_is_complete; then
      printf '%sevent=state_complete level=INFO%s turn=%s state=%s timestamp=%s\n' \
        "${GREEN}${BOLD}" "${RESET}" \
        "${turn}" "${STATE_FILE}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      printf '\n%s[loop-runner]%s state is complete after turn %s; stopping loop\n' \
        "${GREEN}${BOLD}" "${RESET}" "${turn}"
      exit 0
    fi
    if turn_has_completion_signal "${LAST_TURN_LOG_FILE}" "${COMPLETION_SIGNAL_TEXT}"; then
      completion_hits=$((completion_hits + 1))
      printf '%sevent=complete level=INFO%s turn=%s completion_hits=%s threshold=%s signal_text=%s timestamp=%s\n' \
        "${GREEN}${BOLD}" "${RESET}" \
        "${turn}" "${completion_hits}" "${COMPLETION_SIGNAL_THRESHOLD}" "${COMPLETION_SIGNAL_TEXT}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      if [[ "${completion_hits}" -ge "${COMPLETION_SIGNAL_THRESHOLD}" ]]; then
        printf '\n%s[loop-runner]%s completion signal threshold reached (%s/%s); stopping loop\n' \
          "${GREEN}${BOLD}" "${RESET}" "${completion_hits}" "${COMPLETION_SIGNAL_THRESHOLD}"
        exit 0
      fi
    else
      completion_hits=0
    fi
    turn=$((turn + 1))
    sleep "${PAUSE_SECONDS}"
  else
    status="$?"
    if turn_requests_model_fallback "${LAST_TURN_LOG_FILE}"; then
      if [[ "${MODEL}" != "${FALLBACK_MODEL}" ]]; then
        printf '%sevent=model_fallback level=ALERT%s turn=%s from=%s to=%s status=%s timestamp=%s\n' \
          "${YELLOW}${BOLD}" "${RESET}" \
          "${turn}" "${MODEL}" "${FALLBACK_MODEL}" "${status}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
        printf '\n%s[loop-runner]%s model failure detected; switching from %s to %s\n' \
          "${YELLOW}${BOLD}" "${RESET}" "${MODEL}" "${FALLBACK_MODEL}"
        MODEL="${FALLBACK_MODEL}"
        sleep "${RETRY_SECONDS}"
        continue
      fi
    fi

    if [[ "${status}" -eq 125 ]]; then
      printf '%sevent=stall level=ALERT%s turn=%s status=%s retry_seconds=%s timestamp=%s\n' \
        "${RED}${BOLD}" "${RESET}" \
        "${turn}" "${status}" "${RETRY_SECONDS}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      printf '\n%s[loop-runner]%s stall watchdog fired; restarting next turn after %ss\n' \
        "${YELLOW}${BOLD}" "${RESET}" "${RETRY_SECONDS}"
      turn=$((turn + 1))
      sleep "${RETRY_SECONDS}"
      continue
    fi

    consecutive_failures=$((consecutive_failures + 1))
    completion_hits=0
    if [[ "${consecutive_failures}" -ge "${FAILURE_STOP_THRESHOLD}" ]]; then
      printf '%sevent=halt level=ALERT%s turn=%s status=%s consecutive_failures=%s stop_threshold=%s timestamp=%s\n' \
        "${RED}${BOLD}" "${RESET}" \
        "${turn}" "${status}" "${consecutive_failures}" "${FAILURE_STOP_THRESHOLD}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      printf '\n%s[loop-runner]%s failure threshold reached (%s/%s); manual intervention required\n' \
        "${RED}${BOLD}" "${RESET}" "${consecutive_failures}" "${FAILURE_STOP_THRESHOLD}"
      exit 1
    fi
    if [[ "${consecutive_failures}" -ge "${FAILURE_BACKOFF_THRESHOLD}" ]]; then
      printf '%sevent=backoff level=ALERT%s turn=%s status=%s consecutive_failures=%s delay_seconds=%s timestamp=%s\n' \
        "${RED}${BOLD}" "${RESET}" \
        "${turn}" "${status}" "${consecutive_failures}" "${FAILURE_BACKOFF_SECONDS}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      sleep "${FAILURE_BACKOFF_SECONDS}"
    else
      printf '%sevent=retry level=ALERT%s turn=%s status=%s consecutive_failures=%s delay_seconds=%s timestamp=%s\n' \
        "${YELLOW}${BOLD}" "${RESET}" \
        "${turn}" "${status}" "${consecutive_failures}" "${RETRY_SECONDS}" "$(date +%Y%m%d-%H%M%S)" | tee -a "${EVENTS_LOG}"
      sleep "${RETRY_SECONDS}"
    fi
  fi
done
