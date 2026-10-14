#!/usr/bin/env bash
set -euo pipefail

# Unified WebAssembly runtime entrypoint for this repository.
# Supports: wasmtime, wasmer
#
# Usage:
#   scripts/build/platform/wasm_runtime.sh check
#   scripts/build/platform/wasm_runtime.sh run <file.wasm> [args...]
#   scripts/build/platform/wasm_runtime.sh clone [target-dir]
#
# Optional environment variables:
#   VJ_WASM_RUNTIME=wasmtime|wasmer
#   VJ_WASM_VENDOR_ROOT=src/vendor/wasm-runtimes

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../../" && pwd)"

vendor_root() {
  local configured_root="${VJ_WASM_VENDOR_ROOT:-src/vendor/wasm-runtimes}"
  if [[ "$configured_root" = /* ]]; then
    echo "$configured_root"
  else
    echo "$REPO_ROOT/$configured_root"
  fi
}

vendor_runtime_bin() {
  local rt="$1"
  local root
  root="$(vendor_root)"
  local candidate="$root/$rt/target/release/$rt"

  if [[ -x "$candidate" ]]; then
    echo "$candidate"
    return 0
  fi

  return 1
}

vj_host_runner_bin() {
  local candidate="$REPO_ROOT/tools/vj_wasm_runner/target/release/vj_wasm_runner"
  if [[ -x "$candidate" ]]; then
    echo "$candidate"
    return 0
  fi
  return 1
}

wasm_needs_vj_host() {
  local wasm_file="$1"
  local inspect_cmd

  if command -v wasmer >/dev/null 2>&1; then
    inspect_cmd="$(command -v wasmer)"
  elif inspect_cmd="$(vendor_runtime_bin wasmer)"; then
    :
  else
    return 1
  fi

  local inspect_out
  inspect_out="$($inspect_cmd inspect "$wasm_file" 2>/dev/null || true)"
  if [[ "$inspect_out" == *'"env"."vj_rt_object_'* ||
        "$inspect_out" == *'"env"."vj_int_to_str"'* ||
        "$inspect_out" == *'"env"."vj_string_concat"'* ||
        "$inspect_out" == *'"env"."printf"'* ]]; then
    return 0
  fi
  return 1
}

usage() {
  cat <<'EOF'
Usage:
  scripts/build/platform/wasm_runtime.sh check
  scripts/build/platform/wasm_runtime.sh run <file.wasm> [args...]
  scripts/build/platform/wasm_runtime.sh clone [target-dir]

Environment:
  VJ_WASM_RUNTIME  Preferred runtime (wasmtime|wasmer)
  VJ_WASM_VENDOR_ROOT  Vendor source root (default: src/vendor/wasm-runtimes)
EOF
}

clone_cmd() {
  local target_dir="${1:-src/vendor/wasm-runtimes}"
  local legacy_dir_old="third_party/wasm-runtimes"
  local legacy_dir_vendor="third_party/vendor/wasm-runtimes"

  if [[ "$target_dir" == "src/vendor/wasm-runtimes" &&
        -d "$legacy_dir_vendor" && ! -d "$target_dir" ]]; then
    mkdir -p "$(dirname "$target_dir")"
    mv "$legacy_dir_vendor" "$target_dir"
    echo "Migrated legacy runtime sources: $legacy_dir_vendor -> $target_dir"
  elif [[ "$target_dir" == "src/vendor/wasm-runtimes" &&
          -d "$legacy_dir_old" && ! -d "$target_dir" ]]; then
    mkdir -p "$(dirname "$target_dir")"
    mv "$legacy_dir_old" "$target_dir"
    echo "Migrated legacy runtime sources: $legacy_dir_old -> $target_dir"
  fi

  mkdir -p "$target_dir"

  local repos=(
    "wasmtime|https://github.com/bytecodealliance/wasmtime.git"
    "wasmer|https://github.com/wasmerio/wasmer.git"
  )

  echo "Cloning runtime sources into: $target_dir"

  local item name url repo_dir
  for item in "${repos[@]}"; do
    name="${item%%|*}"
    url="${item#*|}"
    repo_dir="$target_dir/$name"

    if [[ -d "$repo_dir/.git" ]]; then
      echo "  ✓ $name already exists, updating..."
      git -C "$repo_dir" fetch --depth 1 origin
      git -C "$repo_dir" pull --ff-only --depth 1 origin || true
      git -C "$repo_dir" submodule sync --recursive
      git -C "$repo_dir" submodule update --init --recursive --depth 1
    else
      echo "  -> cloning $name"
      git clone --depth 1 --recurse-submodules "$url" "$repo_dir"
      git -C "$repo_dir" submodule update --init --recursive --depth 1
    fi
  done
}

detect_runtime() {
  local preferred="${VJ_WASM_RUNTIME:-}"

  if [[ -n "$preferred" ]]; then
    case "$preferred" in
      wasmtime|wasmer)
        if command -v "$preferred" >/dev/null 2>&1 || vendor_runtime_bin "$preferred" >/dev/null 2>&1; then
          echo "$preferred"
          return 0
        fi
        echo "warn: preferred runtime '$preferred' unavailable, falling back to auto-detection" >&2
        ;;
      *)
        echo "warn: unsupported preferred runtime '$preferred', falling back to auto-detection" >&2
        ;;
    esac
  fi

  local runtimes=(wasmtime wasmer)
  local rt
  for rt in "${runtimes[@]}"; do
    if command -v "$rt" >/dev/null 2>&1 || vendor_runtime_bin "$rt" >/dev/null 2>&1; then
      echo "$rt"
      return 0
    fi
  done

  return 1
}

run_with_runtime() {
  local rt="$1"
  local wasm_file="$2"
  shift 2

  local rt_cmd="$rt"
  if ! command -v "$rt" >/dev/null 2>&1; then
    if rt_cmd="$(vendor_runtime_bin "$rt")"; then
      :
    else
      echo "error: runtime '$rt' not found in PATH and vendor binary is missing" >&2
      return 1
    fi
  fi

  case "$rt" in
    wasmtime)
      exec "$rt_cmd" "$wasm_file" "$@"
      ;;
    wasmer)
      exec "$rt_cmd" run "$wasm_file" -- "$@"
      ;;
    *)
      echo "error: unsupported runtime: $rt" >&2
      return 1
      ;;
  esac
}

run_with_vj_host_runner() {
  local wasm_file="$1"
  shift

  local host_runner
  if ! host_runner="$(vj_host_runner_bin)"; then
    cat >&2 <<'EOF'
error: module requires VJ host imports but vj_wasm_runner is not built.

Build it with:
  RUSTUP_TOOLCHAIN=1.92-x86_64-apple-darwin cargo build --release --manifest-path tools/vj_wasm_runner/Cargo.toml
EOF
    return 1
  fi

  exec "$host_runner" "$wasm_file" "$@"
}

check_cmd() {
  echo "Checking WebAssembly runtimes..."
  local found=0
  local vendor_bin

  for rt in wasmtime wasmer; do
    if command -v "$rt" >/dev/null 2>&1; then
      echo "  ✓ $rt: $(command -v "$rt")"
      found=1
    elif vendor_bin="$(vendor_runtime_bin "$rt")"; then
      echo "  ✓ $rt (vendor): $vendor_bin"
      found=1
    else
      echo "  - $rt: not found"
    fi
  done

  if [[ $found -eq 0 ]]; then
    cat >&2 <<'EOF'
No supported WebAssembly runtime found.

Install one of:
  - wasmtime: https://github.com/bytecodealliance/wasmtime
  - wasmer:   https://github.com/wasmerio/wasmer

Or build from vendor source:
  - src/vendor/wasm-runtimes/wasmtime
  - src/vendor/wasm-runtimes/wasmer
EOF
    return 1
  fi
}

main() {
  if [[ $# -lt 1 ]]; then
    usage
    return 1
  fi

  local cmd="$1"
  shift

  case "$cmd" in
    check)
      check_cmd
      ;;
    run)
      if [[ $# -lt 1 ]]; then
        echo "error: run requires a .wasm file" >&2
        usage
        return 1
      fi

      local wasm_file="$1"
      shift

      if [[ ! -f "$wasm_file" ]]; then
        echo "error: wasm file not found: $wasm_file" >&2
        return 1
      fi

      local rt
      if ! rt="$(detect_runtime)"; then
        check_cmd
        return 1
      fi

      if wasm_needs_vj_host "$wasm_file"; then
        echo "Using runtime: vj_wasm_runner"
        run_with_vj_host_runner "$wasm_file" "$@"
      fi

      echo "Using runtime: $rt"
      run_with_runtime "$rt" "$wasm_file" "$@"
      ;;
    clone)
      clone_cmd "$@"
      ;;
    -h|--help|help)
      usage
      ;;
    *)
      echo "error: unknown command: $cmd" >&2
      usage
      return 1
      ;;
  esac
}

main "$@"
