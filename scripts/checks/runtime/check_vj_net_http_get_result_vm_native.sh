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

class GetHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/stall":
            time.sleep(2)
            return
        if self.path == "/redirect-start":
            self.send_response(302)
            self.send_header("Location", "/redirect-final")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/redirect-final":
            body = b"redirect-final-body"
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if self.path == "/redirect-missing":
            self.send_response(302)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/redirect-invalid":
            self.send_response(302)
            self.send_header("Location", "http://")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/redirect-cross-scheme":
            self.send_response(302)
            self.send_header("Location", "https://127.0.0.1:18125/redirect-final")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/redirect-loop":
            self.send_response(302)
            self.send_header("Location", "/redirect-loop")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        if self.path == "/body-too-large":
            self.send_response(200)
            self.send_header("Content-Length", str(1024 * 1024 + 1))
            self.end_headers()
            return
        if self.path == "/error":
            body = b"network-non2xx-body"
            self.send_response(404)
        else:
            body = b"network-result-body"
            self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        if self.path == "/post-stall":
            time.sleep(2)
            return
        if self.path == "/post-body-too-large":
            self.send_response(200)
            self.send_header("Content-Length", str(1024 * 1024 + 1))
            self.end_headers()
            return
        length = int(self.headers.get("Content-Length", "0"))
        self.rfile.read(length)
        body = b"post-timeout-body"
        self.send_response(201)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_PUT(self):
        if self.path == "/request-stall":
            time.sleep(2)
            return
        if self.path == "/request-body-too-large":
            self.send_response(200)
            self.send_header("Content-Length", str(1024 * 1024 + 1))
            self.end_headers()
            return
        length = int(self.headers.get("Content-Length", "0"))
        self.rfile.read(length)
        body = b"request-timeout-body"
        self.send_response(202)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_HEAD(self):
        if self.path == "/status-stall":
            time.sleep(2)
            return
        self.send_response(204)
        self.end_headers()

    def log_message(self, format, *args):
        pass

ThreadingHTTPServer(("127.0.0.1", 18125), GetHandler).serve_forever()
PY
SERVER_PID=$!

python3 - <<'PY'
import socket
import time

for _ in range(100):
    try:
        with socket.create_connection(("127.0.0.1", 18125), timeout=0.1):
            break
    except OSError:
        time.sleep(0.05)
else:
    raise SystemExit("GET test server did not start")
PY

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResult.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResult.vj --emit exe \
    -o "$WORK_DIR/get-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/get-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultNon2xx.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultNon2xx.vj --emit exe \
    -o "$WORK_DIR/non2xx-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/non2xx-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultInvalid.vj --emit exe \
    -o "$WORK_DIR/invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultTimeout.vj --emit exe \
    -o "$WORK_DIR/timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/post-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/post-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/post-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/post-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpPostResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpPostResultTimeout.vj --emit exe \
    -o "$WORK_DIR/post-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/post-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpRequestResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpRequestResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/request-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/request-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpRequestResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpRequestResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/request-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/request-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpRequestResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpRequestResultTimeout.vj --emit exe \
    -o "$WORK_DIR/request-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/request-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/status-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/status-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/status-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/status-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpStatusResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpStatusResultTimeout.vj --emit exe \
    -o "$WORK_DIR/status-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/status-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpGetResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpGetResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-get-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-get-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpGetResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpGetResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/std-http-get-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-get-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpGetResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpGetResultTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-get-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-get-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpPostResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpPostResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-post-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-post-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpPostResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpPostResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/std-http-post-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-post-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpPostResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpPostResultTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-post-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-post-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpRequestResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpRequestResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-request-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-request-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpRequestResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpRequestResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/std-http-request-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-request-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpRequestResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpRequestResultTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-request-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-request-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpStatusResultWithTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpStatusResultWithTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-status-timeout-success-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-status-timeout-success-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpStatusResultWithTimeoutInvalid.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpStatusResultWithTimeoutInvalid.vj --emit exe \
    -o "$WORK_DIR/std-http-status-timeout-invalid-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-status-timeout-invalid-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testStdHttpStatusResultTimeout.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testStdHttpStatusResultTimeout.vj --emit exe \
    -o "$WORK_DIR/std-http-status-timeout-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/std-http-status-timeout-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultCancellation.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultCancellation.vj --emit exe \
    -o "$WORK_DIR/cancellation-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/cancellation-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultInFlightCancellation.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultInFlightCancellation.vj --emit exe \
    -o "$WORK_DIR/inflight-cancellation-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/inflight-cancellation-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpResultBodyLimit.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpResultBodyLimit.vj --emit exe \
    -o "$WORK_DIR/body-limit-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/body-limit-native.out"

VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" run tests/misc/testNetHttpGetResultRedirect.vj
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" VJ_RUN_CACHE_DIR="$RUN_CACHE" \
    "$VJ_BINARY" build tests/misc/testNetHttpGetResultRedirect.vj --emit exe \
    -o "$WORK_DIR/redirect-native.out"
VJ_ARTIFACT_ROOT="$ARTIFACT_ROOT" "$WORK_DIR/redirect-native.out"

echo "VJ net HTTP GET Result VM-native matrix passed"
