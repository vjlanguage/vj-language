#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Verify std.db pool + statement public API (VM + native).
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/../../../../" && pwd)"
VJ="$ROOT/$VJ_ARTIFACT_ROOT/bin/vj"
TEST="$ROOT/tests/misc/testStdDbPoolStatement.vj"

if [ ! -f "$VJ" ]; then
    echo "FAIL: vj binary not found at $VJ" >&2
    exit 1
fi

echo "=== VM mode ==="
VM_OUT=$("$VJ" run "$TEST" 2>&1)
if echo "$VM_OUT" | grep -q "DB_POOL_STATEMENT_OK"; then
    echo "PASS (VM)"
else
    echo "FAIL (VM): expected DB_POOL_STATEMENT_OK"
    echo "$VM_OUT"
    exit 1
fi

echo "=== Native mode ==="
NATIVE_OUT=$("$VJ" build "$TEST" -o /tmp/testDbPoolStmt && /tmp/testDbPoolStmt 2>&1)
if echo "$NATIVE_OUT" | grep -q "DB_POOL_STATEMENT_OK"; then
    echo "PASS (native)"
else
    echo "FAIL (native): expected DB_POOL_STATEMENT_OK"
    echo "$NATIVE_OUT"
    exit 1
fi

echo "check_vj_std_db_pool_statement: ALL PASS"
