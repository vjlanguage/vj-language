#!/usr/bin/env bash
# Materialize formal release stages from target-specific raw Zig build output.

set -euo pipefail

# Selected inputs carry exact content roots; they must never enter the
# legacy target-directory reconstruction below.
if [ "${1:-}" = "--cpp-inputs" ]; then
    if [ "$#" -lt 3 ]; then
        echo "usage: $0 --cpp-inputs <input-map> <target> [...]" >&2
        exit 2
    fi
    selected_inputs="$2"
    shift 2
    selected_repo="$(cd "$(dirname "$0")/../../.." && pwd)"
    selected_version="$(tr -d '\r\n' < "$selected_repo/VERSION")"
    selected_destination="${VJ_RELEASE_STAGE_DIR:-$selected_repo/dist/$selected_version/stage}"
    exec python3 "$selected_repo/scripts/build/release/cpp_release_inputs.py" stage \
        --inputs "$selected_inputs" --destination "$selected_destination" \
        --version "$selected_version" "$@"
fi

source "$(cd "$(dirname "$0")" && pwd)/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
cd "$repo_root"
source "$repo_root/scripts/build/release/stage_manifest.sh"

release_identity="$(tr -d '\r\n' < VERSION)"
if [ -z "$release_identity" ]; then
    echo "VERSION must contain the release identity" >&2
    exit 1
fi

stage_root="${VJ_RELEASE_STAGE_DIR:-$repo_root/dist/$release_identity/stage}"
artifact_root="$VJ_ARTIFACT_ROOT"
if [ "$#" -gt 0 ]; then
    targets=("$@")
else
    targets=("${release_targets[@]}")
fi

stage_macos_dependency() {
    local source_path="$1"
    local bundle_root="$2"
    local library_name
    library_name="$(basename "$source_path")"
    local staged_path="$bundle_root/lib/$library_name"

    if [ -e "$staged_path" ]; then
        return
    fi
    if [ ! -f "$source_path" ]; then
        echo "missing macOS runtime dependency $source_path" >&2
        exit 1
    fi

    cp -L "$source_path" "$staged_path"
    install_name_tool -id "@rpath/$library_name" "$staged_path"

    while IFS= read -r dependency_path; do
        if [ "$dependency_path" = "$source_path" ]; then
            continue
        fi
        stage_macos_dependency "$dependency_path" "$bundle_root"
        install_name_tool -change "$dependency_path" "@rpath/$(basename "$dependency_path")" "$staged_path"
    done < <(otool -L "$staged_path" | awk 'NR > 1 && $1 ~ /^\// && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\// { print $1 }')
}

rewrite_macos_staged_dependencies() {
    local bundle_root="$1"
    local staged_library
    while IFS= read -r staged_library; do
        while IFS= read -r dependency_path; do
            local staged_dependency="$bundle_root/lib/$(basename "$dependency_path")"
            if [ ! -f "$staged_dependency" ]; then
                echo "missing staged macOS dependency $dependency_path for $staged_library" >&2
                exit 1
            fi
            install_name_tool -change "$dependency_path" "@rpath/$(basename "$dependency_path")" "$staged_library"
        done < <(otool -L "$staged_library" | awk 'NR > 1 && $1 ~ /^\// && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\// { print $1 }')
    done < <(find "$bundle_root/lib" -type f -name '*.dylib' -print)
}

stage_macos_linker_dependency() {
    local source_path="$1"
    local toolchain_root="$2"
    local bundle_root="$3"
    local library_name
    library_name="$(basename "$source_path")"
    local staged_path="$toolchain_root/lib/$library_name"
    local canonical_path="$bundle_root/lib/$library_name"

    if [ -e "$staged_path" ]; then
        return
    fi
    if [ -f "$canonical_path" ] && cmp -s "$source_path" "$canonical_path"; then
        return
    fi
    if [ ! -f "$source_path" ]; then
        echo "missing macOS bundled-linker dependency $source_path" >&2
        exit 1
    fi

    cp -L "$source_path" "$staged_path"
    install_name_tool -id "@rpath/$library_name" "$staged_path"
    while IFS= read -r dependency_path; do
        if [ "$dependency_path" = "$source_path" ]; then
            continue
        fi
        stage_macos_linker_dependency "$dependency_path" "$toolchain_root" "$bundle_root"
        install_name_tool -change "$dependency_path" "@rpath/$(basename "$dependency_path")" "$staged_path"
    done < <(otool -L "$staged_path" | awk 'NR > 1 && $1 ~ /^\// && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\// { print $1 }')
}

rewrite_macos_linker_dependencies() {
    local toolchain_root="$1"
    local bundle_root="$2"
    local staged_library
    while IFS= read -r staged_library; do
        while IFS= read -r dependency_path; do
            local staged_dependency="$toolchain_root/lib/$(basename "$dependency_path")"
            local canonical_dependency="$bundle_root/lib/$(basename "$dependency_path")"
            if [ ! -f "$staged_dependency" ] && [ ! -f "$canonical_dependency" ]; then
                echo "missing staged macOS bundled-linker dependency $dependency_path for $staged_library" >&2
                exit 1
            fi
            install_name_tool -change "$dependency_path" "@rpath/$(basename "$dependency_path")" "$staged_library"
        done < <(otool -L "$staged_library" | awk 'NR > 1 && $1 ~ /^\// && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\// { print $1 }')
    done < <(find "$toolchain_root/lib" -type f -name '*.dylib' -print)
}

remove_macos_external_rpaths() {
    local artifact="$1"
    local rpath
    while IFS= read -r rpath; do
        case "$rpath" in
            @loader_path|@loader_path/*) ;;
            *) install_name_tool -delete_rpath "$rpath" "$artifact" ;;
        esac
    done < <(otool -l "$artifact" | awk '$1 == "cmd" && $2 == "LC_RPATH" { found = 1; next } found && $1 == "path" { print $2; found = 0 }')
}

add_macos_rpath_once() {
    local artifact="$1"
    local rpath="$2"
    if otool -l "$artifact" | awk '$1 == "cmd" && $2 == "LC_RPATH" { found = 1; next } found && $1 == "path" { print $2; found = 0 }' | grep -Fx "$rpath" >/dev/null; then
        return
    fi
    install_name_tool -add_rpath "$rpath" "$artifact"
}

deduplicate_linker_runtime() {
    local bundle_root="$1"
    local private_library
    while IFS= read -r private_library; do
        local canonical_library="$bundle_root/lib/$(basename "$private_library")"
        if [ -e "$canonical_library" ] && cmp -s "$private_library" "$canonical_library"; then
            rm -f "$private_library"
        fi
    done < <(find "$bundle_root/libexec/vj-linker/lib" \( -type f -o -type l \) -print)
}

linux_is_baseline_system_dependency() {
    case "$(basename "$1")" in
        ld-linux-*.so*|libc.so.6|libm.so.6|libdl.so.2|librt.so.1|libpthread.so.0|libutil.so.1|libresolv.so.2)
            return 0
            ;;
        *)
            return 1
            ;;
    esac
}

stage_linux_dependency() {
    local source_path="$1"
    local bundle_root="$2"
    local library_name
    library_name="$(basename "$source_path")"
    local staged_path="$bundle_root/lib/$library_name"

    if [ -e "$staged_path" ]; then
        return
    fi
    if [ ! -f "$source_path" ]; then
        echo "missing Linux runtime dependency $source_path" >&2
        exit 1
    fi

    cp -L "$source_path" "$staged_path"
    while IFS= read -r dependency_path; do
        if linux_is_baseline_system_dependency "$dependency_path"; then
            continue
        fi
        stage_linux_dependency "$dependency_path" "$bundle_root"
    done < <(ldd "$staged_path" | awk '/=> \// { print $3 } /^[[:space:]]*\// { print $1 }')
    patchelf --set-rpath '$ORIGIN' "$staged_path"
}

stage_linux_dependencies_of() {
    local artifact="$1"
    local bundle_root="$2"
    while IFS= read -r dependency_path; do
        if linux_is_baseline_system_dependency "$dependency_path"; then
            continue
        fi
        stage_linux_dependency "$dependency_path" "$bundle_root"
    done < <(ldd "$artifact" | awk '/=> \// { print $3 } /^[[:space:]]*\// { print $1 }')
}

stage_linux_linker_dependency() {
    local source_path="$1"
    local linker_root="$2"
    local bundle_root="$3"
    local library_name
    library_name="$(basename "$source_path")"
    local staged_path="$linker_root/lib/$library_name"
    local canonical_path="$bundle_root/lib/$library_name"

    if [ -e "$staged_path" ]; then
        return
    fi
    if [ -f "$canonical_path" ] && cmp -s "$source_path" "$canonical_path"; then
        return
    fi
    if [ ! -f "$source_path" ]; then
        echo "missing Linux bundled-linker dependency $source_path" >&2
        exit 1
    fi

    cp -L "$source_path" "$staged_path"
    while IFS= read -r dependency_path; do
        if linux_is_baseline_system_dependency "$dependency_path"; then
            continue
        fi
        stage_linux_linker_dependency "$dependency_path" "$linker_root" "$bundle_root"
    done < <(ldd "$staged_path" | awk '/=> \// { print $3 } /^[[:space:]]*\// { print $1 }')
    patchelf --set-rpath '$ORIGIN' "$staged_path"
}

stage_target_vendor_link_archives() {
    local target="$1"
    local bundle_root="$2"
    local vendor_root="${VJ_ARTIFACT_ROOT:?VJ_ARTIFACT_ROOT must name the isolated product namespace}/vendor/$target"
    local linker_sysroot="$bundle_root/libexec/vj-linker/sysroot/lib"

    mkdir -p "$linker_sysroot"
    for archive_spec in "${release_vendor_link_archives[@]}"; do
        local source_relative="${archive_spec%%:*}"
        local staged_name="${archive_spec##*:}"
        local source_archive="$vendor_root/$source_relative"
        if [ ! -f "$source_archive" ]; then
            echo "release target $target is missing target-matched vendor link archive $source_archive" >&2
            exit 1
        fi
        cp "$source_archive" "$linker_sysroot/$staged_name"
    done
}

stage_llvm_runtime() {
    local target="$1"
    local bundle_root="$2"

    case "$target" in
        macos-*)
            local backend_library="$bundle_root/lib/$(release_llvm_backend_library_for_target "$target")"
            local llvm_dependency
            llvm_dependency="$(otool -L "$backend_library" | awk '$1 ~ /libLLVM.*\.dylib$/ { print $1; exit }')"
            if [ -z "$llvm_dependency" ] || [ ! -f "$llvm_dependency" ]; then
                echo "release target $target did not resolve a copyable LLVM dylib" >&2
                exit 1
            fi
            stage_macos_dependency "$llvm_dependency" "$bundle_root"
            rewrite_macos_staged_dependencies "$bundle_root"
            deduplicate_linker_runtime "$bundle_root"
            for tool in "${release_tools[@]}"; do
                llvm_dependency="$(otool -L "$bundle_root/bin/$tool" | awk '$1 ~ /libLLVM.*\.dylib$/ { print $1; exit }')"
                if [ -n "$llvm_dependency" ]; then
                    install_name_tool -change "$llvm_dependency" "@rpath/libLLVM.dylib" "$bundle_root/bin/$tool"
                    add_macos_rpath_once "$bundle_root/bin/$tool" '@loader_path/../lib'
                fi
                remove_macos_external_rpaths "$bundle_root/bin/$tool"
            done
            while IFS= read -r dynamic_library; do
                remove_macos_external_rpaths "$dynamic_library"
                add_macos_rpath_once "$dynamic_library" '@loader_path'
            done < <(find "$bundle_root/lib" -type f -name '*.dylib' -print)
            local linker_root="$bundle_root/libexec/vj-linker"
            local linker_binary="$linker_root/bin/ld64.lld"
            local linker_dependencies=()
            mapfile -t linker_dependencies < <(otool -L "$linker_binary" | awk 'NR > 1 && $1 ~ /^\// && $1 !~ /^\/usr\/lib\// && $1 !~ /^\/System\// { print $1 }')
            for dependency_path in "${linker_dependencies[@]}"; do
                stage_macos_linker_dependency "$dependency_path" "$linker_root" "$bundle_root"
            done
            for dependency_path in "${linker_dependencies[@]}"; do
                install_name_tool -change "$dependency_path" "@rpath/$(basename "$dependency_path")" "$linker_binary"
            done
            rewrite_macos_linker_dependencies "$linker_root" "$bundle_root"
            remove_macos_external_rpaths "$linker_binary"
            while IFS= read -r dynamic_library; do
                remove_macos_external_rpaths "$dynamic_library"
            done < <(find "$linker_root/lib" -type f -name '*.dylib' -print)
            linker_dynamic_library="$(find "$linker_root/lib" -type f -name '*.dylib' -print -quit)"
            if [ -n "$linker_dynamic_library" ]; then
                add_macos_rpath_once "$linker_binary" '@loader_path/../lib'
                while IFS= read -r dynamic_library; do
                    add_macos_rpath_once "$dynamic_library" '@loader_path'
                    add_macos_rpath_once "$dynamic_library" '@loader_path/../../../lib'
                done < <(find "$linker_root/lib" -type f -name '*.dylib' -print)
            fi
            # LLD and VJ are built against the same target-matched libLLVM.
            # Reuse the bundle's one canonical copy instead of duplicating it.
            add_macos_rpath_once "$linker_binary" '@loader_path/../../../lib'
            ;;
        linux-*)
            command -v patchelf >/dev/null
            local backend_library="$bundle_root/lib/$(release_llvm_backend_library_for_target "$target")"
            local llvm_dependency
            llvm_dependency="$(ldd "$backend_library" | awk '/libLLVM.* => / { print $3; exit }')"
            if [ -z "$llvm_dependency" ] || [ ! -f "$llvm_dependency" ]; then
                echo "release target $target did not resolve a copyable LLVM shared library" >&2
                exit 1
            fi
            stage_linux_dependency "$llvm_dependency" "$bundle_root"
            # Zig records the build-time LLVM search directory on the backend.
            # The released backend must resolve its bundled LLVM sibling only.
            patchelf --set-rpath '$ORIGIN' "$backend_library"
            for tool in "${release_tools[@]}"; do
                stage_linux_dependencies_of "$bundle_root/bin/$tool" "$bundle_root"
                patchelf --set-rpath '$ORIGIN/../lib' "$bundle_root/bin/$tool"
            done
            local linker_root="$bundle_root/libexec/vj-linker"
            local linker_binary="$linker_root/bin/ld.lld"
            deduplicate_linker_runtime "$bundle_root"
            patchelf --set-rpath '$ORIGIN/../lib:$ORIGIN/../../../lib' "$linker_binary"
            while IFS= read -r dependency_path; do
                if linux_is_baseline_system_dependency "$dependency_path"; then
                    continue
                fi
                stage_linux_linker_dependency "$dependency_path" "$linker_root" "$bundle_root"
            done < <(ldd "$linker_binary" | awk '/=> \// { print $3 } /^[[:space:]]*\// { print $1 }')
            patchelf --set-rpath '$ORIGIN/../lib:$ORIGIN/../../../lib' "$linker_binary"
            while IFS= read -r dynamic_library; do
                patchelf --set-rpath '$ORIGIN:$ORIGIN/../../../lib' "$dynamic_library"
            done < <(find "$linker_root/lib" -type f \( -name '*.so' -o -name '*.so.*' \) -print)
            ;;
        *)
            echo "unsupported release target $target" >&2
            exit 1
            ;;
    esac
}

mkdir -p "$stage_root"
stage_root="$(cd "$stage_root" && pwd)"

for target in "${targets[@]}"; do
    raw_root="$artifact_root/$target"
    bundle_name="vj-$release_identity-$target"
    bundle_root="$stage_root/$bundle_name"

    for tool in "${release_tools[@]}"; do
        if [ ! -f "$raw_root/bin/$tool" ]; then
            echo "release target $target is missing tool $raw_root/bin/$tool" >&2
            exit 1
        fi
    done
    for library in "${release_static_libraries[@]}"; do
        if [ ! -f "$raw_root/lib/$library" ]; then
            echo "release target $target is missing runtime library $raw_root/lib/$library" >&2
            exit 1
        fi
    done
    for archive in "${release_private_link_archives[@]}"; do
        if [ ! -f "$raw_root/lib/$archive" ]; then
            echo "release target $target is missing private linker archive $raw_root/lib/$archive" >&2
            exit 1
        fi
    done
    core_library=""
    core_library="$(release_core_library_for_target "$target")"
    if [ ! -f "$raw_root/lib/$core_library" ]; then
        echo "release target $target is missing compiler core artifact $raw_root/lib/$core_library" >&2
        exit 1
    fi
    backend_library="$(release_llvm_backend_library_for_target "$target")"
    if [ ! -f "$raw_root/lib/$backend_library" ]; then
        echo "release target $target is missing LLVM backend library $raw_root/lib/$backend_library" >&2
        exit 1
    fi
    optional_backend_libraries=()
    while IFS= read -r optional_backend; do
        optional_backend_libraries+=("$optional_backend")
        if [ ! -f "$raw_root/lib/$optional_backend" ]; then
            echo "release target $target is missing optional backend library $raw_root/lib/$optional_backend" >&2
            exit 1
        fi
    done < <(release_optional_backend_libraries_for_target "$target")
    for linker_path in "${release_private_linker[@]}"; do
        if [ ! -e "$raw_root/$linker_path" ]; then
            echo "release target $target is missing bundled linker payload $raw_root/$linker_path" >&2
            exit 1
        fi
    done
    for module_file in "${release_public_stdlib_files[@]}"; do
        if [ ! -f "$raw_root/stdlib/$module_file" ]; then
            echo "release target $target is missing public stdlib file $raw_root/stdlib/$module_file" >&2
            exit 1
        fi
    done

    rm -rf "$bundle_root"
    mkdir -p "$bundle_root/bin" "$bundle_root/lib/vj" "$bundle_root/libexec" "$bundle_root/stdlib" "$bundle_root/docs" "$bundle_root/include/vj"
    for tool in "${release_tools[@]}"; do
        cp "$raw_root/bin/$tool" "$bundle_root/bin/$tool"
    done
    # Native introspection registration emitted by `vj build` includes the
    # public C++ runtime type contract. Keep the checked-in header surface
    # beside the executable so clean extracted bundles can compile the
    # generated object without relying on the source checkout.
    for source_header in "$repo_root"/include/vj/*; do
        cp -R "$source_header" "$bundle_root/include/vj/"
    done
    cp -R "$raw_root/libexec/vj-linker" "$bundle_root/libexec/vj-linker"
    mkdir -p "$bundle_root/libexec/vj-linker/sysroot/lib"
    for library in "${release_static_libraries[@]}"; do
        cp "$raw_root/lib/$library" "$bundle_root/lib/$library"
    done
    for archive in "${release_private_link_archives[@]}"; do
        cp "$raw_root/lib/$archive" "$bundle_root/libexec/vj-linker/sysroot/lib/$archive"
    done
    cp "$raw_root/lib/$core_library" "$bundle_root/lib/$core_library"
    cp "$raw_root/lib/$backend_library" "$bundle_root/lib/$backend_library"
    for optional_backend in "${optional_backend_libraries[@]}"; do
        cp "$raw_root/lib/$optional_backend" "$bundle_root/lib/vj/$optional_backend"
    done
    stage_target_vendor_link_archives "$target" "$bundle_root"
    stage_llvm_runtime "$target" "$bundle_root"
    for module_file in "${release_public_stdlib_files[@]}"; do
        module_dir="$(dirname "$module_file")"
        mkdir -p "$bundle_root/stdlib/$module_dir"
        cp "$raw_root/stdlib/$module_file" "$bundle_root/stdlib/$module_file"
    done
    # Native release builds publish the authenticated execution and semantic
    # packages beside the public modules. Cross-target builds may not execute
    # their target CLI, so absence remains explicit until that target has a
    # host-side package producer.
    for package_file in stdlib.vjp stdlib.vjsi; do
        if [ -f "$raw_root/stdlib/$package_file" ]; then
            cp "$raw_root/stdlib/$package_file" "$bundle_root/stdlib/$package_file"
        fi
    done
    for document_dir in "${release_documentation[@]}"; do
        cp -R "docs/$document_dir" "$bundle_root/docs/$document_dir"
    done
    cp "${release_metadata[@]}" "$bundle_root/"

    if [[ "$target" == macos-* ]]; then
        codesign_identity="${VJ_RELEASE_CODESIGN_IDENTITY:--}"
        require_developer_id="${VJ_RELEASE_REQUIRE_DEVELOPER_ID:-0}"
        if [ "$require_developer_id" = "1" ] && [ "$codesign_identity" = "-" ]; then
            echo "formal macOS release staging requires VJ_RELEASE_CODESIGN_IDENTITY" >&2
            exit 1
        fi
        while IFS= read -r dynamic_library; do
            codesign --force --sign "$codesign_identity" "$dynamic_library"
        done < <(find "$bundle_root/lib" -type f -name '*.dylib' -print)
        while IFS= read -r dynamic_library; do
            codesign --force --sign "$codesign_identity" "$dynamic_library"
        done < <(find "$bundle_root/libexec/vj-linker/lib" -type f -name '*.dylib' -print)
        for tool in "${release_tools[@]}"; do
            codesign --force --sign "$codesign_identity" "$bundle_root/bin/$tool"
        done
        codesign --force --sign "$codesign_identity" "$bundle_root/libexec/vj-linker/bin/ld64.lld"
        while IFS= read -r dynamic_library; do
            codesign --verify --strict "$dynamic_library"
        done < <(find "$bundle_root/lib" -type f -name '*.dylib' -print)
        while IFS= read -r dynamic_library; do
            codesign --verify --strict "$dynamic_library"
        done < <(find "$bundle_root/libexec/vj-linker/lib" -type f -name '*.dylib' -print)
        for tool in "${release_tools[@]}"; do
            codesign --verify --strict "$bundle_root/bin/$tool"
        done
        codesign --verify --strict "$bundle_root/libexec/vj-linker/bin/ld64.lld"
        if [ "$require_developer_id" = "1" ]; then
            while IFS= read -r signed_artifact; do
                codesign -dv "$signed_artifact" 2>&1 | grep -F 'Authority=Developer ID Application:' >/dev/null
            done < <(
                find "$bundle_root/lib" -type f -name '*.dylib' -print
                find "$bundle_root/libexec/vj-linker/lib" -type f -name '*.dylib' -print
                find "$bundle_root/bin" -type f -print
                printf '%s\n' "$bundle_root/libexec/vj-linker/bin/ld64.lld"
            )
        fi
    fi

    while IFS= read -r unexpected_stdlib_file; do
        case "$(basename "$unexpected_stdlib_file")" in
            stdlib.vjp|stdlib.vjsi) ;;
            *) echo "release stage $target contains forbidden stdlib root file: $unexpected_stdlib_file" >&2; exit 1 ;;
        esac
    done < <(find "$bundle_root/stdlib" -maxdepth 1 -type f -print)
    bash "$repo_root/scripts/distribution/write_release_dependency_inventory.sh" \
        "$bundle_root" "$bundle_root/RUNTIME-DEPENDENCIES.txt"
    python3 "$repo_root/scripts/checks/release/check_release_cli_module_boundary.py" "$bundle_root"
    python3 "$repo_root/scripts/checks/release/check_release_linker_runtime_dedup.py" "$bundle_root"
    bash "$repo_root/scripts/build/tooling/write_optional_module_manifest.sh" \
        "$bundle_root" "${optional_backend_libraries[@]}"
    (
        cd "$stage_root"
        find "$bundle_name" -type f -print | LC_ALL=C sort > "$bundle_root/MANIFEST"
    )
    echo "==> staged $bundle_name"
done
