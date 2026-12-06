#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
vj_build_script="${repo_root}/scripts/maintenance/vj_build.sh"

usage() {
    cat <<'EOF'
Usage: scripts/build/tooling/release_upgrade_validate.sh

Run the focused Stage 9 older-to-newer prerelease upgrade proof:
1. upgrade-proof policy checks
2. build the current native release bundle
3. build an older v0.2.0-beta.1 baseline bundle in a temporary source copy
4. stage both unpacked bundle roots side by side
5. prove launcher migration from the older bundle path to the newer bundle path
6. remove the older bundle root and keep the newer bundle runnable
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

host_os="$(uname -s)"
host_arch="$(uname -m)"

release_subpath=""
release_zig_target=""
release_binary=""
release_stdlib_dir=""
release_exe_name=""

case "${host_os}:${host_arch}" in
    Darwin:arm64|Darwin:aarch64)
        release_subpath="macos-aarch64"
        release_zig_target="aarch64-macos.11.0.0"
        release_binary="zig-out/macos-aarch64/vj"
        release_stdlib_dir="zig-out/macos-aarch64/stdlib"
        release_exe_name="vj"
        ;;
    Darwin:x86_64)
        release_subpath="macos-x86_64"
        release_zig_target="x86_64-macos.10.15.0"
        release_binary="zig-out/macos-x86_64/vj"
        release_stdlib_dir="zig-out/macos-x86_64/stdlib"
        release_exe_name="vj"
        ;;
    Linux:x86_64)
        if ldd --version 2>&1 | grep -qi musl; then
            release_subpath="linux-musl-x86_64"
            release_zig_target="x86_64-linux-musl"
        else
            release_subpath="linux-x86_64"
        fi
        release_binary="zig-out/${release_subpath}/vj"
        release_stdlib_dir="zig-out/${release_subpath}/stdlib"
        release_exe_name="vj"
        ;;
    Linux:arm64|Linux:aarch64)
        if ldd --version 2>&1 | grep -qi musl; then
            release_subpath="linux-musl-aarch64"
            release_zig_target="aarch64-linux-musl"
        else
            release_subpath="linux-aarch64"
        fi
        release_binary="zig-out/${release_subpath}/vj"
        release_stdlib_dir="zig-out/${release_subpath}/stdlib"
        release_exe_name="vj"
        ;;
    *)
        echo "unsupported native-host prerelease-upgrade proof lane: ${host_os} ${host_arch}" >&2
        exit 1
        ;;
esac

baseline_release_identity="v0.2.0-beta.1"
current_release_identity="$(tr -d '\r\n' < VERSION)"
if [[ -z "${current_release_identity}" ]]; then
    echo "VERSION must contain the current release identity" >&2
    exit 1
fi
if [[ "${current_release_identity}" == "${baseline_release_identity}" ]]; then
    echo "current release identity must advance beyond ${baseline_release_identity} before upgrade proof can run" >&2
    exit 1
fi

run_cmd() {
    echo "+ $*"
    if [[ "${1:-}" == "zig" && "${2:-}" == "build" ]]; then
        shift 2
        "$vj_build_script" "$@"
        return
    fi
    "$@"
}

run_cmd_in_dir() {
    local dir="$1"
    shift
    echo "+ (cd $dir && $*)"
    (
        cd "$dir"
        if [[ "${1:-}" == "zig" && "${2:-}" == "build" ]]; then
            shift 2
            "$vj_build_script" "$@"
        else
            "$@"
        fi
    )
}

assert_first_line() {
    local expected="$1"
    shift
    local output
    echo "+ $*"
    output="$("$@")"
    local first_line
    first_line="$(printf '%s\n' "${output}" | sed -n '1p')"
    printf '%s\n' "${output}"
    if [[ "${first_line}" != "${expected}" ]]; then
        echo "expected first line '${expected}', got '${first_line}'" >&2
        exit 1
    fi
}

policy_checks=(
    "check-release-upgrade-baseline"
    "check-release-upgrade-observation"
    "check-release-upgrade-pair-readiness"
    "check-release-upgrade-proof"
)

for target in "${policy_checks[@]}"; do
    run_cmd make "${target}"
done

release_target_args=(-Doptimize=ReleaseFast -Drelease_subpath="${release_subpath}")
if [ -n "$release_zig_target" ]; then
    release_target_args+=("-Dtarget=$release_zig_target")
fi
run_cmd zig build "${release_target_args[@]}" install-vj-release

workspace_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-upgrade.XXXXXX")"
cleanup() {
    rm -rf "${workspace_root}"
}
trap cleanup EXIT

baseline_source_root="${workspace_root}/baseline-source"
validation_root="${workspace_root}/validation"
older_bundle_root="${validation_root}/vj-${baseline_release_identity}-${release_subpath}"
newer_bundle_root="${validation_root}/${current_release_identity}"
clean_home_dir="${workspace_root}/home"
clean_work_dir="${workspace_root}/work"
clean_path="/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin"
launcher_path="${validation_root}/active-vj.sh"
hello_program="${clean_work_dir}/hello_upgrade.vj"

run_cmd mkdir -p "${baseline_source_root}"
run_cmd mkdir -p "${validation_root}"
run_cmd mkdir -p "${clean_home_dir}"
run_cmd mkdir -p "${clean_work_dir}"

echo "+ copy current source tree to ${baseline_source_root}"
tar \
    --exclude=.git \
    --exclude=zig-out \
    --exclude=.zig-cache \
    --exclude=release \
    -cf - . | tar -C "${baseline_source_root}" -xf -

run_cmd perl -0pi -e 's/#define VJ_VERSION_PRERELEASE ".*?"/#define VJ_VERSION_PRERELEASE "beta.1"/g' "${baseline_source_root}/include/vj/version.hpp"
run_cmd perl -0pi -e 's/#define VJ_VERSION_STRING ".*?"/#define VJ_VERSION_STRING "0.2.0-beta.1"/g' "${baseline_source_root}/include/vj/version.hpp"
run_cmd perl -0pi -e 's/#define VJ_RELEASE_TAG ".*?"/#define VJ_RELEASE_TAG "v0.2.0-beta.1"/g' "${baseline_source_root}/include/vj/version.hpp"
run_cmd perl -0pi -e 's/#define VJ_CLI_VERSION_LINE ".*?"/#define VJ_CLI_VERSION_LINE "vjlanguage v0.2.0-beta.1"/g' "${baseline_source_root}/include/vj/version.hpp"
run_cmd perl -0pi -e 's/^v[^\r\n]+$/v0.2.0-beta.1/m' "${baseline_source_root}/VERSION"

run_cmd_in_dir "${baseline_source_root}" zig build "${release_target_args[@]}" install-vj-release

run_cmd mkdir -p "${older_bundle_root}/bin"
run_cmd mkdir -p "${newer_bundle_root}/bin"
run_cmd cp "${baseline_source_root}/${release_binary}" "${older_bundle_root}/bin/${release_exe_name}"
run_cmd cp -R "${baseline_source_root}/${release_stdlib_dir}" "${older_bundle_root}/stdlib"
run_cmd cp "${baseline_source_root}/VERSION" "${older_bundle_root}/VERSION"
run_cmd cp "${release_binary}" "${newer_bundle_root}/bin/${release_exe_name}"
run_cmd cp -R "${release_stdlib_dir}" "${newer_bundle_root}/stdlib"
run_cmd cp VERSION "${newer_bundle_root}/VERSION"

cat > "${launcher_path}" <<EOF
#!/usr/bin/env bash
exec "${older_bundle_root}/bin/${release_exe_name}" "\$@"
EOF
run_cmd chmod +x "${launcher_path}"

cat > "${hello_program}" <<'EOF'
func main() -> int {
    println("upgrade-proof");
    return 0;
}
EOF

echo "baseline_bundle_root=${older_bundle_root}"
echo "current_bundle_root=${newer_bundle_root}"
echo "launcher_path=${launcher_path}"

assert_first_line "vjlanguage ${baseline_release_identity}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${older_bundle_root}/bin/${release_exe_name}" --version
assert_first_line "vjlanguage ${baseline_release_identity}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${launcher_path}" --version
assert_first_line "vjlanguage ${current_release_identity}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${newer_bundle_root}/bin/${release_exe_name}" --version
assert_first_line "vjlanguage ${baseline_release_identity}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${older_bundle_root}/bin/${release_exe_name}" --version

cat > "${launcher_path}" <<EOF
#!/usr/bin/env bash
exec "${newer_bundle_root}/bin/${release_exe_name}" "\$@"
EOF
run_cmd chmod +x "${launcher_path}"

assert_first_line "vjlanguage ${current_release_identity}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${launcher_path}" --version
run_cmd_in_dir "${clean_work_dir}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${launcher_path}" run "${hello_program}"

run_cmd rm -rf "${older_bundle_root}"
if [[ -e "${older_bundle_root}" ]]; then
    echo "older bundle root still exists after manual leftover cleanup" >&2
    exit 1
fi

assert_first_line "vjlanguage ${current_release_identity}" env HOME="${clean_home_dir}" PATH="${clean_path}" "${launcher_path}" --version
