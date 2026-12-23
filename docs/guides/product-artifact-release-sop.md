# VJ Product Artifact Release SOP

This procedure covers Linux deployment artifacts for VJ Blog (`blog.vjlang.com`),
the official website (`vjlang.com`), and the independent package registry
(`packages.vjlang.com`). The package scripts assemble artifacts;
they do not install or deploy them to a live host.

## Release filenames

Use a calendar release version based on the release date in Asia/Singapore and
name archives consistently across products and destinations. The first package
for a product on a date has no revision suffix; each repeated same-day package
increments the revision immediately after the date:

```text
vjblog-vYYYY.MM.DD[-rN]-ubuntu24.04-amd64.tar.gz
vj-website-vYYYY.MM.DD[-rN]-ubuntu24.04-amd64.tar.gz
vj-registry-vYYYY.MM.DD[-rN]-ubuntu24.04-amd64.tar.gz
```

Use `-r2` for the second package, `-r3` for the third, and continue incrementing
for each same-day revision. Check both the evidence and Downloads directories
to select the next number. Never overwrite an existing archive. Use the
identical basename in the unique evidence directory and the user's Downloads
directory.

## Artifact identity

Before building, record the product, version, source revision, target OS and
architecture, build owner, build image/toolchain, time budget, retained inputs,
evidence location, and cleanup boundary. Record whether the worktree contains
changes. Include in-scope dirty source when requested and identify it in the
artifact evidence. Never silently replace an existing output archive.

For isolated builds, preserve raw logs and the final archive under a unique
`docs/plan/evidence/` directory. Record archive size, SHA-256, executable
architecture, package inventory, and the exact validation performed. Retire only
containers and temporary directories created for that build. Do not remove
shared caches, prior releases, unrelated containers, or user files.

## VJ Blog

VJ Blog ships a single executable per target with its API commands and React
frontend embedded. Use the maintained packagers:

```sh
scripts/product/vjblog/package_single_linux.sh \
  <amd64-build-root> <frontend-dist> <new-output.tar.gz>
```

The script builds checked API, migration, and worker programs from the current
repository sources inside its Ubuntu release image, embeds them with the
target-matched `vj-run`, frontend, and image-style configuration, and invokes
the maintained deployment integration test. For separate native packages, use
`scripts/product/vjblog/package_nodefree_linux.sh` with both architecture build
roots. Read `scripts/product/vjblog/deployment/single/DEPLOYMENT.md` for the
service and state requirements. Keep the existing VJ Blog database, keys, OSS
scope, public origin, and server-owned configuration during an upgrade.

## Official website

Build the public and admin applications from `website/` using the committed
lockfiles:

```sh
npm ci
npm --prefix admin ci
npm run lint
npm --prefix admin run lint
npm run build:all
```

The combined `website/dist` is the static input to the full deployment packager.
The package requires an AMD64 compiler root with matching `bin/vj` and
`bin/vj-run` executables. Build that root for the deployment target with the
project build wrapper; Linux x86_64 executables use dynamic glibc and disable
the x86_64 Ice Lake SIMD implementation to match the generic release CPU
baseline. On a Linux x86_64 builder, select the VJ Zig C++ wrapper for the
direct-code owner:

```sh
VJ_DIRECT_CXX_COMPILER="$PWD/scripts/build/tooling/vj_linux_cxx.sh" \
  scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast \
  -Dtarget=x86_64-linux-gnu.2.35 -Dllvm=false install-vj-release
```

Use the artifact root printed by the build and ensure it contains both
`bin/vj` and `bin/vj-run`. Then package it:

```sh
scripts/product/website/package_single_linux.sh \
  <amd64-build-root> website/dist <new-output.tar.gz>
```

The script compiles `website/api/server.vj` from the same repository revision,
embeds it in the Linux standalone runner, and packages it with both frontend
surfaces, Nginx routing, systemd unit, license, and deployment instructions.
The archive includes `BUILD-INFO.json` with the source revision, worktree state,
target, and runtime build identity.
Review `scripts/product/website/deployment/DEPLOYMENT.md` for the Ubuntu 24.04
host setup. The archive has no production secrets, database snapshot, or TLS
certificate. Supply a matching `WEBSITE_API_ORIGIN`, admin credentials, and
optional website-only OSS credentials at install time.

## Acceptance and reporting

Verify the archive can be listed and extracted, the executable is an ELF for
the declared CPU architecture, and the package contains the current public and
admin assets, runtime configuration, license, and deployment guide. In an
Ubuntu 24.04 environment matching the archive architecture, start the bundled
API with disposable credentials and database, then verify `/api/health`, the
public site, `/admin/`, and administrator session/login through the packaged
Nginx routes. For application-level checks, run
`python3 website/api/tests/check_http.py <matching-vj>`; this checks the API
source and a checked program and uses disposable state and local OSS fixtures.
For a packaged website acceptance run, use
`scripts/product/website/test_ubuntu24_package.sh <package.tar.gz>`; it starts
the archive's API and Nginx in a disposable Ubuntu 24.04 container, verifies
the public/admin routes and health endpoint, logs in, and round-trips the
configurable HTML footer through the packaged API.

After upgrading an existing website deployment, record the active service executable and compare its SHA-256 with the accepted archive. Preserve the deployment's database, environment, and TLS ingress configuration. From outside the host, check the live HTML, public API, and Markdown discovery chain against the accepted package:

```sh
python3 scripts/checks/product/check_vj_website_ingress.py --package /absolute/path/to/package.tar.gz
```

The ingress check compares the homepage and mirror with the archive, verifies the public API in both languages, and fetches each Markdown URL listed by the canonical index directly.

Report build success separately from package inspection and Ubuntu runtime
acceptance. State the tested OS, architecture, compiler/runtime identity, and
any unavailable external service integration. Container correctness evidence
does not establish production deployment, TLS configuration, performance, or
live OSS access. Do not publish, push, restart, or install a live service unless
the user separately requests that operation.

## Independent package registry

Build `registry/web/` with its committed React and shadcn/ui lockfile:

```sh
npm --prefix registry/web ci
npm --prefix registry/web run build
```

Use a matching Linux AMD64 glibc 2.35 release compiler root containing
`bin/vj` and `bin/vj-run`, then create the separate service archive:

```sh
scripts/product/registry/package_single_linux.sh \
  <amd64-build-root> registry/web/dist <new-output.tar.gz>
scripts/product/registry/test_ubuntu24_package.sh <new-output.tar.gz>
```

The packager compiles `registry/api/server.vj` as a checked program in Ubuntu
24.04 and bundles it with `vj-run`, the catalog, Nginx and systemd templates,
license, and build identity. The extracted-archive test starts the API and
Nginx in a disposable Ubuntu container and verifies health, an empty catalog,
the React entry, and a built asset. See
[`scripts/product/registry/deployment/DEPLOYMENT.md`](../../scripts/product/registry/deployment/DEPLOYMENT.md)
for the isolated service account, SQLite database, the `vj-packages` prefix in
the existing private OSS bucket, and TLS ingress. Packaging does not publish a
package or deploy the service.


## Rust language candidates

The first Rust matrix follows the three targets shipped in the public VJ 1.0.0
release. Each target produces its own binary-only archive.

| Platform | Rust target | Baseline |
| --- | --- | --- |
| macOS ARM64 | `aarch64-apple-darwin` | Deployment target 13.3 |
| Linux ARM64 | `aarch64-unknown-linux-gnu` | Ubuntu 22.04, glibc 2.35 |
| Linux x86-64 | `x86_64-unknown-linux-gnu` | Ubuntu 22.04, glibc 2.35 |

Build using the repository-pinned Rust toolchain on the selected target. Set
`VJ_RUST_RELEASE_TARGET` to the target in the table and run
`scripts/build/release/package_rust.sh <output-directory>`. The packager
requires a matching host toolchain, builds both binaries, and runs the archive
verifier before making the archive visible in the output directory.

Run `scripts/checks/release/verify_rust_release.py <archive> <target> <version>`
on the matching baseline. The version includes its leading `v` and exact
prerelease suffix. For Linux, mount only the archive and verification script
into an Ubuntu 22.04 container. The verifier checks the binary architecture,
version and inventory, then runs source and builds a program with the bundled
standard library. It deletes the test sources before running the program with
both `vj` and `vj-run`. On macOS it blocks reads from a detected checkout
during the smoke check.

Dispatch [VJ Rust release candidates](../../.github/workflows/rust-release-candidate.yml)
to stage the target archives, source commit and tree, toolchain identifiers,
and verification logs. The aggregate candidate is available after every target
passes and the receipts agree. Linux x86-64 emulation is suitable for release
correctness smoke checks. Performance qualification uses native ARM64.
