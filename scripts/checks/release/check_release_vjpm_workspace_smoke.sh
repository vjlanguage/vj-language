#!/usr/bin/env bash
# Exercise the bundled package manager and compiler in a clean local workspace.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-bundle-root>" >&2
    exit 2
fi

bundle_root="$(cd "$1" && pwd)"
test -x "$bundle_root/bin/vj"
test -x "$bundle_root/bin/vjpm"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-workspace.XXXXXX")"
trap 'rm -rf "$smoke_root"' EXIT
workspace="$smoke_root/workspace"
mkdir -p "$smoke_root/home" "$workspace/apps/api" "$workspace/packages/domain" "$workspace/packages/store"

cat > "$workspace/vj.json" <<'EOF'
{"manifestVersion":1,"workspace":{"members":["apps/api","packages/domain","packages/store"]}}
EOF
cat > "$workspace/apps/api/vj.json" <<'EOF'
{"manifestVersion":1,"name":"api","version":"1.0.0","entry":"main.vj","exports":{".":"main.vj"},"dependencies":{"domain":{"path":"../../packages/domain"}}}
EOF
cat > "$workspace/apps/api/main.vj" <<'EOF'
import io from "std.io"
import domain from "domain"
func main() -> int { io.print(domain.message()); return 0; }
EOF
cat > "$workspace/packages/domain/vj.json" <<'EOF'
{"manifestVersion":1,"name":"domain","version":"1.2.3-beta.1+local","entry":"main.vj","exports":{".":"main.vj"},"dependencies":{"store":{"path":"../store"}}}
EOF
cat > "$workspace/packages/domain/main.vj" <<'EOF'
import store from "store"
export func message() -> string { return store.message(); }
EOF
cat > "$workspace/packages/store/vj.json" <<'EOF'
{"manifestVersion":1,"name":"store","version":"2.0.0","entry":"main.vj","exports":{".":"main.vj"}}
EOF
cat > "$workspace/packages/store/main.vj" <<'EOF'
export func message() -> string { return "workspace-chain-ok"; }
EOF

run_release_tool() {
    /usr/bin/env -i HOME="$smoke_root/home" PATH=/nonexistent VJ_CACHE="$smoke_root/cache" \
        VJ_ZIG=/nonexistent/zig ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache "$@"
}

(
    cd "$workspace"
    run_release_tool "$bundle_root/bin/vjpm" install
    test -f vj.lock
    test ! -e vj_packages
    cp vj.lock "$smoke_root/locked-before"
    run_release_tool "$bundle_root/bin/vjpm" install --frozen
    cmp -s vj.lock "$smoke_root/locked-before"
    test "$(run_release_tool "$bundle_root/bin/vj" run apps/api/main.vj)" = workspace-chain-ok
)

echo "release package workspace smoke passed: $bundle_root"
