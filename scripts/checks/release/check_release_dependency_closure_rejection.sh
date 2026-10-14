#!/usr/bin/env bash
# Prove the release dependency-closure gate rejects a simulated host LLVM path.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi

stage_root="$1"
test -x "$stage_root/bin/vj"
repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
mock_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-closure-rejection.XXXXXX")"
output_file="$mock_root/closure-output.txt"
cleanup() {
    rm -rf "$mock_root"
}
trap cleanup EXIT

case "$(uname -s)" in
    Darwin)
        real_tool="$(command -v otool)"
        tool_name="otool"
        expected_message="build-machine dependency leaked"
        cat > "$mock_root/$tool_name" <<'EOF'
#!/usr/bin/env bash
if [ "$1" = "-L" ] && [ "$2" = "$VJ_RELEASE_LEAK_ARTIFACT" ]; then
    printf '%s:\n\t/opt/homebrew/opt/llvm/lib/libLLVM.dylib (compatibility version 1.0.0, current version 1.0.0)\n' "$2"
    exit 0
fi
exec "$VJ_RELEASE_REAL_DEPENDENCY_TOOL" "$@"
EOF
        ;;
    Linux)
        real_tool="$(command -v ldd)"
        tool_name="ldd"
        expected_message="unresolved or build-machine dependency leaked"
        cat > "$mock_root/$tool_name" <<'EOF'
#!/usr/bin/env bash
if [ "$1" = "$VJ_RELEASE_LEAK_ARTIFACT" ]; then
    printf '%s:\n\tlibLLVM.so => /opt/vj-build-host/lib/libLLVM.so (0x0000000000000000)\n' "$1"
    exit 0
fi
exec "$VJ_RELEASE_REAL_DEPENDENCY_TOOL" "$@"
EOF
        ;;
    *)
        echo "unsupported dependency-closure rejection host: $(uname -s)" >&2
        exit 1
        ;;
esac
chmod +x "$mock_root/$tool_name"

set +e
PATH="$mock_root:$PATH" \
VJ_RELEASE_LEAK_ARTIFACT="$stage_root/bin/vj" \
VJ_RELEASE_REAL_DEPENDENCY_TOOL="$real_tool" \
bash "$repo_root/scripts/checks/release/check_release_stage_dependency_closure.sh" "$stage_root" >"$output_file" 2>&1
status=$?
set -e

if [ "$status" -eq 0 ]; then
    echo "dependency closure accepted a simulated host LLVM path" >&2
    exit 1
fi
if ! grep -F "$expected_message" "$output_file" >/dev/null; then
    cat "$output_file" >&2
    echo "dependency closure rejected the simulated path for an unexpected reason" >&2
    exit 1
fi

echo "release dependency closure rejection passed: $stage_root"
