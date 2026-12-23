#!/usr/bin/env bash
# Produce the Linux and macOS VJ release archives and their checksum manifest.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
cd "$repo_root"
source "$repo_root/scripts/build/release/stage_manifest.sh"

# Forward only the product's existing build options. Omitting an option leaves
# its default with the build owner rather than duplicating that policy here.
build_selection_args=()
for arg in "$@"; do
    case "$arg" in
        *) echo "unsupported release build argument: $arg" >&2; exit 2 ;;
    esac
    build_selection_args+=("$arg")
done
if [ "${VJ_RELEASE_SKIP_BUILD:-0}" = "1" ] && [ "${#build_selection_args[@]}" -ne 0 ]; then
    echo "build selection flags cannot authenticate prebuilt artifacts; omit them when VJ_RELEASE_SKIP_BUILD=1" >&2
    exit 2
fi

release_identity="$(tr -d '\r\n' < VERSION)"
if [ -z "$release_identity" ]; then
    echo "VERSION must contain the release identity" >&2
    exit 1
fi

release_channel="${VJ_RELEASE_CHANNEL:-production}"
case "$release_channel" in
    candidate)
        selected_targets=("${release_candidate_targets[@]}")
        ;;
    production)
        selected_targets=("${release_production_targets[@]}")
        ;;
    *)
        echo "VJ_RELEASE_CHANNEL must be candidate or production; got $release_channel" >&2
        exit 2
        ;;
esac

# Explicit selected maps are staging inputs, not formal release approval.
# Verify the whole requested matrix before any build or output mutation. A
# runtime-only input map cannot authorize the existing formal archive entry.
if [ -n "${VJ_RELEASE_CPP_INPUTS:-}" ]; then
    python3 "$repo_root/scripts/build/release/cpp_release_inputs.py" check \
        --inputs "$VJ_RELEASE_CPP_INPUTS" "${selected_targets[@]}"
    echo "selected runtime inputs are verified; formal product release gates remain pending" >&2
    exit 1
fi

# Artifact discovery cannot establish which build owns a release. Require an
# explicit namespace before building or creating output; preverified stages
# already have their own input contract below.
if [ "${VJ_RELEASE_USE_STAGED:-0}" != "1" ]; then
    source "$repo_root/scripts/lib/artifacts/require_root.sh"
fi

release_output_base="${VJ_RELEASE_OUTPUT_DIR:-$repo_root/dist/$release_identity}"
if [ "$release_channel" = "candidate" ]; then
    # Keep candidate artifacts separate from production artifacts.
    output_dir="$release_output_base/candidate"
else
    output_dir="$release_output_base"
fi
if [ "${VJ_RELEASE_USE_STAGED:-0}" = "1" ]; then
    preflight_stage="${VJ_RELEASE_STAGE_DIR:-$output_dir/stage}"
    for target in "${selected_targets[@]}"; do
        if [ -e "$preflight_stage/vj-$release_identity-$target/CPP-RUNTIME.json" ]; then
            echo "runtime relocation stage cannot authorize formal product packaging" >&2
            exit 1
        fi
    done
fi

mkdir -p "$output_dir"

command -v tar >/dev/null
create_release_archive() {
    local stage_root="$1"
    local archive_path="$2"
    local bundle_name="$3"
    if [ "$(uname -s)" = "Darwin" ]; then
        COPYFILE_DISABLE=1 tar --no-xattrs -C "$stage_root" -czf "$archive_path" "$bundle_name"
    else
        tar -C "$stage_root" -czf "$archive_path" "$bundle_name"
    fi
}

if command -v shasum >/dev/null; then
    sha256_file() { shasum -a 256 "$1"; }
elif command -v sha256sum >/dev/null; then
    sha256_file() { sha256sum "$1"; }
else
    echo "need shasum or sha256sum to produce SHA256SUMS" >&2
    exit 1
fi

targets=()
for target in "${selected_targets[@]}"; do
    targets+=("$target:tar.gz:vj")
done

if [ "${VJ_RELEASE_SKIP_BUILD:-0}" != "1" ]; then
    zig_bin="${VJ_ZIG:-${ZIG:-zig}}"
    zig_version="$("$zig_bin" version)"
    case "$zig_version" in
        0.16.*) ;;
        *)
            echo "VJ release packaging requires Zig 0.16.x; got $zig_version from $zig_bin" >&2
            exit 1
            ;;
    esac
    echo "==> building the $release_channel release graph"
    if [ "$release_channel" = "production" ]; then
        release_build_steps=(release-all)
    else
        for target in "${selected_targets[@]}"; do
            release_build_steps+=("release-$target")
        done
    fi
    for step in "${release_build_steps[@]}"; do
        # Bash 3.2 treats an empty array expansion as unset under nounset.
        # Keep the actual invocation nonempty even when no flags were supplied.
        release_build_args=("$step")
        if [ "${#build_selection_args[@]}" -ne 0 ]; then
            release_build_args+=("${build_selection_args[@]}")
        fi
        ZIG="$zig_bin" bash scripts/maintenance/vj_build.sh "${release_build_args[@]}"
    done
else
    echo "==> packaging prebuilt native release artifacts"
fi

stage_root="${VJ_RELEASE_STAGE_DIR:-$output_dir/stage}"
if [ "${VJ_RELEASE_USE_STAGED:-0}" = "1" ]; then
    echo "==> packaging target-native verified release stages"
else
    for target in "${selected_targets[@]}"; do
        target_artifact_root="$VJ_ARTIFACT_ROOT"
        echo "==> staging $target from $target_artifact_root"
        VJ_ARTIFACT_ROOT="$target_artifact_root" \
            VJ_RELEASE_STAGE_DIR="$stage_root" \
            bash scripts/build/release/stage_artifacts.sh "$target"
    done
fi

for target in "${selected_targets[@]}"; do
    bash scripts/checks/release/check_release_stage_content_contract.sh "$stage_root/vj-$release_identity-$target"
done

for target_spec in "${targets[@]}"; do
    IFS=: read -r target archive_ext executable_name <<< "$target_spec"
    bundle_name="vj-$release_identity-$target"
    bundle_root="$stage_root/$bundle_name"
    archive_path="$output_dir/$bundle_name.$archive_ext"

    if [ ! -d "$bundle_root" ]; then
        echo "release stage did not produce $bundle_root" >&2
        exit 1
    fi

    create_release_archive "$stage_root" "$archive_path" "$bundle_name"
    for tool in "${release_tools[@]}"; do
        tar -tzf "$archive_path" | grep -Fx "$bundle_name/bin/$tool" >/dev/null
    done
    for runtime_file in "${release_private_runtime_files[@]}"; do
        tar -tzf "$archive_path" | grep -Fx "$bundle_name/$runtime_file" >/dev/null
    done
    linker_required=true
    if grep -Fxq 'capability llvm-backend disabled' "$bundle_root/RUNTIME-DEPENDENCIES.txt"; then
        linker_required=false
    fi
    case "$target" in
        macos-*) linker_name=ld64.lld ;;
        linux-*)
            linker_name=ld.lld
            if [ "$linker_required" = true ]; then
                tar -tzf "$archive_path" | awk -v bundle="$bundle_name" '
                    index($0, bundle "/lib/libLLVM") == 1 ||
                    index($0, bundle "/libexec/vj-linker/lib/libLLVM") == 1 { found = 1 }
                    END { exit !found }
                '
            fi
            ;;
        *) echo "unsupported release target $target" >&2; exit 1 ;;
    esac
    if [ "$linker_required" = true ]; then
        tar -tzf "$archive_path" | grep -Fx "$bundle_name/libexec/vj-linker/bin/$linker_name" >/dev/null
    fi
    tar -tzf "$archive_path" | grep -Fx "$bundle_name/VERSION" >/dev/null
    tar -tzf "$archive_path" | grep -Fx "$bundle_name/stdlib/stdlib.vjsi" >/dev/null
    python3 scripts/build/tooling/generate_release_sbom.py \
        --bundle "$bundle_root" \
        --archive "$archive_path" \
        --target "$target" \
        --output "$output_dir/sbom/$bundle_name.spdx.json"
    echo "==> packaged $(basename "$archive_path")"
done

# Publish Agent assets beside the compiler archives with the same release identity.
python3 integrations/agent/mcp/package.py "$output_dir"
python3 integrations/agent/skills/package.py "$output_dir"
agent_archives=(
    "vjlanguage-docs-mcp-${release_identity#v}.tgz"
    "vj-skills-$release_identity.tar.gz"
)
archive_names=()
for target_spec in "${targets[@]}"; do
    IFS=: read -r target archive_ext _ <<< "$target_spec"
    archive_names+=("vj-$release_identity-$target.$archive_ext")
done
manifest="$output_dir/SHA256SUMS"
(
    cd "$output_dir"
    for archive_name in "${archive_names[@]}" "${agent_archives[@]}"; do
        sha256_file "$archive_name" || exit 1
    done
) > "$manifest"
echo "==> wrote $manifest"
