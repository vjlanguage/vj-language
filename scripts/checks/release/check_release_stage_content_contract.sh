#!/usr/bin/env bash
# Verify that a formal release stage contains only its declared product surface.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
source "$repo_root/scripts/build/release/stage_manifest.sh"
stage_root="$1"

fail() {
    echo "release stage content contract failed: $1" >&2
    exit 1
}

if [ -e "$stage_root/CPP-RUNTIME.json" ]; then
    python3 "$repo_root/scripts/build/release/stage_cpp_runtime.py" check --root "$stage_root"
    fail "selected runtime relocation is verified, but full C++ product release acceptance is pending"
fi

test -d "$stage_root/bin" || fail "missing bin directory"
test -d "$stage_root/lib" || fail "missing lib directory"
test -d "$stage_root/stdlib" || fail "missing stdlib directory"
test -d "$stage_root/docs" || fail "missing docs directory"

for tool in "${release_tools[@]}"; do
    test -x "$stage_root/bin/$tool" || fail "missing executable bin/$tool"
done
for runtime_file in "${release_private_runtime_files[@]}"; do
    test -x "$stage_root/$runtime_file" || fail "missing executable $runtime_file"
done
for entry in "$stage_root"/bin/*; do
    test -f "$entry" || fail "unexpected non-file bin entry $entry"
    tool_name="$(basename "$entry")"
    case " ${release_tools[*]} " in
        *" $tool_name "*) ;;
        *)
            case " ${release_private_runtime_files[*]} " in
                *" bin/$tool_name "*) ;;
                *) fail "undeclared executable bin/$tool_name" ;;
            esac
            ;;
    esac
done

bundle_name="$(basename "$stage_root")"
case "$bundle_name" in
    *-linux-musl-x86_64) release_target="linux-musl-x86_64" ;;
    *-linux-musl-aarch64) release_target="linux-musl-aarch64" ;;
    *-linux-x86_64) release_target="linux-x86_64" ;;
    *-linux-aarch64) release_target="linux-aarch64" ;;
    *-macos-x86_64) release_target="macos-x86_64" ;;
    *-macos-aarch64) release_target="macos-aarch64" ;;
    *) fail "cannot determine platform from $bundle_name" ;;
esac
optional_backend_count=0
for backend in $(release_optional_backend_libraries_for_target "$release_target"); do
    test -f "$stage_root/lib/vj/$backend" || fail "missing optional backend lib/vj/$backend"
    optional_backend_count=$((optional_backend_count + 1))
done
module_manifest="$stage_root/MODULES.sha256"
test -f "$module_manifest" || fail "missing optional module integrity manifest"
test "$(wc -l < "$module_manifest" | tr -d '[:space:]')" = "$optional_backend_count" || \
    fail "optional module integrity manifest has an unexpected record count"
for backend in $(release_optional_backend_libraries_for_target "$release_target"); do
    grep -F "  lib/vj/$backend" "$module_manifest" >/dev/null || \
        fail "optional module integrity manifest is missing lib/vj/$backend"
done
if [ "$optional_backend_count" -eq 0 ]; then
    test ! -s "$module_manifest" || fail "empty optional module set has non-empty integrity manifest"
elif command -v shasum >/dev/null; then
    (cd "$stage_root" && shasum -a 256 -c MODULES.sha256 >/dev/null) || \
        fail "optional module integrity manifest verification failed"
elif command -v sha256sum >/dev/null; then
    (cd "$stage_root" && sha256sum -c MODULES.sha256 >/dev/null) || \
        fail "optional module integrity manifest verification failed"
else
    fail "need shasum or sha256sum to verify optional module integrity manifest"
fi
for document_dir in "${release_documentation[@]}"; do
    test -d "$stage_root/docs/$document_dir" || fail "missing documentation docs/$document_dir"
done
for metadata in "${release_metadata[@]}"; do
    test -f "$stage_root/$metadata" || fail "missing release metadata $metadata"
done
release_identity="$(tr -d '\r\n' < "$stage_root/VERSION")"
if [ -z "$release_identity" ] || [ "$bundle_name" != "vj-$release_identity-$release_target" ]; then
    fail "bundle directory name does not match VERSION ($release_identity)"
fi
test -f "$stage_root/RUNTIME-DEPENDENCIES.txt" || fail "missing runtime dependency inventory"
if [ -e "$stage_root/include/vj/net_backend_libhv_impl.hpp" ]; then
    fail "retired libhv implementation header is shipped"
fi

for entry in "$stage_root"/stdlib/*; do
    if test -f "$entry"; then
        case "$(basename "$entry")" in
            stdlib.vjp|stdlib.vjsi) ;;
            *) fail "forbidden stdlib root file $(basename "$entry")" ;;
        esac
        continue
    fi
    test -d "$entry" || fail "invalid stdlib root entry $(basename "$entry")"
    module_name="$(basename "$entry")"
    case " ${release_public_stdlib[*]} " in
        *" $module_name "*) ;;
        *) fail "undeclared public stdlib module $module_name" ;;
    esac
done
for module_name in "${release_public_stdlib[@]}"; do
    test -d "$stage_root/stdlib/$module_name" || fail "missing public stdlib module $module_name"
done
while IFS= read -r staged_file; do
    relative_file="${staged_file#"$stage_root/stdlib/"}"
    case "$relative_file" in
        stdlib.vjp|stdlib.vjsi) continue ;;
    esac
    case " ${release_public_stdlib_files[*]} " in
        *" $relative_file "*) ;;
        *) fail "undeclared public stdlib file $relative_file" ;;
    esac
done < <(find "$stage_root/stdlib" -type f -print)
for module_file in "${release_public_stdlib_files[@]}"; do
    test -f "$stage_root/stdlib/$module_file" || fail "missing public stdlib file $module_file"
done

case "$bundle_name" in
    *-linux-*) linker_name="ld.lld" ;;
    *-macos-*) linker_name="ld64.lld" ;;
    *) fail "cannot determine platform from $bundle_name" ;;
esac
test -x "$stage_root/libexec/vj-linker/bin/$linker_name" || fail "missing private linker $linker_name"

if find "$stage_root" -type f \( -name zig -o -name zig.exe \) -print -quit | grep -q .; then
    fail "contains a Zig executable"
fi

echo "release stage content contract passed: $stage_root"
