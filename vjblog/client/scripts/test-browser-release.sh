#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 || ! -f "$1" ]]; then
  printf 'Usage: %s /path/to/linux-x86_64-vjblog.tar.gz\n' "$0" >&2
  exit 2
fi

client="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-browser-release.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
tar -xzf "$1" -C "$work"
release="$work/vjblog"
test -x "$release/vjblog"
image="${VJBLOG_UBUNTU_IMAGE:-ubuntu:24.04}"

run_spec() (
  set -e
  local spec="$1" state container port
  state="$(mktemp -d "$work/state.XXXXXX")"
  local options=(
    --platform linux/amd64 -v "$release:/release:ro" -v "$state:/state"
    -e VJBLOG_ROOT=/state -e VJ_ENV=development
    -e VJBLOG_PUBLIC_ORIGIN=https://blog.example.test
    -e VJBLOG_RATE_LIMIT_ENABLED=0
    -e VJBLOG_RATE_LIMIT_MAX_REQUESTS=0
    -e VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS=0
  )
  docker run --rm "${options[@]}" "$image" /release/vjblog migrate
  sqlite3 "$state/data/vjblog.db" < "$client/tests/browserFixture.sql"
  container="$(docker run --rm -d "${options[@]}" -p 127.0.0.1::3101 \
    -e VJBLOG_API_HOST=0.0.0.0 "$image" /release/vjblog serve)"
  trap 'docker stop "$container" >/dev/null' EXIT
  port="$(docker port "$container" 3101 | cut -d: -f2)"
  if ! curl --fail --silent --show-error --retry 10 --retry-all-errors \
    --retry-delay 1 --max-time 2 "http://127.0.0.1:$port/health" >/dev/null; then
    docker logs "$container"
    exit 1
  fi
  VJBLOG_BROWSER_URL="http://127.0.0.1:$port" \
    VJBLOG_BROWSER_CANONICAL_ORIGIN=https://blog.example.test \
    node --test "$spec"
)

status=0
for spec in "$client"/tests/*.browser.mjs; do
  # Run each spec in a separate shell so one failure does not suppress the rest.
  set +e
  run_spec "$spec"
  result=$?
  set -e
  if [[ $result -ne 0 ]]; then status=1; fi
done
exit "$status"
