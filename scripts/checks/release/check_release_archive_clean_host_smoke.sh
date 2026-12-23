#!/usr/bin/env bash
# Exercise vj run and checked-program build/run from an extracted archive with no PATH.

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
test -x "$bundle_root/bin/vj-run"
test -x "$bundle_root/bin/vjpm"
if [ ! -f "$bundle_root/VERSION" ]; then
    echo "clean-host archive smoke is missing VERSION" >&2
    exit 1
fi
release_identity="$(tr -d '\r\n' < "$bundle_root/VERSION")"
test ! -e "$bundle_root/libexec/vj-toolchain"
if find "$bundle_root" -type f \( -name zig -o -name zig.exe \) -print -quit | grep -q .; then
    echo "clean-host archive smoke found a bundled Zig executable" >&2
    exit 1
fi

smoke_home="$smoke_root/home"
mkdir -p "$smoke_home"
run_release_tool() {
    /usr/bin/env -i HOME="$smoke_home" PATH=/nonexistent VJ_CACHE="$smoke_root/cache" \
        VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache "$@"
}

cat > "$smoke_root/app.vj" <<'EOF'
func main() -> int {
    return 0;
}
EOF

(
    cd "$smoke_root"
    reported_version="$(run_release_tool "$bundle_root/bin/vj" --version)"
    if [ -z "$release_identity" ] || [ "${reported_version%%$'\n'*}" != "vjlanguage $release_identity" ]; then
        echo "clean-host archive CLI version does not match VERSION ($release_identity)" >&2
        exit 1
    fi
    run_release_tool "$bundle_root/bin/vj" --help >/dev/null
    test "$(run_release_tool "$bundle_root/bin/vjpm" --version)" = "vjpm $release_identity"
    run_release_tool "$bundle_root/bin/vjpm" --help >/dev/null
    if run_release_tool "$bundle_root/bin/vj" __vj_cli_contract_unknown_command__ >/dev/null 2>&1; then
        echo "release CLI accepted an unknown command" >&2
        exit 1
    fi
    run_release_tool "$bundle_root/bin/vj" run app.vj >/dev/null
    run_release_tool "$bundle_root/bin/vj" build app.vj -o native-app >/dev/null
    test -f native-app
    run_release_tool "$bundle_root/bin/vj" run native-app >/dev/null
    case "$bundle_name" in
        *-linux-*)
            run_release_tool "$bundle_root/bin/vj" build app.vj --emit executable -o native-executable >/dev/null
            test -x native-executable
            run_release_tool ./native-executable >/dev/null
            run_release_tool "$bundle_root/bin/vj" build app.vj --emit executable --aot -o native-aot-executable >/dev/null
            test -x native-aot-executable
            run_release_tool ./native-aot-executable >/dev/null
            ;;
    esac
)

bash "$(dirname "$0")/check_release_stage_content_contract.sh" "$bundle_root"
bash "$(dirname "$0")/check_release_vjpm_workspace_smoke.sh" "$bundle_root"

echo "release archive clean-host smoke passed: $archive_path"
