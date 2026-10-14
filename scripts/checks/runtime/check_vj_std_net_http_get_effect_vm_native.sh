#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-net-get-effects.XXXXXX")"
run_root="$check_root/run"
mkdir -p "$run_root"

binary="$VJ_ARTIFACT_ROOT/bin/vj"
positive="$repo_root/tests/misc/testStdNetHttpGetEffectPropagation.vj"
negative="$repo_root/tests/bugs/testAsyncPublicNetHttpGetBlockingCallInvalid.vj"

positive_env=(
    "VJ_STDLIB_PATH=$repo_root/stdlib"
    "VJ_STDLIB_SEMANTIC_PACK=$check_root/missing.vjsi"
    "VJ_STDLIB_MODULE_PACK_DIR=$check_root/missing-pack"
)

python3 - <<'PY' &
from http.server import BaseHTTPRequestHandler, HTTPServer

class GetHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        body = b"network-effect-body"
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, format, *args):
        pass

HTTPServer(("127.0.0.1", 18127), GetHandler).serve_forever()
PY
server_pid=$!
cleanup() {
    kill "$server_pid" 2>/dev/null || true
    wait "$server_pid" 2>/dev/null || true
}
trap cleanup EXIT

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
    raise SystemExit("GET effect test server did not start")
PY

VJ_RUN_CACHE_DIR="$run_root/positive-vm" env "${positive_env[@]}" \
    "$binary" run "$positive" >"$check_root/positive-vm.log" \
    2>"$check_root/positive-vm.stderr"

positive_native="$check_root/positive.native"
VJ_RUN_CACHE_DIR="$run_root/positive-native-build" env "${positive_env[@]}" \
    "$binary" build "$positive" --emit exe --opt 2 -o "$positive_native" \
    >"$check_root/positive-native-build.log" \
    2>"$check_root/positive-native-build.stderr"
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" env "${positive_env[@]}" \
    "$positive_native" >"$check_root/positive-native.log" \
    2>"$check_root/positive-native.stderr"

if VJ_RUN_CACHE_DIR="$run_root/negative-vm" env "${positive_env[@]}" \
    "$binary" run "$negative" >"$check_root/negative-vm.log" \
    2>"$check_root/negative-vm.stderr"; then
    echo "ERROR: VM accepted async net httpGet blocking call"
    exit 1
fi
rg -q "Blocking function cannot be called from an async function" \
    "$check_root/negative-vm.log" "$check_root/negative-vm.stderr"

if VJ_RUN_CACHE_DIR="$run_root/negative-native-build" env "${positive_env[@]}" \
    "$binary" build "$negative" --emit exe --opt 2 -o "$check_root/negative.native" \
    >"$check_root/negative-native.log" \
    2>"$check_root/negative-native.stderr"; then
    echo "ERROR: native compiler accepted async net httpGet blocking call"
    exit 1
fi
rg -q "Blocking function cannot be called from an async function" \
    "$check_root/negative-native.log" "$check_root/negative-native.stderr"

echo "VJ std.net httpGet effect: VM/native positive and blocking negative PASS"
