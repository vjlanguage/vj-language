#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-038.4: Stage Five public `vj` command inventory smoke gate.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

vj=$VJ_ARTIFACT_ROOT/bin/vj
if [[ ! -x "$vj" ]]; then
    echo "ERROR: missing $vj"
    exit 1
fi

for phrase in \
    "run" \
    "build" \
    "test" \
    "profile" \
    "lex" \
    "dump" \
    "debug" \
    "debug-server" \
    "repl" \
    "workflow" \
    "release" \
    "help" \
    "version"
do
    if ! "$vj" --help | grep -Eq "^[[:space:]]+${phrase}[[:space:]]"; then
        echo "ERROR: vj --help missing subcommand: $phrase"
        exit 1
    fi
done

"$vj" --version >/dev/null
"$vj" version >/dev/null
"$vj" help >/dev/null

set +e
"$vj" unknown-command-xyz >/tmp/vj-stage5-cli-unknown.out 2>/tmp/vj-stage5-cli-unknown.err
unknown_rc=$?
set -e
if [[ "$unknown_rc" -eq 0 ]]; then
    echo "ERROR: unknown command must fail"
    exit 1
fi
if ! grep -Fq "Unknown command" /tmp/vj-stage5-cli-unknown.err; then
    echo "ERROR: unknown command stderr missing diagnostic"
    cat /tmp/vj-stage5-cli-unknown.err
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage5-cli.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

cat >"$smoke_root/hello.vj" <<'EOF'
func main() -> int {
    println("STAGE5_CLI_SMOKE ok")
    return 0
}
main()
EOF

"$vj" run "$smoke_root/hello.vj" >"$smoke_root/run.out"
grep -Fq "STAGE5_CLI_SMOKE ok" "$smoke_root/run.out"

"$vj" build "$smoke_root/hello.vj" --emit exe -o "$smoke_root/hello" >"$smoke_root/build.log"
"$smoke_root/hello" >"$smoke_root/native.out"
grep -Fq "STAGE5_CLI_SMOKE ok" "$smoke_root/native.out"

echo "VJ Stage Five CLI inventory smoke passed"
