#!/usr/bin/env bash
# Reject build-machine dynamic dependencies in an extracted VJ release stage.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi

stage_root="$(cd "$1" && pwd -P)"
bundle_name="$(basename "$stage_root")"
musl_stage=false
case "$bundle_name" in *-linux-musl-x86_64|*-linux-musl-aarch64) musl_stage=true ;; esac
test -d "$stage_root/bin"
test -d "$stage_root/lib"
test -d "$stage_root/libexec/vj-linker/bin"
test -d "$stage_root/libexec/vj-linker/lib"
test ! -e "$stage_root/libexec/vj-toolchain"
if find "$stage_root" -type f \( -name zig -o -name zig.exe \) -print -quit | grep -q .; then
    echo "release stage must not contain a Zig executable" >&2
    exit 1
fi

if command -v otool >/dev/null; then
    shopt -s nullglob
    check_macos_rpath_dependencies() {
        local artifact="$1"
        shift
        while IFS= read -r dependency; do
            case "$dependency" in
                /usr/lib/*|/System/Library/*) continue ;;
                @loader_path/*)
                    local candidate="$(dirname "$artifact")/${dependency#@loader_path/}"
                    local parent
                    if [ -f "$candidate" ] && [ ! -L "$candidate" ] &&
                        parent="$(cd "$(dirname "$candidate")" && pwd -P)" &&
                        [[ "$parent/" == "$stage_root/"* ]]; then
                        continue
                    fi
                    ;;
            esac
            local dependency_name="${dependency#@rpath/}"
            local dependency_root
            if [[ "$dependency" == @rpath/* ]]; then
                for dependency_root in "$@"; do
                    if [ -f "$dependency_root/$dependency_name" ]; then
                        continue 2
                    fi
                done
            fi
            echo "unresolved bundled macOS dependency in $artifact: $dependency" >&2
            exit 1
        done < <(otool -L "$artifact" | awk 'NR > 1 { print $1 }')
    }
    check_macos_rpath_layout() {
        local artifact="$1"
        while IFS= read -r rpath; do
            case "$rpath" in
                @loader_path|@loader_path/*) ;;
                *)
                    echo "non-bundle-relative macOS rpath leaked into $artifact: $rpath" >&2
                    exit 1
                    ;;
            esac
        done < <(otool -l "$artifact" | awk '$1 == "cmd" && $2 == "LC_RPATH" { found = 1; next } found && $1 == "path" { print $2; found = 0 }')
    }
    for artifact in "$stage_root"/bin/* "$stage_root"/lib/*.dylib; do
        test -f "$artifact"
        check_macos_rpath_layout "$artifact"
        dependencies="$(otool -L "$artifact" | awk 'NR > 1')"
        case "$dependencies" in
            *"/opt/homebrew/"*|*"/usr/local/opt/"*|*"/home/runner/"*|*"/Users/"*)
                echo "build-machine dependency leaked into $artifact" >&2
                exit 1
                ;;
        esac
        check_macos_rpath_dependencies "$artifact" "$stage_root/lib"
    done
    macos_link_sysroot="$stage_root/libexec/vj-linker/sysroot/lib"
    repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
    source "$repo_root/scripts/build/release/stage_manifest.sh"
    for required_input in ${release_private_link_archives[@]+"${release_private_link_archives[@]}"}; do
        test -f "$macos_link_sysroot/$required_input"
    done
    test -x "$stage_root/libexec/vj-linker/bin/ld64.lld"
    for artifact in "$stage_root"/libexec/vj-linker/bin/ld64.lld "$stage_root"/libexec/vj-linker/lib/*.dylib; do
        test -f "$artifact"
        check_macos_rpath_layout "$artifact"
        dependencies="$(otool -L "$artifact" | awk 'NR > 1')"
        case "$dependencies" in
            *"/opt/homebrew/"*|*"/usr/local/opt/"*|*"/home/runner/"*|*"/Users/"*)
                echo "build-machine dependency leaked into $artifact" >&2
                exit 1
                ;;
        esac
        check_macos_rpath_dependencies "$artifact" "$stage_root/libexec/vj-linker/lib" "$stage_root/lib"
    done
    /usr/bin/env -i PATH=/nonexistent "$stage_root/libexec/vj-linker/bin/ld64.lld" --version >/dev/null
    for tool in "$stage_root"/bin/*; do
        if otool -L "$tool" | awk 'NR > 1 && $1 ~ /^@rpath\// { found = 1 } END { exit(found ? 0 : 1) }'; then
            otool -l "$tool" | grep -F '@loader_path/../lib' >/dev/null
        fi
    done
    for artifact in "$stage_root"/bin/* "$stage_root"/lib/*.dylib "$stage_root"/libexec/vj-linker/bin/ld64.lld "$stage_root"/libexec/vj-linker/lib/*.dylib; do
        codesign --verify --strict "$artifact"
    done
elif command -v ldd >/dev/null; then
    # Linker-runtime dedup may legally leave this directory empty when every
    # shared dependency is resolved from the canonical bundle lib/ directory.
    # Expand optional globs to zero entries instead of testing a literal *.so*.
    shopt -s nullglob
    linux_link_sysroot="$stage_root/libexec/vj-linker/sysroot/lib"
    required_inputs=(crt1.o Scrt1.o crti.o crtbegin.o crtbeginS.o crtend.o crtendS.o crtn.o \
        libc++.a libc++abi.a libunwind.a libgcc.a libgcc_eh.a \
        libsodium.a libcmark-gfm-extensions.a libcmark-gfm.a libzstd.a \
        libc.so libm.so libdl.so libpthread.so librt.so libz.so)
    if [ "$musl_stage" = true ]; then
        required_inputs+=(libc.a libm.a libdl.a libpthread.a librt.a libutil.a libresolv.a)
    else
        required_inputs+=(libc_nonshared.a)
    fi
    for required_input in "${required_inputs[@]}"; do
        test -f "$linux_link_sysroot/$required_input"
    done

    linux_has_shared_dependencies() {
        readelf -W -d "$1" 2>/dev/null | grep -q '(NEEDED)'
    }

    linux_is_baseline_system_dependency() {
        case "$(basename "$1")" in
            ld-linux-*.so*|libc.so.6|libm.so.6|libdl.so.2|librt.so.1|libpthread.so.0|libutil.so.1|libresolv.so.2|\
            ld-musl-*.so*|libc.musl-*.so*|libc.so|libm.so|libdl.so|librt.so|libpthread.so|libutil.so|libresolv.so)
                return 0
                ;;
            *)
                return 1
                ;;
        esac
    }

    check_linux_dependency_origins() {
        local artifact="$1"
        if ! linux_has_shared_dependencies "$artifact"; then
            return 0
        fi
        while IFS= read -r dependency_path; do
            dependency_path="$(realpath "$dependency_path")"
            case "$dependency_path" in
                "$stage_root"/lib/*|"$stage_root"/libexec/vj-linker/lib/*)
                    ;;
                /lib/*|/usr/lib/*)
                    if ! linux_is_baseline_system_dependency "$dependency_path"; then
                        echo "unbundled non-baseline dependency leaked into $artifact: $dependency_path" >&2
                        exit 1
                    fi
                    ;;
                *)
                    echo "dependency resolved outside release bundle: $artifact -> $dependency_path" >&2
                    exit 1
                    ;;
            esac
        done < <(ldd "$artifact" | awk '/=> \// { print $3 } /^[[:space:]]*\// { print $1 }')
    }

    found_llvm=0
    test -x "$stage_root/libexec/vj-linker/bin/ld.lld"
    for artifact in "$stage_root"/bin/* "$stage_root"/lib/*.so* "$stage_root"/libexec/vj-linker/bin/ld.lld "$stage_root"/libexec/vj-linker/lib/*.so*; do
        test -f "$artifact"
        if ! linux_has_shared_dependencies "$artifact"; then
            continue
        fi
        dependencies="$(ldd "$artifact")"
        case "$dependencies" in
            *"not found"*|*"/home/runner/"*|*"/usr/local/"*|*"/opt/"*)
                echo "unresolved or build-machine dependency leaked into $artifact" >&2
                exit 1
                ;;
        esac
        case "$dependencies" in
            *libLLVM*) found_llvm=1 ;;
        esac
        check_linux_dependency_origins "$artifact"
    done
    for artifact in "$stage_root"/bin/*; do
        if linux_has_shared_dependencies "$artifact"; then
            readelf -d "$artifact" | grep -F '$ORIGIN/../lib' >/dev/null
        fi
    done
    for artifact in "$stage_root"/lib/*.so*; do
        if ldd "$artifact" | awk -v stage_root="$stage_root" '/=> \// && index($3, stage_root "/") == 1 { found = 1 } END { exit(found ? 0 : 1) }'; then
            readelf -d "$artifact" | grep -F '$ORIGIN' >/dev/null
        fi
    done
    readelf -d "$stage_root/libexec/vj-linker/bin/ld.lld" | grep -F '$ORIGIN/../lib' >/dev/null
    for artifact in "$stage_root"/libexec/vj-linker/lib/*.so*; do
        readelf -d "$artifact" | grep -F '$ORIGIN' >/dev/null
    done
    test "$found_llvm" = 1
else
    echo "need otool or ldd to inspect release dependencies" >&2
    exit 1
fi

echo "release stage dependency closure passed: $stage_root"
