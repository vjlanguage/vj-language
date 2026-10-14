#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
set -euo pipefail

script_dir=$(cd "$(dirname "$0")" && pwd)
repo_root=$(cd "$script_dir/../../../" && pwd)

(cd "$repo_root" && "$repo_root/scripts/maintenance/vj_build.sh" vjls -Dllvm=false -Dsingle_file_native=true)

binary="$VJ_ARTIFACT_ROOT/bin/vjls"
if [[ ! -x "$binary" ]]; then
  echo "missing standalone vjls: $binary" >&2
  exit 1
fi

case "$(uname -s)" in
  Darwin)
    dependencies=$(otool -L "$binary")
    if grep -q 'libvj_core' <<<"$dependencies"; then
      echo "standalone vjls still depends on libvj_core" >&2
      exit 1
    fi
    ;;
  Linux)
    dependencies=$(ldd "$binary")
    if grep -q 'libvj_core' <<<"$dependencies"; then
      echo "standalone vjls still depends on libvj_core" >&2
      exit 1
    fi
    ;;
esac

echo "standalone vjls: $binary"
