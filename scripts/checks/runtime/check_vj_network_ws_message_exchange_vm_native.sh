#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "$0")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(VJ_ARTIFACT_CONFIGURATION=Debug "$root_dir/scripts/lib/artifacts/resolve_root.sh")}"
run_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-ws-message-exchange.XXXXXX")"
server_pid=""
cleanup() {
    if [[ -n "$server_pid" ]]; then
        kill "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -rf "$run_root"
}
trap cleanup EXIT INT TERM

cd "$root_dir"
export VJ_ARTIFACT_ROOT="$artifact_root"
export VJ_STDLIB_PATH="$root_dir/engine/vj/cpp/std"
export VJ_STDLIB_SEMANTIC_PACK="$run_root/missing.vjsi"
export VJ_STDLIB_MODULE_PACK_DIR="$run_root/missing-pack"

run_client() {
    python3 - <<'PY'
import base64
import os
import socket
import struct
import time

for _ in range(100):
    try:
        sock = socket.create_connection(("127.0.0.1", 39391), timeout=0.2)
        break
    except OSError:
        time.sleep(0.05)
else:
    raise SystemExit("WebSocket server did not start")

with sock:
    key = base64.b64encode(os.urandom(16)).decode("ascii")
    request = (
        "GET / HTTP/1.1\r\n"
        "Host: 127.0.0.1:39391\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n"
    ).encode("ascii")
    sock.sendall(request)
    response = b""
    while b"\r\n\r\n" not in response:
        chunk = sock.recv(4096)
        if not chunk:
            raise SystemExit("WebSocket handshake closed")
        response += chunk
    if not response.startswith(b"HTTP/1.1 101"):
        raise SystemExit(f"unexpected WebSocket handshake: {response!r}")

    payload = b"hello-from-client"
    mask = b"VJ01"
    masked = bytes(value ^ mask[index % 4] for index, value in enumerate(payload))
    sock.sendall(bytes((0x81, 0x80 | len(payload))) + mask + masked)

    header = sock.recv(2)
    if len(header) != 2:
        raise SystemExit("WebSocket echo frame header missing")
    length = header[1] & 0x7f
    if (header[0] & 0x0f) != 1 or length >= 126:
        raise SystemExit("unexpected WebSocket echo frame")
    echoed = b""
    while len(echoed) < length:
        chunk = sock.recv(length - len(echoed))
        if not chunk:
            raise SystemExit("WebSocket echo frame truncated")
        echoed += chunk
    if echoed != payload:
        raise SystemExit(f"unexpected WebSocket echo payload: {echoed!r}")

    close_payload = struct.pack(">H", 1000)
    close_mask = b"CL01"
    close_masked = bytes(value ^ close_mask[index % 4] for index, value in enumerate(close_payload))
    sock.sendall(bytes((0x88, 0x80 | len(close_payload))) + close_mask + close_masked)
PY
}

run_lane() {
    local lane="$1"
    local log="$run_root/$lane.log"
    if [[ "$lane" == "vm" ]]; then
        "$artifact_root/bin/vj" run tests/misc/testWebSocketMessageExchange.vj >"$log" &
    else
        "$artifact_root/bin/vj" build tests/misc/testWebSocketMessageExchange.vj \
            --emit exe -o "$run_root/ws-message-native" >"$run_root/native-build.log"
        "$run_root/ws-message-native" >"$log" &
    fi
    server_pid=$!
    run_client
    wait "$server_pid" || { cat "$log"; return 1; }
    server_pid=""
}

run_lane vm
run_lane native
echo "VJ network WS message exchange: VM/native real handshake and echo PASS"
