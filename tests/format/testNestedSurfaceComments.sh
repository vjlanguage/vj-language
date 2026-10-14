#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
# Verify vjfmt preserves comments on enum variants, interface members, and match arms.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VJFMT="$VJ_ARTIFACT_ROOT/bin/vjfmt"
if [[ ! -x "$VJFMT" ]]; then
  echo "missing $VJFMT — build with: zig build -Dinstall_aux_tools=true" >&2
  exit 1
fi
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/nested.vj" <<'EOF'
enum Color {
    /// red docs
    Red,
    Blue, // end
}

interface Drawable {
    /// draw docs
    func draw(self: Drawable);
    func bounds(self: Drawable) -> int; // trailing
}

func classify(x: int) -> int {
    match x {
        // zero arm
        0 => 0,
        1 => 1, // one
        _ => 2
    }
}
EOF
"$VJFMT" "$tmp/nested.vj"
out="$(cat "$tmp/nested.vj")"
for marker in \
  '/// red docs' \
  '// end' \
  '/// draw docs' \
  '// trailing' \
  '// zero arm' \
  '// one'
do
  if [[ "$out" != *"$marker"* ]]; then
    echo "missing comment marker: $marker" >&2
    echo "$out" >&2
    exit 1
  fi
done
# Comments must stay with their owners (not float onto the next decl).
if [[ "$out" == *$'}\n\n/// red docs\ninterface'* ]]; then
  echo "enum variant comment floated onto interface" >&2
  echo "$out" >&2
  exit 1
fi
echo "testNestedSurfaceComments: ok"
