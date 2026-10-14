#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
vj_binary="${VJ_BIN:-${artifact_root:+$artifact_root/bin/vj}}"
if [[ -z "$vj_binary" || ! -x "$vj_binary" ]]; then
    echo "VJ_BIN or VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi

check_root="$(mktemp -d "$repo_root/.vj-checked-package-invalidation.XXXXXX")"
cleanup() {
    rm -rf "$check_root"
}
trap cleanup EXIT

cat >"$check_root/dep.vj" <<'EOF'
export let value: int = 1;
EOF
cat >"$check_root/entry.vj" <<'EOF'
import io from "std.io";
import { value } from "./dep.vj";

func main() -> int {
    if value == 1 {
        io.print("ONE");
    } else if value == 2 {
        io.print("TWO");
    } else {
        io.print("THREE");
    }
    return 0;
}
EOF

export VJ_ARTIFACT_ROOT="$artifact_root"
"$vj_binary" build "$check_root/entry.vj" --emit program -o "$check_root/entry.vjp" \
    >"$check_root/build.log"

"$vj_binary" run "$check_root/entry.vj" >"$check_root/first.log"
if ! rg -q "Checked package: .*entry\.vjp" "$check_root/first.log" ||
   ! rg -q '^ONE$' "$check_root/first.log"; then
    cat "$check_root/first.log"
    echo "fresh checked package was not used" >&2
    exit 1
fi

# A valid adjacent package is the ordinary runtime owner. Its startup must
# restore the immutable execution image directly; re-entering checked-graph
# admission or source lowering would recreate the retired source owner.
trace_file="$check_root/adjacent-startup.trace"
VJ_STARTUP_TRACE_FILE="$trace_file" "$vj_binary" run "$check_root/entry.vj" \
    >"$check_root/adjacent.log"
if ! rg -q "Checked package: .*entry\.vjp" "$check_root/adjacent.log" ||
   rg -q 'cpp\.checked-(graph-admission|program-lowering|program-admission)' "$trace_file"; then
    cat "$check_root/adjacent.log"
    cat "$trace_file"
    echo "valid checked package re-entered source graph admission or lowering" >&2
    exit 1
fi
python3 - "$trace_file" <<'PY'
import json
import sys
from pathlib import Path

trace = Path(sys.argv[1])
events = [json.loads(line) for line in trace.read_text().splitlines()]
digest_events = [event for event in events if event.get("phase") == "artifact.file-read.digest"]
if not digest_events:
    raise SystemExit("checked-package launch did not report artifact digest accounting")
if not any(float(event.get("duration_ms", 0.0)) > 0.0 for event in digest_events):
    raise SystemExit("checked-package launch did not perform artifact digest validation")
PY

printf '%s\n' 'export let value: int = 2;' >"$check_root/dep.vj"
"$vj_binary" run "$check_root/entry.vj" >"$check_root/second.log"
if rg -q "Checked package:" "$check_root/second.log" ||
   ! rg -q 'Phase 1: Parsing source file' "$check_root/second.log" ||
   ! rg -q '^TWO$' "$check_root/second.log"; then
    cat "$check_root/second.log"
    echo "stale checked package was accepted after dependency mutation" >&2
    exit 1
fi

"$vj_binary" build "$check_root/entry.vj" --emit program -o "$check_root/entry-v2.vjp" \
    >"$check_root/rebuild.log"
"$vj_binary" run "$check_root/entry-v2.vjp" >"$check_root/artifact-v2.log"
if ! rg -q "Checked artifact: .*entry-v2\.vjp" "$check_root/artifact-v2.log" ||
   ! rg -q '^TWO$' "$check_root/artifact-v2.log"; then
    cat "$check_root/artifact-v2.log"
    echo "rebuilt checked artifact did not preserve the updated dependency value" >&2
    exit 1
fi

printf '%s\n' 'export let value: int = 3;' >"$check_root/dep.vj"
"$vj_binary" run "$check_root/entry.vj" >"$check_root/third.log"
if rg -q "Checked package:" "$check_root/third.log" ||
   ! rg -q 'Phase 1: Parsing source file' "$check_root/third.log" ||
   ! rg -q '^THREE$' "$check_root/third.log"; then
    cat "$check_root/third.log"
    echo "second stale checked package was accepted after another dependency mutation" >&2
    exit 1
fi

"$vj_binary" run "$check_root/entry-v2.vjp" >"$check_root/artifact-v2-again.log"
if ! rg -q "Checked artifact: .*entry-v2\.vjp" "$check_root/artifact-v2-again.log" ||
   ! rg -q '^TWO$' "$check_root/artifact-v2-again.log"; then
    cat "$check_root/artifact-v2-again.log"
    echo "checked artifact changed after its source dependency was mutated" >&2
    exit 1
fi

echo "checked package invalidation: PASS (two dependency mutations rejected stale packages; rebuilt artifact remained immutable)"
