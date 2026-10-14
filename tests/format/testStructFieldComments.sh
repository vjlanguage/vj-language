#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify vjfmt preserves struct field leading/trailing comments.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJFMT="$VJ_ARTIFACT_ROOT/bin/vjfmt"
if [[ ! -x "$VJFMT" ]]; then
  echo "missing $VJFMT — build with: zig build -Dinstall_aux_tools=true" >&2
  exit 1
fi
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/point.vj" <<'EOF'
// types
struct Point {
    // x field
    x: int, // trail x
    y: int
}
EOF
"$VJFMT" "$tmp/point.vj"
out="$(cat "$tmp/point.vj")"
for marker in '// types' '// x field' '// trail x'; do
  if [[ "$out" != *"$marker"* ]]; then
    echo "missing comment marker: $marker" >&2
    echo "$out" >&2
    exit 1
  fi
done
echo "testStructFieldComments: ok"
