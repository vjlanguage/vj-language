#!/usr/bin/env bash
set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$artifact_script_dir/../../../../" && pwd)"

# The current security gate exercises the real typed API listener. The old
# in-process JWT fixtures depended on the removed config/repository owner and
# are no longer part of product acceptance.
bash "$repo_root/vjblog/tests/integration/test_jwt_api_http.sh"
python3 "$repo_root/scripts/checks/product/vjblog/check_vjblog_jwt_security.py"
printf 'vjblog_jwt_security_status=OK\n'
