#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../../.." && pwd)"
VJ_BINARY="${VJ_VJ_BINARY:-$(./scripts/lib/artifacts/resolve_root.sh)/bin/vj}"
ARTIFACT_ROOT="${VJ_ARTIFACT_ROOT:-$(./scripts/lib/artifacts/resolve_root.sh)}"
RUN_CACHE="$(mktemp -d)"
WORK_DIR="$(mktemp -d)"
SOURCE_PACK_ROOT="$(mktemp -d)"
SERVER_PID=""

cleanup() {
    if [[ -n "$SERVER_PID" ]]; then
        kill "$SERVER_PID" 2>/dev/null || true
        wait "$SERVER_PID" 2>/dev/null || true
    fi
    rm -rf "$RUN_CACHE" "$WORK_DIR" "$SOURCE_PACK_ROOT"
}
trap cleanup EXIT

cd "$ROOT_DIR"
export VJ_STDLIB_SEMANTIC_PACK="$SOURCE_PACK_ROOT/missing.vjsi"
export VJ_STDLIB_MODULE_PACK_DIR="$SOURCE_PACK_ROOT/missing-pack"

python3 - <<'PY' &
import socket

with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as server:
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", 18133))
    server.listen()
    while True:
        connection, _ = server.accept()
        with connection:
            request = b""
            while b"\r\n\r\n" not in request:
                chunk = connection.recv(4096)
                if not chunk:
                    break
                request += chunk
            if b"PUT /malformed " in request:
                connection.sendall(
                    b"HTTP/1.1 200 OK\r\nContent-Length: nope\r\n\r\n")
PY
SERVER_PID=$!

python3 - <<'PY'
import socket
import time

for _ in range(100):
    try:
        with socket.create_connection(("127.0.0.1", 18133), timeout=0.1):
            break
    except OSError:
        time.sleep(0.05)
else:
    raise SystemExit("malformed request test server did not start")
PY

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpRequestResultMalformed.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpRequestResultMalformed.vj --emit exe \
    -o "$WORK_DIR/malformed-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/malformed-native.out"

echo "VJ net HTTP request malformed Result VM-native matrix passed"
