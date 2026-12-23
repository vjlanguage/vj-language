#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    printf 'Usage: %s PACKAGE.tar.gz\n' "$0" >&2
    exit 2
fi

archive="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
test -f "$archive"
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
python3 "$script_dir/check_artifact.py" "$archive"
image="${VJ_REGISTRY_UBUNTU_IMAGE:-ubuntu:24.04}"

docker run --rm -i --platform linux/amd64 -v "$archive:/bundle.tar.gz:ro" \
    "$image" bash -s <<'UBUNTU'
set -euo pipefail
test "$(uname -m)" = x86_64
export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends nginx curl python3 libcurl4t64 ca-certificates
mkdir -p /opt/vj-registry
tar -xzf /bundle.tar.gz -C /tmp
cp -a /tmp/vj-registry/. /opt/vj-registry/
install -m 0644 /opt/vj-registry/deploy/nginx.conf /etc/nginx/sites-available/vj-registry
ln -s /etc/nginx/sites-available/vj-registry /etc/nginx/sites-enabled/vj-registry
nginx -t

export VJ_REGISTRY_DB=/tmp/registry-acceptance.sqlite3
export VJ_REGISTRY_PORT=8797
export VJ_REGISTRY_OPERATOR_TOKEN=acceptance-only-token
/opt/vj-registry/bin/vj-run --no-env /opt/vj-registry/program/registry-api.vjp >/tmp/registry-api.log 2>&1 &
api_pid=$!
nginx
cleanup() {
    kill "$api_pid" 2>/dev/null || true
    wait "$api_pid" 2>/dev/null || true
    nginx -s quit 2>/dev/null || true
}
trap cleanup EXIT

ready=false
for attempt in $(seq 1 60); do
    if curl --fail --silent http://127.0.0.1:8081/api/health >/tmp/health.json; then
        ready=true
        break
    fi
    sleep 1
done
if [[ "$ready" != true ]]; then
    cat /tmp/registry-api.log >&2
    exit 1
fi
curl --fail --silent http://127.0.0.1:8081/api/v1/packages >/tmp/packages.json
curl --fail --silent http://127.0.0.1:8081/ | cmp - /opt/vj-registry/web/index.html
curl --fail --silent http://127.0.0.1:8081/llms.txt | cmp - /opt/vj-registry/web/llms.txt
curl --fail --silent http://127.0.0.1:8081/agent-install.txt | cmp - /opt/vj-registry/web/agent-install.txt
asset="$(sed -n 's/.*src="\([^"]*\.js\)".*/\1/p' /opt/vj-registry/web/index.html | head -n 1)"
test -n "$asset"
curl --fail --silent "http://127.0.0.1:8081$asset" | cmp - "/opt/vj-registry/web/${asset#/}"
python3 - <<'PY'
import json
from pathlib import Path

assert json.loads(Path('/tmp/health.json').read_text()) == {'ok': True}
catalog = json.loads(Path('/tmp/packages.json').read_text())
assert catalog['items'] == [], catalog
print('Ubuntu 24.04 registry package HTTP acceptance passed: API health, empty catalog, React entry, asset and agent guides')
PY
UBUNTU
