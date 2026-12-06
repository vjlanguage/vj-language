#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
vj_build_script="${repo_root}/scripts/maintenance/vj_build.sh"

usage() {
    cat <<'EOF'
Usage: scripts/build/tooling/release_validate.sh

Run the canonical Stage 9 native-host release validation sequence:
1. release policy checks
2. native-host release build through install-vj-release
3. shipped artifact smoke commands on the rebuilt native artifact

This script is intentionally native-host only. Cross-target packaging evidence
still follows the documented release wrappers and host/toolchain rules in
docs/project/RELEASE.md.

Set VJ_RELEASE_EVIDENCE_DIR to retain a local publication-shaped archive,
SHA256SUMS, and publication.json after the staged bundle passes smoke checks.
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

host_os="$(uname -s)"
host_arch="$(uname -m)"

release_target=""
release_subpath=""
release_zig_target=""
release_binary=""
release_stdlib_dir=""
release_exe_name=""
release_identity=""
release_build_prefix=""

case "${host_os}:${host_arch}" in
    Darwin:arm64|Darwin:aarch64)
        release_target="release-macos-aarch64"
        release_subpath="macos-aarch64"
        release_zig_target="aarch64-macos.11.0.0"
        release_exe_name="vj"
        ;;
    Darwin:x86_64)
        release_target="release-macos-x86_64"
        release_subpath="macos-x86_64"
        release_zig_target="x86_64-macos.10.15.0"
        release_exe_name="vj"
        ;;
    Linux:x86_64)
        if ldd --version 2>&1 | grep -qi musl; then
            release_target="release-linux-musl-x86_64"
            release_subpath="linux-musl-x86_64"
            release_zig_target="x86_64-linux-musl"
        else
            release_target="release-linux-x86_64"
            release_subpath="linux-x86_64"
        fi
        release_exe_name="vj"
        ;;
    Linux:arm64|Linux:aarch64)
        if ldd --version 2>&1 | grep -qi musl; then
            release_target="release-linux-musl-aarch64"
            release_subpath="linux-musl-aarch64"
            release_zig_target="aarch64-linux-musl"
        else
            release_target="release-linux-aarch64"
            release_subpath="linux-aarch64"
        fi
        release_exe_name="vj"
        ;;
    *)
        echo "unsupported native-host release validation lane: ${host_os} ${host_arch}" >&2
        echo "document a host-specific release validation entrypoint before claiming Stage 9 closure for this host" >&2
        exit 1
        ;;
esac

release_identity="$(tr -d '\r\n' < VERSION)"
if [[ -z "${release_identity}" ]]; then
    echo "VERSION must contain the current release identity before release validation can stage a public bundle root" >&2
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
        "$@"
    )
}

policy_checks=(
    "check-vjblog-release-artifacts"
    "check-release-target-sources"
    "check-release-platform-matrix"
    "check-release-target-inventory"
    "check-release-target-drivers"
    "check-release-target-verification"
    "check-release-support-tiers"
    "check-release-artifact-layout"
    "check-release-artifact-contract"
    "check-release-archive-naming"
    "check-release-bundle-layout"
    "check-release-checksum-manifest"
    "check-release-candidate-checksum-manifest"
    "check-release-reproducibility"
    "check-release-host-prerequisites"
    "check-release-smoke-version"
    "check-release-smoke-hello-world"
    "check-release-smoke-basic-module-import"
    "check-release-shipped-artifact-smoke"
    "check-release-install-modes"
    "check-release-install-binary-inventory"
    "check-release-unpack-and-run"
    "check-release-ga-naming-scope"
    "check-release-package-manager-install"
    "check-release-vjpm-ga-decision"
    "check-release-vjpm-source-contract"
    "check-release-vjpm-truth-surface"
    "check-release-uninstall-steps"
    "check-release-upgrade-replacement"
    "check-release-prerelease-leftovers"
    "check-release-upgrade-baseline"
    "check-release-upgrade-observation"
    "check-release-upgrade-pair-readiness"
    "check-release-rollback-policy"
    "check-release-rollback-state"
    "check-release-validation-sequence"
)

echo "native_release_target=${release_target}"
echo "native_release_subpath=${release_subpath}"

for target in "${policy_checks[@]}"; do
    run_cmd make "${target}"
done

release_build_prefix="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-raw.XXXXXX")"
cleanup_release_build() {
    if [[ -n "${release_build_prefix}" ]]; then
        rm -rf "${release_build_prefix}"
    fi
}
trap cleanup_release_build EXIT

release_target_args=(-Doptimize=ReleaseFast -Drelease_subpath="${release_subpath}")
if [ -n "$release_zig_target" ]; then
    release_target_args+=("-Dtarget=$release_zig_target")
fi
release_target_args+=(--prefix "${release_build_prefix}")
# The guarded build wrapper normally prunes fresh `vj-*` temp roots as soon
# as it exits.  This root is a declared release-validation handoff: the
# caller must inspect and stage it after the build process returns.
export VJ_BUILD_PRESERVE_TEMP_ROOTS=1
run_cmd zig build "${release_target_args[@]}" install-vj-release
unset VJ_BUILD_PRESERVE_TEMP_ROOTS

mapfile -t release_roots < <(
    find "${release_build_prefix}/targets" -type f \
        -path "*/${release_subpath}/bin/${release_exe_name}" -perm -111 -print \
        | sed "s#/bin/${release_exe_name}\$##" | sort -u
)
if [[ "${#release_roots[@]}" -ne 1 ]]; then
    echo "expected exactly one release artifact root below ${release_build_prefix}, found ${#release_roots[@]}" >&2
    printf '  %s\n' "${release_roots[@]}" >&2
    exit 1
fi
release_root="${release_roots[0]}"
release_binary="${release_root}/bin/${release_exe_name}"
release_stdlib_dir="${release_root}/stdlib"
echo "native_release_artifact_root=${release_root}"
echo "native_release_binary=${release_binary}"

# `install-vj-release` emits raw target output with optional dynamic backends
# flat under lib/. The shipped stage moves those plugins under lib/vj/, which
# is the runtime loader's public bundle contract. Materialize that same
# target-root layout before exercising the rebuilt artifact through vjblog.
case "${host_os}" in
    Darwin) release_network_backend_name="libvj_network_backend.dylib" ;;
    Linux) release_network_backend_name="libvj_network_backend.so" ;;
    *) echo "unsupported native network backend layout: ${host_os}" >&2; exit 1 ;;
esac
release_network_backend="${release_root}/lib/${release_network_backend_name}"
release_linkage=""
release_target=""
if [[ -f "${release_root}/CPP-BUILD.json" ]]; then
    read -r release_target release_linkage < <(python3 - "${release_root}/CPP-BUILD.json" <<'PY'
import json
import sys

identity = json.load(open(sys.argv[1], encoding="utf-8"))["identity"]
configuration = identity["buildConfiguration"]
print(configuration["target"], configuration["linkage"])
PY
    )
fi
if [[ "${release_linkage}" == "static" ]]; then
    echo "native release artifact uses the self-contained static runtime; no network backend dylib/so is staged"
elif [[ "${release_target}" == linux-musl-* ]]; then
    echo "native musl CLI uses a dynamic musl runtime with bundled unwind support; no network backend dylib/so is staged"
else
    if [[ ! -f "${release_network_backend}" ]]; then
        echo "native dynamic release artifact is missing ${release_network_backend}" >&2
        exit 1
    fi
    run_cmd mkdir -p "${release_root}/lib/vj"
    run_cmd cp "${release_network_backend}" "${release_root}/lib/vj/${release_network_backend_name}"
fi

# A release candidate must exercise the real VJBlog API listener through HTTP
# with the same native artifact that will be staged below. The runner owns its
# server lifecycle and fails on every asserted HTTP or persistence regression.
# The target root itself is the canonical isolated namespace: it contains the
# matching `bin/vj` and `stdlib/` paths that the candidate process resolves.
run_cmd env VJ_ARTIFACT_ROOT="${release_root}" \
    VJ_CANDIDATE_BIN="${release_binary}" bash vjblog/tests/integration/test_jwt_api_http.sh

bundle_stage_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-validate.XXXXXX")"
cleanup() {
    rm -rf "${bundle_stage_dir}"
}
trap cleanup EXIT

bundle_root="${bundle_stage_dir}/${release_identity}"
bundle_binary="${bundle_root}/bin/${release_exe_name}"
bundle_stdlib_dir="${bundle_root}/stdlib"
bundle_lib_dir="${bundle_root}/lib"
bundle_docs_dir="${bundle_root}/docs"
bundle_changelog="${bundle_root}/CHANGELOG.md"
bundle_version_file="${bundle_root}/VERSION"
bundle_version_notes="${bundle_root}/VERSION-NOTES.md"
smoke_work_dir="${bundle_stage_dir}/smoke"
smoke_home_dir="${bundle_stage_dir}/home"
hello_smoke="${smoke_work_dir}/hello_world.vj"
module_import_smoke="${smoke_work_dir}/basic_module_import_smoke.vj"
clean_smoke_path="/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin"

run_cmd mkdir -p "${bundle_root}/bin"
run_cmd cp "${release_binary}" "${bundle_binary}"
run_cmd cp -R "${release_stdlib_dir}" "${bundle_stdlib_dir}"
release_source_stdlib_dir="${release_root}/cpp-runtime/stdlib"
if [[ -d "${release_source_stdlib_dir}/std" ]]; then
    # The raw install keeps source stdlib beside the checked package under
    # cpp-runtime/. A public unpacked bundle must carry that source tree under
    # its documented stdlib root so source-cold smoke can resolve std imports.
    run_cmd mkdir -p "${bundle_stdlib_dir}"
    run_cmd cp -R "${release_source_stdlib_dir}/std" "${bundle_stdlib_dir}/"
fi
run_cmd mkdir -p "${bundle_lib_dir}"
run_cmd cp -R "${release_root}/lib/." "${bundle_lib_dir}/"
run_cmd mkdir -p "${bundle_docs_dir}"
# Evidence is acquisition data, not a public release payload.  Exclude it
# before copying so a retained local evidence archive cannot be duplicated into
# every temporary release bundle.
run_cmd rsync -a --exclude='plan/evidence/' docs/ "${bundle_docs_dir}/"
run_cmd cp CHANGELOG.md "${bundle_changelog}"
run_cmd cp VERSION "${bundle_version_file}"
run_cmd cp VERSION-NOTES.md "${bundle_version_notes}"
run_cmd mkdir -p "${smoke_work_dir}"
run_cmd mkdir -p "${smoke_home_dir}"

cat > "${hello_smoke}" <<'EOF'
import io from "std.io"

func main() -> int {
    io.print("Hello, World!")
    return 0
}
EOF

cat > "${module_import_smoke}" <<'EOF'
import io from "std.io"

func main() -> int {
    io.print("module import smoke")
    return 0
}
EOF

echo "native_release_bundle_root=${bundle_root}"
echo "native_release_bundle_binary=${bundle_binary}"
echo "native_release_bundle_stdlib=${bundle_stdlib_dir}"
echo "native_release_bundle_docs=${bundle_docs_dir}"
echo "native_release_bundle_changelog=${bundle_changelog}"
echo "native_release_bundle_version=${bundle_version_file}"
echo "native_release_bundle_version_notes=${bundle_version_notes}"
echo "native_release_smoke_home=${smoke_home_dir}"
echo "native_release_smoke_path=${clean_smoke_path}"

run_cmd env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" --version
export VJ_DISABLE_INSTALLED_PACKAGES=1
run_cmd_in_dir "${smoke_work_dir}" env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" run "${hello_smoke}"
run_cmd_in_dir "${smoke_work_dir}" env HOME="${smoke_home_dir}" PATH="${clean_smoke_path}" "${bundle_binary}" run "${module_import_smoke}"
unset VJ_DISABLE_INSTALLED_PACKAGES

# An evidence acquisition may request a local publication-shaped archive after
# the staged bundle has passed every smoke check. This opt-in output is kept
# outside the product bundle and is never used as a release selector.
if [[ -n "${VJ_RELEASE_EVIDENCE_DIR:-}" ]]; then
    release_evidence_dir="$(cd "${VJ_RELEASE_EVIDENCE_DIR}" && pwd)"
    release_archive_dir="${release_evidence_dir}/release"
    release_archive="${release_archive_dir}/vj-${release_identity}-${release_subpath}.tar.gz"
    release_checksums="${release_archive_dir}/SHA256SUMS"
    run_cmd mkdir -p "${release_archive_dir}"
    if [[ "${host_os}" == "Darwin" ]]; then
        run_cmd env COPYFILE_DISABLE=1 tar --no-xattrs -C "${bundle_stage_dir}" -czf "${release_archive}" "${release_identity}"
    else
        run_cmd tar -C "${bundle_stage_dir}" -czf "${release_archive}" "${release_identity}"
    fi
    echo "+ shasum -a 256 ${release_archive} > ${release_checksums}"
    shasum -a 256 "${release_archive}" > "${release_checksums}"
    run_cmd shasum -a 256 -c "${release_checksums}"
    run_cmd python3 - "${release_evidence_dir}" "${release_archive}" "${release_checksums}" "${release_subpath}" "${release_identity}" <<'PY'
import hashlib
import json
import pathlib
import sys

evidence_dir = pathlib.Path(sys.argv[1])
archive = pathlib.Path(sys.argv[2])
checksums = pathlib.Path(sys.argv[3])
target = sys.argv[4]
release_identity = sys.argv[5]

def digest(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()

record = {
    "schema": "vj.release-publication-evidence.v1",
    "status": "passed-local-publication-shaped-archive",
    "target": target,
    "releaseIdentity": release_identity,
    "archive": str(archive),
    "archiveSha256": digest(archive),
    "checksums": str(checksums),
    "checksumsSha256": digest(checksums),
    "bundleRoot": release_identity + "/",
    "docsEvidenceExcluded": True,
    "smoke": ["--version", "source-cold hello-world", "std.io module import"],
    "publication": "local staged publication-shaped evidence; no external upload performed",
}
(evidence_dir / "publication.json").write_text(json.dumps(record, indent=2) + "\n")
PY
    run_cmd python3 scripts/checks/product/check_vj_static_release_artifact.py \
        "${release_evidence_dir}/publication.json" \
        --receipt "${release_root}/CPP-BUILD.json" \
        --output "${release_evidence_dir}/static-artifact-audit.json"
fi
