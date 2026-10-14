#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"

# The GA gate compares ordinary source and checked-artifact product paths. Keep
# the runtime and the artifact producer in one authenticated configuration;
# building the default Debug runtime and then starting ReleaseFast artifacts
# makes the artifact identity check fail before any product behavior runs.
export VJ_ARTIFACT_CONFIGURATION="${VJ_ARTIFACT_CONFIGURATION:-ReleaseFast}"
if [[ "$VJ_ARTIFACT_CONFIGURATION" != "ReleaseFast" ]]; then
    echo "vjblog GA gate requires ReleaseFast artifact/runtime identity" >&2
    exit 1
fi

printf '%s\n' '== vjblog GA gate: native build =='
"$repo_root/scripts/maintenance/vj_build.sh" -Doptimize=ReleaseFast

# The guarded build creates the isolated artifact namespace. Resolve it after
# the build so a clean checkout can run this gate without an inherited path,
# while still rejecting shared or stale product directories below.
export VJ_ARTIFACT_ROOT="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
source "$repo_root/scripts/lib/artifacts/require_root.sh"

printf '%s\n' '== vjblog GA gate: release boundary =='
make check-vjblog-release-artifacts
make check-vjblog-npm-package
make check-vj-checked-package-invalidation
make check-vj-package-cycle-rejection

printf '%s\n' '== vjblog GA gate: React client =='
(cd "$repo_root/vjblog/client" && npm run check:api-contract && npm run check:runtime-config && npm run build)

printf '%s\n' '== vjblog GA gate: clean runtime and HTTP =='
make check-vjblog-clean-machine-onboarding
printf '%s\n' '== vjblog GA gate: checked artifact startup =='
# Produce the checked artifacts with this exact runtime generation.  Reusing
# an older .vjbuild directory makes a valid product change fail at the
# identity boundary before startup behavior is exercised.
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" npm --prefix "$repo_root/vjblog" run build:api
# Artifact startup is an independent product path. Do not reuse the GA
# process's source-runtime root: checked artifacts carry their producer
# identity and must be executed by the matching ReleaseFast runtime.
env -u VJ_ARTIFACT_ROOT VJ_ARTIFACT_CONFIGURATION="$VJ_ARTIFACT_CONFIGURATION" \
    make check-vjblog-native-artifact-startup
make check-vjblog-schema-lifecycle
make check-vjblog-publish-worker
make check-vjblog-publish-worker-loop
make check-vjblog-host-effects
make check-vjblog-api-http
make check-vjblog-jwt-migration-rehearsal
make check-vjblog-jwt-security

printf '%s\n' '== vjblog GA gate: Linux container substitute =='
make check-vjblog-linux-container

printf '%s\n' 'vjblog GA gate: PASS'
