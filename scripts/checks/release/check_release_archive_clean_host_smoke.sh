#!/usr/bin/env bash
# Exercise vj run and native vj build from an extracted archive with no PATH.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-archive.tar.gz>" >&2
    exit 2
fi

archive_path="$1"
test -f "$archive_path"
case "$archive_path" in
    *.tar.gz) ;;
    *) echo "release archive must use .tar.gz: $archive_path" >&2; exit 1 ;;
esac

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-clean-host.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

bundle_name="$(tar -tzf "$archive_path" | awk -F/ 'NR == 1 { print $1 }')"
test -n "$bundle_name"
tar -C "$smoke_root" -xzf "$archive_path"
bundle_root="$smoke_root/$bundle_name"
test -x "$bundle_root/bin/vj"
test ! -e "$bundle_root/libexec/vj-toolchain"
if find "$bundle_root" -type f \( -name zig -o -name zig.exe \) -print -quit | grep -q .; then
    echo "clean-host archive smoke found a bundled Zig executable" >&2
    exit 1
fi

smoke_home="$smoke_root/home"
mkdir -p "$smoke_home"
run_release_tool() {
    /usr/bin/env -i HOME="$smoke_home" PATH=/nonexistent VJ_CACHE="$smoke_root/cache" \
        VJ_USE_SYSTEM_LINKER=1 VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache "$@"
}

cat > "$smoke_root/app.vj" <<'EOF'
func main() -> int {
    return 0;
}
EOF

cat > "$smoke_root/workflow-retry.vj" <<'EOF'
func flaky() {}

func release() {
    retry max 3:
        flaky
}
EOF

(
    cd "$smoke_root"
    run_release_tool "$bundle_root/bin/vj" --version >/dev/null
    run_release_tool "$bundle_root/bin/vj" --help >/dev/null
    run_release_tool "$bundle_root/bin/vjc" --version >/dev/null
    run_release_tool "$bundle_root/bin/vjbuild" --version >/dev/null
    run_release_tool "$bundle_root/bin/vjfmt" --version >/dev/null
    run_release_tool "$bundle_root/bin/vjdoc" --version >/dev/null
    if run_release_tool "$bundle_root/bin/vj" __vj_cli_contract_unknown_command__ >/dev/null 2>&1; then
        echo "release CLI accepted an unknown command" >&2
        exit 1
    fi
    run_release_tool "$bundle_root/bin/vj" run app.vj >/dev/null
    run_release_tool "$bundle_root/bin/vj" build app.vj -o native-app >/dev/null
    run_release_tool "$smoke_root/native-app" >/dev/null

    workflow_database="$smoke_root/workflow.sqlite"
    run_release_tool "$bundle_root/bin/vj" workflow "$workflow_database" 300 \
        publish portable 1 >/dev/null
    run_release_tool "$bundle_root/bin/vj" workflow "$workflow_database" 300 \
        start portable-run portable 1 >/dev/null
    run_release_tool "$bundle_root/bin/vj" workflow "$workflow_database" 300 \
        observe portable-run >/dev/null
    run_release_tool "$bundle_root/bin/vj" workflow "$workflow_database" 300 \
        health >/dev/null
    run_release_tool "$bundle_root/bin/vj" workflow "$workflow_database" 310 \
        cancel portable-run >/dev/null
    run_release_tool "$bundle_root/bin/vj" workflow "$workflow_database" 310 \
        health >/dev/null

)

echo "release archive clean-host smoke passed: $archive_path"
