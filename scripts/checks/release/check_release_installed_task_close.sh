#!/usr/bin/env bash
# Exercise Task.close through the installed standard-library package pair.

set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "usage: $0 <release bundle> <namespace|named>" >&2
    exit 2
fi

bundle="$(cd "$1" && pwd -P)"
fixture="$(cd "$(dirname "$0")/../../.." && pwd)/tests/integration/executableGenericRoots/taskClose.vj"
test -x "$bundle/bin/vj"
test -f "$bundle/stdlib/stdlib.vjp"
test -f "$bundle/stdlib/stdlib.vjsi"

work="$(mktemp -d "${TMPDIR:-/tmp}/vj-installed-task-close.XXXXXX")"
trap 'rm -rf "$work"' EXIT
case "$2" in
    namespace) cp "$fixture" "$work/taskClose.vj" ;;
    named)
        sed -e 's/^import task from "std.task"$/import { close } from "std.task"/' \
            -e 's/task\.close(/close(/g' "$fixture" > "$work/taskClose.vj"
        ;;
    *) echo "unknown import form: $2" >&2; exit 2 ;;
esac

cd "$work"
mkdir home tmp cache config
/usr/bin/env -i PATH=/usr/bin:/bin LC_ALL=C TZ=UTC \
    HOME="$work/home" TMPDIR="$work/tmp" XDG_CACHE_HOME="$work/cache" \
    XDG_CONFIG_HOME="$work/config" VJ_RUN_CACHE_DIR="$work/cache" \
    VJ_STARTUP_TRACE_FILE="$work/startup.jsonl" \
    "$bundle/bin/vj" run --no-env taskClose.vj
if ! grep -Fq '"phase":"semantic.interface-pack"' "$work/startup.jsonl"; then
    echo "Task.close did not exercise the installed semantic pack" >&2
    exit 1
fi

printf 'installed Task.close passed (%s)\n' "$2"
