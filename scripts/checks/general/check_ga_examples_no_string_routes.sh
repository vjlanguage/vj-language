#!/usr/bin/env bash

set -euo pipefail

TARGET_DIRS=(
  "examples/express"
  "examples/demos"
)

EXIT_CODE=0

check_file() {
  local file="$1"
  local hits
  hits=$(rg -n '(getRoute|postRoute|putRoute|deleteRoute|patchRoute|allRoutes|setRoute|defineRoute|useMiddleware|setErrorHandler|useErrorMiddleware)\([^,]+,[^,]+,[[:space:]]*\"' "$file" || true)
  if [[ -n "$hits" ]]; then
    echo "Legacy string handler usage in $file (should use direct function API for GA examples):"
    echo "$hits"
    EXIT_CODE=1
  fi
}

for dir in "${TARGET_DIRS[@]}"; do
  if [[ -d "$dir" ]]; then
    for file in "$dir"/*.vj; do
      if [[ -f "$file" ]]; then
        check_file "$file"
      fi
    done
  fi
done

if [[ -n "${CI:-}" && "$CI" == "1" ]]; then
  exit "$EXIT_CODE"
fi

if [[ "$EXIT_CODE" -eq 0 ]]; then
  echo "[PASS] No legacy string handler registration found in GA-targeted examples."
else
  echo "[FAIL] Legacy string handler registration found."
  exit "$EXIT_CODE"
fi
