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
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

class PostHandler(BaseHTTPRequestHandler):
    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        self.rfile.read(length)
        if self.path == "/post-redirect-start":
            self.send_response(302)
            self.send_header("Location", "/post-redirect-final")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/post-redirect-final":
            body = b"post-redirect-final-body"
            self.send_response(201)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if self.path == "/post-redirect-missing":
            self.send_response(302)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/post-redirect-invalid":
            self.send_response(302)
            self.send_header("Location", "http://")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/post-redirect-cross-scheme":
            self.send_response(302)
            self.send_header("Location", "https://127.0.0.1:18127/post-redirect-final")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/post-redirect-loop":
            self.send_response(302)
            self.send_header("Location", "/post-redirect-loop")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/post-stall":
            time.sleep(2)
            return
        if self.path == "/error":
            body = b"post-non2xx-body"
            self.send_response(422)
        else:
            body = b"post-result-body"
            self.send_response(201)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, format, *args):
        pass

ThreadingHTTPServer(("127.0.0.1", 18127), PostHandler).serve_forever()
PY
SERVER_PID=$!

python3 - <<'PY'
import socket
import time

for _ in range(100):
    try:
        with socket.create_connection(("127.0.0.1", 18127), timeout=0.1):
            break
    except OSError:
        time.sleep(0.05)
else:
    raise SystemExit("POST test server did not start")
PY

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResult.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResult.vj --emit exe \
    -o "$WORK_DIR/post-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/post-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultNon2xx.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultNon2xx.vj --emit exe \
    -o "$WORK_DIR/non2xx-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/non2xx-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultInvalid.vj --emit exe \
    -o "$WORK_DIR/invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultInFlightCancellation.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultInFlightCancellation.vj --emit exe \
    -o "$WORK_DIR/inflight-cancellation-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/inflight-cancellation-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultRedirect.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultRedirect.vj --emit exe \
    -o "$WORK_DIR/redirect-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/redirect-native.out"

echo "VJ net HTTP POST Result VM-native matrix passed"
