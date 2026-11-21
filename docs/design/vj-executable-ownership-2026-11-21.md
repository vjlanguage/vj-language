# VJ executable ownership and deployment runner

This inventory describes Zig tool ownership and the deployment runner.
The unified CLI owns the general-purpose release. VJ Blog is the first consumer
of the separate checked-program runner.

## Current ownership

| Zig step or source entry | Executable | Actual responsibility and distribution |
| --- | --- | --- |
| Default install and `vj` | `vj` | One product rooted at `src/main.cpp`. It checks and compiles source, emits checked programs and semantic artifacts, and runs source and checked programs. Formal release staging publishes `vj`. |
| `run` | Uses `vj` | Runs the selected product from the build graph. This step does not produce a separate executable. |
| `install-vj-release` | Installs the selected product | Invokes installation under the target's artifact prefix. The formal archive has a separate content manifest. |
| `vj-run` | `vj-run` on Linux and macOS, AMD64 and ARM64 | Executes ordinary checked programs using the shared runtime and decoder. The target installs a runner paired with its compiler build. |
| `vjfmt` | `vjfmt` | Formats source and checks formatting. Developer and editor tooling consume it. |
| `vjpm` | `vjpm` | Manages packages for developer workflows. |
| `vjls` | `vjls` | Native language server for editor tooling. |
| `vjdoc` | `vjdoc` | Generates documentation from VJ source. |
| `aux-tools` | The four auxiliary tools | Opt-in aggregate for developer and maintainer installations. |
| `test` and focused test steps | Graph-owned test executables | Fixtures and diagnostics managed by their test steps. |

`vj check` owns the maintained source-checking workflow. The old `vjc`
frontend depended on retired compiler facilities, and the old `vjbuild`
frontend lacked its former project-build implementation. Their historical
source remains available for reference. The canonical release manifest
publishes the main CLI.

VJ Blog assembles a separate target bundle with one `vj-run`, checked API,
migration and worker files, the prebuilt client, and deployment configuration.
The paired `vj` compiler operates during assembly. Linux release executables
are stripped at link time before any checked programs are emitted.

## Deployment runner

`vj build` produces the checked programs. The separate `vj-run` entry point
reuses artifact decoding, runtime admission, execution, and host services. Its
link inputs omit the source compiler. It executes ordinary checked programs
through the typed-slot runtime and retains argument handling, environment
options, signal behavior, exit status, and SQLite profiles.

The unified CLI validates the stored producer against its own identity.
`vj-run` instead supplies the paired compiler identity embedded at build
time. The build stamp reads the Linux ELF load image or macOS Mach-O UUID from
the selected compiler binary. The ordinary decoder verifies both producer
compatibility and artifact integrity, and the runtime admits the checked
program before executing it.

## Single-file applications

Build the `vj` and `vj-run` pair on Linux or macOS, then invoke the installed compiler:

```sh
vj build app.vj --emit executable -o app
./app
```

The resulting ELF or Mach-O contains the checked program and the paired
deployment runtime. It loads the program directly from the executable. Application
arguments follow the executable name. External assets, configuration, shared
system libraries, and writable application data follow their ordinary
deployment contracts.

The macOS compiler embeds the program before the signature in the Mach-O
link-edit data, ad hoc signs the complete image, and strictly verifies it
before publishing the executable. Verify installed output with
`codesign --verify --strict ./app`.

On builds that can emit AOT programs, `--emit executable --aot` packages
the active native runtime from the full `vj` image. The output loads its
embedded AOT program at startup. The ordinary executable mode uses the
smaller `vj-run` image.

The runner contract check accepts `--standalone` or `--standalone-aot` to
exercise direct execution, environment configuration, exit status, and
rejection of a corrupted embedded program. The AMD64 Linux AOT smoke also covers VJ Blog's
migration, publishing worker, API health endpoint, and frontend ingress in
Ubuntu 24.04 using the emitted executables.

## Build and check

The `vj` and `vj-run` builds strip debug symbols by default in
`ReleaseFast`, `ReleaseSafe`, and `ReleaseSmall`. `Debug` retains them.
Use `-Dstrip=false` to retain symbols in an optimized build, or
`-Dstrip=true` to strip them explicitly. The Makefile exposes the same
setting as `VJ_STRIP`, for example `make release-safe VJ_STRIP=false`.
Compile any checked programs again with the compiler from the selected build
before deploying them with its runner.

Use `make vj-run` for the host architecture. Set `VJ_RUN_OS` and
`VJ_RUN_ARCH` to select a different target, such as
`make vj-run VJ_RUN_OS=linux VJ_RUN_ARCH=x86_64`. Build auxiliary tooling
separately with `make aux-tools`. The runner contract check exercises paired and
incompatible producer identities, artifact corruption, environment options,
and source-free execution. The VJ Blog deployment gate exercises the
checked API, migration, scheduled worker, static client, authentication,
local media, OSS, and concurrent STS refresh for each Ubuntu architecture.
