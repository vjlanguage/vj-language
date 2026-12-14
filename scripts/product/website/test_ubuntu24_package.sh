#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    printf 'Usage: %s PACKAGE.tar.gz\n' "$0" >&2
    exit 2
fi

archive="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
test -f "$archive"
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
image="${VJ_WEBSITE_UBUNTU_IMAGE:-ubuntu:24.04}"

docker run --rm -i --platform linux/amd64 -v "$archive:/bundle.tar.gz:ro" \
    -v "$repo_root:/workspace:ro" "$image" bash -s <<'UBUNTU'
set -euo pipefail
if ! command -v nginx >/dev/null || ! command -v node >/dev/null || ! command -v npm >/dev/null; then
    export DEBIAN_FRONTEND=noninteractive
    apt-get update
    apt-get install -y --no-install-recommends nginx curl apache2-utils python3 libcurl4t64 ca-certificates nodejs npm
fi
if [[ ! -d /opt/playwright/node_modules/playwright ]]; then
    npm install --prefix /opt/playwright playwright@1.56.1
fi
export PLAYWRIGHT_BROWSERS_PATH="${PLAYWRIGHT_BROWSERS_PATH:-/ms-playwright}"
if [[ ! -d "$PLAYWRIGHT_BROWSERS_PATH/chromium-1194" ]]; then
    node /opt/playwright/node_modules/playwright/cli.js install --with-deps chromium
fi
export PLAYWRIGHT_PATH=/opt/playwright/node_modules/playwright
export CHROME_PATH="$(find "$PLAYWRIGHT_BROWSERS_PATH" -type f -name chrome -print -quit)"
export CHROMIUM_EXECUTABLE_PATH="$CHROME_PATH"
test -x "$CHROME_PATH"
mkdir -p /opt/vj-website
tar -xzf /bundle.tar.gz -C /tmp
cp -a /tmp/vj-website/. /opt/vj-website/
install -m 0644 /opt/vj-website/deploy/nginx.conf /etc/nginx/sites-available/default

mkdir -p /tmp/oss-fixture
python3 -u /workspace/website/api/tests/serve_oss_fixture.py /tmp/oss-fixture >/tmp/oss-env.sh &
oss_pid=$!
oss_ready=false
for attempt in $(seq 1 60); do
    if grep -q '^export WEBSITE_OSS_ENDPOINT=' /tmp/oss-env.sh 2>/dev/null; then
        oss_ready=true
        break
    fi
    sleep 1
done
test "$oss_ready" = true
source /tmp/oss-env.sh

export WEBSITE_API_ADMIN_USERNAME=acceptance
export WEBSITE_API_ADMIN_PASSWORD_HASH="$(htpasswd -nbBC 10 acceptance 'temporary-package-acceptance-password' | cut -d: -f2-)"
export WEBSITE_API_DB=/tmp/website-acceptance.sqlite3
export WEBSITE_API_PORT=8787
export WEBSITE_API_SECURE_COOKIE=0
export WEBSITE_API_ORIGIN=http://127.0.0.1:8080
/opt/vj-website/vj-website serve >/tmp/vj-website-api.log 2>&1 &
api_pid=$!
nginx
cleanup() {
    kill "$oss_pid" 2>/dev/null || true
    wait "$oss_pid" 2>/dev/null || true
    kill "$api_pid" 2>/dev/null || true
    nginx -s quit 2>/dev/null || true
}
trap cleanup EXIT

ready=false
for attempt in $(seq 1 60); do
    if curl --fail --silent http://127.0.0.1:8080/api/health >/tmp/health.json; then
        ready=true
        break
    fi
    sleep 1
done
test "$ready" = true
for port in 8080 8787; do
    origin="http://127.0.0.1:$port"
    curl --fail --silent "$origin/llms.txt" | cmp - /opt/vj-website/web/frontend/llms.txt
    for route in / /features /api /releases/v1.2.3; do
        curl --fail --silent "$origin$route" | cmp - /opt/vj-website/web/frontend/index.html
    done
    for route in /admin /admin/ /admin/posts /admin/posts/new /admin/posts/fixture-id \
        /admin/resources /admin/releases/new /admin/pages/home/zh /admin/pages/home/en/; do
        curl --location --fail --silent "$origin$route" | cmp - /opt/vj-website/web/admin/index.html
    done
    for route in /admin/assets/missing.js /admin/missing.js /assets/missing.css /api/public/missing; do
        test "$(curl --silent --output /dev/null --write-out '%{http_code}' "$origin$route")" = 404
    done
    admin_asset="$(sed -n 's/.*src="\([^"]*\.js\)".*/\1/p' /opt/vj-website/web/admin/index.html | head -n 1)"
    public_asset="$(sed -n 's/.*src="\([^"]*\.js\)".*/\1/p' /opt/vj-website/web/frontend/index.html | head -n 1)"
    test -n "$admin_asset" && test -n "$public_asset"
    curl --fail --silent "$origin$admin_asset" | cmp - "/opt/vj-website/web/admin/${admin_asset#/admin/}"
    curl --fail --silent "$origin$public_asset" | cmp - "/opt/vj-website/web/frontend/${public_asset#/}"
done
curl --fail --silent http://127.0.0.1:8080/api/public/pages/home/en >/tmp/home.json
curl --fail --silent --cookie-jar /tmp/cookies -H 'Content-Type: application/json' \
    --data '{"username":"acceptance","password":"temporary-package-acceptance-password"}' \
    http://127.0.0.1:8080/api/admin/login >/tmp/login.json
curl --fail --silent --cookie /tmp/cookies http://127.0.0.1:8080/api/admin/session >/tmp/session.json
curl --fail --silent --cookie /tmp/cookies http://127.0.0.1:8080/api/admin/site/en >/tmp/site.json
python3 - <<'PY'
import json
from pathlib import Path

site_path = Path('/tmp/site.json')
site = json.loads(site_path.read_text())
site['copyright'] = '© <strong>VJ Language</strong>'
site['securityDeclaration'] = '<a href="https://example.test/security">Security</a>'
site_path.write_text(json.dumps(site))
PY
curl --fail --silent --cookie /tmp/cookies -H 'Content-Type: application/json' \
    --data-binary @/tmp/site.json -X PUT http://127.0.0.1:8080/api/admin/site/en >/tmp/saved-site.json
curl --fail --silent http://127.0.0.1:8080/api/public/site/en >/tmp/public-site.json
python3 - <<'PY'
import json

public_site = json.load(open('/tmp/public-site.json'))
assert public_site['copyright'] == '© <strong>VJ Language</strong>'
assert public_site['securityDeclaration'] == '<a href="https://example.test/security">Security</a>'
print('Ubuntu 24.04 website package HTTP acceptance passed: public site, admin routes, API health, login/session, CMS HTML footer roundtrip')
PY
WEBSITE_ORIGIN=http://127.0.0.1:8080 \
node /workspace/website/scripts/check-public-browser.cjs
ADMIN_ORIGIN=http://127.0.0.1:8080 \
OSS_ORIGIN="$WEBSITE_OSS_ENDPOINT" \
ADMIN_USERNAME=acceptance \
ADMIN_PASSWORD=temporary-package-acceptance-password \
ADMIN_EVIDENCE_DIRECTORY=/tmp/website-browser-evidence \
node /workspace/website/admin/tests/check-cms-browser.cjs
kill "$oss_pid" 2>/dev/null || true
wait "$oss_pid" 2>/dev/null || true
python3 - <<'PY'
import json
from pathlib import Path

result = json.loads(Path('/tmp/oss-fixture/result.json').read_text())
assert result['privatePutCount'] >= 3, result
assert all(acl == 'private' for _, _, acl in result['privatePuts']), result
assert result['presignedRequests'] == [], result
assert result['copies'] == [], result
print(f"Ubuntu 24.04 website package browser E2E passed: admin route refresh, CMS journeys, {result['privatePutCount']} private OSS uploads; no browser OSS requests")
PY
UBUNTU
