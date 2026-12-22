#!/usr/bin/env bash
# Install the formal sibling assets and exercise the matching extracted compiler.
set -euo pipefail

if [[ "$#" != 2 ]]; then
    echo "usage: $0 RELEASE_DIRECTORY NATIVE_TARGET" >&2
    exit 2
fi
repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
release_dir="$(cd "$1" && pwd)"
target="$2"
release="$(tr -d '\r\n' < "$repo_root/VERSION")"
bundle="vj-$release-$target"
mcp_archive="vjlanguage-docs-mcp-${release#v}.tgz"
skills_archive="vj-skills-$release.tar.gz"
manifest="$release_dir/SHA256SUMS"
for expected in "$bundle.tar.gz" "$mcp_archive" "$skills_archive"; do
    if ! awk -v name="$expected" '$2 == name { count++ } END { exit count != 1 }' "$manifest"; then
        echo "Expected one checksum entry for $expected" >&2
        exit 1
    fi
done
(
    cd "$release_dir"
    shasum -a 256 -c SHA256SUMS
)

work="$(mktemp -d "${TMPDIR:-/tmp}/vj-agent-archive.XXXXXX")"
work="$(cd "$work" && pwd -P)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work"/{home,codex,mcp,skill-archive,project/.agents/skills}
tar -xzf "$release_dir/$bundle.tar.gz" -C "$work"
tar -xzf "$release_dir/$skills_archive" -C "$work/skill-archive"
skill_root="$work/skill-archive/vj-skills-$release"
test "$(cat "$skill_root/VERSION")" = "$release"
for skill in vj-development vj-editor-debugging; do
    cp -R "$skill_root/$skill" "$work/project/.agents/skills/"
done

clean() {
    env -i PATH="$PATH" HOME="$work/home" CODEX_HOME="$work/codex" "$@"
}
cd "$work/project"
clean npm install --ignore-scripts --no-audit --no-fund --prefix "$work/mcp" "$release_dir/$mcp_archive"
mcp_metadata="$work/mcp/node_modules/@vjlanguage/docs-mcp/package.json"
test "$(clean node -p 'require(process.argv[1]).version' "$mcp_metadata")" = "${release#v}"
clean codex mcp add vj-docs -- "$work/mcp/node_modules/.bin/vj-docs-mcp"
clean python3 "$repo_root/integrations/agent/check_codex_install.py" "$work/codex" "$work/home" "$work/project" "$release"

compiler="$work/$bundle/bin"
test "$(cat "$work/$bundle/VERSION")" = "$release"
test "$(clean "$compiler/vj" --version)" = "vjlanguage $release"
cat > vj.json <<'MANIFEST'
{"manifestVersion":1,"name":"vj-agent-release-smoke","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}
MANIFEST
cat > names.vj <<'VJ'
import string from "std.string"

export func displayName(name: string) -> string {
    return string.toUpper(string.trim(name))
}
VJ
cat > main.vj <<'VJ'
import io from "std.io"
import { displayName } from "./names"

func main() -> int {
    io.print(displayName("  vj agent  "))
    return 0
}
VJ
test "$(clean "$compiler/vj" run --no-env main.vj)" = "VJ AGENT"
clean "$compiler/vj" build main.vj --emit program -o main.vjp
test "$(clean "$compiler/vj-run" main.vjp)" = "VJ AGENT"
echo "Agent release install passed for $release ($target): VJ AGENT"
