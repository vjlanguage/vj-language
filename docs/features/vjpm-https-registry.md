# Exact HTTPS registry installation

`vjpm install` can resolve exact versions of compiled, source-free packages from an explicitly configured HTTPS VJ registry. The registry endpoint, trusted artifact origin, VJ release, and target must agree. This is a Beta install path; no default public registry endpoint or third-party publisher login is configured.

## Project manifest

An independent project declares each direct package by name and exact SemVer version in `vj.json`:

```json
{
  "manifestVersion": 1,
  "name": "exampleApp",
  "version": "1.0.0",
  "entry": "src/main.vj",
  "exports": { ".": "src/main.vj" },
  "dependencies": { "backendBoot": "0.1.0" }
}
```

The published archive's `vj.json` declares its own exact runtime dependencies. `vjpm` resolves the reachable graph, installs each target archive under `vj_packages/<name>/`, and records every selected version, direct dependency edge, and stable registry artifact URL in the root `vj.lock`. The lock selects one platform target. One name has one selected version throughout the graph. A missing target, version conflict, or cycle fails the install.

## Install and replay

Set the registry origin and the HTTPS origin that serves its signed artifact redirects. The second value is the exact scheme, host, and optional port of the operator's private OSS endpoint; it contains no path.

```sh
export VJPM_REGISTRY=https://registry.example.test
export VJPM_ARTIFACT_ORIGIN=https://bucket.example.test
vjpm install
vjpm install --frozen
```

Replace the example origins with those published by your registry operator. `--frozen` requires an existing `vj.lock`, validates the manifest and locked dependency edges, then fetches every locked registry package again, even when it is already installed. It does not rewrite the lock. Commit `vj.json` and `vj.lock` with the application. A clean checkout needs only these files, the matching VJ distribution, and access to the configured registry and artifact endpoint.

The package archive contains `vj.json`, checked `.vjsi` and `.vjp` payloads, and license files. The installer rejects source files and other members. The compiler resolves package imports from the installed manifest and checked payload; the VJ public release itself remains source-free.

## Current boundaries

The HTTPS source accepts exact SemVer versions. The local TLS qualification currently covers macOS ARM64; other release targets need their own extracted-distribution acceptance. Registry version ranges and tags, registry dependencies inside local workspaces, private publisher authentication, and a default public registry origin remain separate work. `VJPM_REGISTRY=file://...` retains its existing local-development behavior. The [independent registry](../../registry/README.md) has an operator-only publication API and a React catalog, but a public deployment and qualified package publication require their own acceptance.
