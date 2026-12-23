# Version Notes: v1.0.0-rc.4

- Release tag: `v1.0.0-rc.4`
- Release identity stem: `vj-v1.0.0-rc.4-<target>`
- Release maturity: release candidate for `1.0.0` GA.
- Supported artifact targets are limited to the archives that pass the matching native or container acceptance matrix.

## Bundle and package workflow

Each qualified archive contains `bin/vj`, `bin/vjpm`, and the private
`bin/vj-run` runtime, plus the compiled standard library and target-matched
native dependencies. It can compile and run VJ projects outside the source
checkout. `vjpm` supports local workspaces, locked installation, and
exact-version HTTPS registry packages. The registry is a separately deployed
service; the language archive does not contain the registry server.

Checked-unit relocation now preserves cross-package types needed by
source-free packages. The `backendBoot` package is distributed separately from
the language archive and only for targets with their own package acceptance.

## Upgrade and compatibility

`vjpm` is new to the language archive compared with the published rc.3 bundles.
Projects can keep existing local dependencies while migrating package
declarations to the registry. A frozen install requires a matching lockfile.
The compiler and package format remain on a release-candidate line and may
change before GA.

## Platform and signing

The intended candidate matrix covers `macos-aarch64`, `linux-x86_64`,
`linux-aarch64`, `linux-musl-x86_64`, and `linux-musl-aarch64`. Deliver only the
targets that pass extracted, source-independent acceptance. Local macOS builds
use ad hoc signing; public distribution requires the authorized signing path.
