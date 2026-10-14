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
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import time

class StatusHandler(BaseHTTPRequestHandler):
    def do_HEAD(self):
        if self.path == "/status-stall":
            time.sleep(2)
            return
        if self.path == "/status-redirect-start":
            self.send_response(302)
            self.send_header("Location", "/status-redirect-final")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/status-redirect-final":
            self.send_response(204)
            self.end_headers()
            return
        if self.path == "/status-redirect-missing":
            self.send_response(302)
            self.end_headers()
            return
        if self.path == "/status-redirect-invalid":
            self.send_response(302)
            self.send_header("Location", "http://")
            self.end_headers()
            return
        if self.path == "/status-redirect-cross-scheme":
            self.send_response(302)
            self.send_header("Location", "https://127.0.0.1:18124/status-redirect-final")
            self.end_headers()
            return
        if self.path == "/status-redirect-loop":
            self.send_response(302)
            self.send_header("Location", "/status-redirect-loop")
            self.end_headers()
            return
        self.send_response(204)
        self.end_headers()

    def log_message(self, format, *args):
        pass

ThreadingHTTPServer(("127.0.0.1", 18124), StatusHandler).serve_forever()
PY
SERVER_PID=$!

python3 - <<'PY'
import socket
import time

for _ in range(100):
    try:
        with socket.create_connection(("127.0.0.1", 18124), timeout=0.1):
            break
    except OSError:
        time.sleep(0.05)
else:
    raise SystemExit("status test server did not start")
PY

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResult.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResult.vj --emit exe \
    -o "$WORK_DIR/status-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/status-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResultInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResultInvalid.vj --emit exe \
    -o "$WORK_DIR/invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResultInFlightCancellation.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResultInFlightCancellation.vj --emit exe \
    -o "$WORK_DIR/inflight-cancellation-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/inflight-cancellation-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResultRedirect.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResultRedirect.vj --emit exe \
    -o "$WORK_DIR/redirect-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/redirect-native.out"

echo "VJ net HTTP status Result VM-native matrix passed"
