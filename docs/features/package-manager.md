# Package Management: Policy and Existing Implementations

Date: 2026-10-02. Status: Historical Stage 9 policy.

The current C++ `vjpm` also accepts an explicit HTTPS registry for exact-version, source-free checked packages. It requires `VJPM_ARTIFACT_ORIGIN` for signed artifact redirects and records the selected target URLs and transitive edges in `vj.lock`. See [Exact HTTPS registry installation](vjpm-https-registry.md) for the current Beta contract and examples. No default public registry or published package is established by this local implementation.

## Stage 9 policy record

The [selected package identity policy](../design/vj-package-resolution-decision-2026-09-27.md)
defines manifest-v1 identities, declared local dependencies, exports, private
relative imports, and reserved std names. The [workspace manifest](../../vj.json)
is an input to that scope. This policy does not establish remote registry, lockfile,
or public installation acceptance.

The source also contains [vjpm](../../src/package/vjpm.cpp) and a
[C++ filesystem resolver](../../src/module/package_resolver.cpp) with existing
npm-style lookup. They are different implementation scopes; do not describe their
fallback manifests or command inventory as the selected future package contract.
Inspect the exact tool's source and help before invoking it. No current public
registry endpoint or package installation quick start is certified here.

The next source-free RC bundle includes `bin/vjpm` alongside `bin/vj` for local
package and workspace installation. Existing rc.3 archives predate this bundle
change. Bundling the tool does not establish online registry installation or
third-party publishing.

Future package work needs reproducible identities, compatibility requirements, version-aligned API
documentation, and explicit boundaries for dependency code execution. These are
requirements to design and validate, not implemented capabilities claimed by this page.
See [current architecture](../design/vj-current-architecture-2026-11-09.md).

Final Stage 9 GA decision: public onboarding stays on the release bundle path, and the first
shipped public package-distribution lane may be an explicit npm-style transition path. A VJ-owned
public registry remains later ecosystem work, not a first-GA requirement.

- `vjpm add` and `vjpm update` reuse that same shipped source contract; they do not introduce an
  authenticated remote/private package-source path beyond those staged local or `file://...`
  inputs

### `vjpm init`
### `vjpm install`
### `vjpm add <package>`
### `vjpm remove <package>`
### `vjpm update [package]`
### `vjpm list`
### `vjpm run <script>`
### `vjpm outdated`
### `vjpm audit`
### `vjpm cache clean`

At Stage 9, the implemented CLI inventory is limited to the commands wired in `src/package/vjpm.cpp`:
The shipped `vjpm --help` output now mirrors the same manual-source contract so the CLI surface and package docs stay on one truth source.
At Stage 9, this is not a turnkey public-registry flow.
Package-name examples below are illustrative only; they are not promises of a live public
Until a broader registry story ships, that means the package-manager lane remains Beta/manual only
and does not by itself close the GA distribution gate.

```text
VJPM_REGISTRY=file:///absolute/path/to/vj-registry vjpm install
vjpm add demo-pkg@1.2.3
vjpm add -D demo-dev-tool@0.4.0
```

## Not In The Current CLI Inventory

The shipped `vjpm --help` output mirrors this exact not-shipped list so the auxiliary-tool CLI and package docs stay on the same truth surface.
- `publish`
- `search`
- `info`
- `login`
- `config`
- global package installation via `-g` / `--global`
- custom registry configuration from the CLI
- private-package flows that depend on unsupported CLI registry/config commands

`src/package/vjpm.cpp` and `vjpm --help` are the Stage 9 command-tier owner for this auxiliary tool surface.
No current `vjpm` command is GA; every shipped command is explicitly `Beta` or `experimental` until the package-manager truth/e2e items in the Stage 9 gate are closed.

## Stage 9 Support Tiers

| Command | Tier | Evidence and boundary |
| --- | --- | --- |
| `init` | `Beta` | Dedicated CLI end-to-end tests cover `vjpm init -y` and `vjpm init --yes` manifest creation/defaults in `tests/package/test_vjpm.cpp`; still not promoted to GA because clean-machine package lifecycle proof is incomplete. |
| `install` / `i` | `Beta` | Dedicated CLI tests cover no-dependency install, `--production` omitting `devDependencies`, and lockfile creation, with explicit Stage 9 lockfile semantics: graph-level reinstall fidelity and explicit `--frozen` behavior are documented below. |
| `add` | `Beta` | Dedicated CLI end-to-end tests now cover `vjpm add`, `vjpm add -D`, and `vjpm add --dev` rewriting `vj.json` and installing the requested package through the real `vjpm` binary; the broader GA lifecycle/install story is still open. |
| `remove` / `rm` | `Beta` | Dedicated CLI end-to-end tests cover shipped dependency removal and manifest rewrite through both `vjpm remove` and `vjpm rm`; the broader GA lifecycle/install story is still open. |
| `list` / `ls` | `Beta` | Dedicated CLI end-to-end tests cover both `vjpm list` and `vjpm ls` reading installed package manifests from `vj_packages/`; broader package-manager GA scope remains open. |
| `update` | `experimental` | Dedicated CLI end-to-end tests now cover reinstalling a claimed package through `vjpm update <package>`, and the lockfile/reproducibility behavior is explicit for reinstall baselines and drift checks. |
| `run` | `experimental` | Dedicated CLI end-to-end tests cover `vjpm run <script>` dispatch from the project root; it remains experimental because broader lifecycle/script-contract promotion is still open. |
| `outdated` | `experimental` | Dedicated CLI end-to-end tests cover the current no-dependency reporting lane; broader registry-metadata freshness claims remain out of scope. |
| `audit` | `experimental` | Dedicated CLI end-to-end tests cover the current clean local audit-report lane; the broader vulnerability/registry security story remains provisional. |
| `cache clean` | `experimental` | Dedicated CLI end-to-end tests cover cache-directory cleanup behavior; the command remains an experimental maintenance helper outside the GA package lifecycle. |

Stage 9 support tier: `Beta`
Stage 9 support tier: `experimental`

## Local package sources

Legacy unversioned `vj.json` manifests install packages staged under `vj_packages/<name>` or from the focused `VJPM_REGISTRY=file://...` source. Their `vj.lock` entries record installed project-relative paths such as `vj_packages/<name>`. Legacy `vjpm add` and `update` use this source contract.

A schema-marked v1 workspace root supports `vjpm install` and `vjpm install --frozen` for declared local workspace members. Each member declares a local dependency with `{ "path": "relative/path" }`. The path is resolved relative to the declaring member. Its target must appear in the root workspace member list, and the dependency key must match the target package name. The root owns one `vj.lock` containing all members and their dependency edges. Installation validates the graph and does not copy workspace members into `vj_packages`.

Workspace install is a local path workflow. `vjpm add`, `update`, `remove`, `list`, and package scripts do not operate on workspace members. Standalone manifest path dependencies, registry dependencies inside workspaces, and remote registry installs are not supported.

### Local dependency graph

For legacy staged `vj_packages/<name>` and `file://` sources, `vjpm install` resolves the complete dependency graph before copying selected packages. Runtime dependencies of development packages are included in a normal install. One package name selects one version across the graph. Compatible candidates can be reconsidered when a later dependency adds a tighter version constraint. A cycle, missing package, or incompatible range fails the install and reports the requesting package chain.

For legacy installs, `vjpm install --frozen` checks selected versions and each package's recorded dependency names before copying packages. It also rejects lock entries that are no longer reachable from `vj.json`. `--production` can leave locked development packages unused because the v1 lockfile has no separate root lists. These checks preserve installed packages when graph validation fails; a later file-copy failure or lifecycle script can still have effects. For workspace installs, frozen mode checks the root lock against declared member versions, paths, and dependency edges without copying members.

### Refreshing older vjpm lock files

Older development `vjpm` builds wrote lockfile version `1` without prerelease or build suffixes. If a package uses such a suffix, the current installer can report that its locked version is unavailable. Back up or remove `vj.lock`, run ordinary `vjpm install` while the declared package sources are available, review the regenerated full versions and dependency graph, then run `vjpm install --frozen`. Keep the backup until frozen install succeeds. Frozen install never repairs or rewrites the old lock.


### Additional Stage 9 package-manager contract notes
## Stage 9 `publish` Classification
Use this section as the Stage 9 owner for the current package-manager child `classify `publish``.
`publish` is classified as a `Beta-only placeholder` at Stage 9. It is named only so the package
docs, `vjpm --help`, and release-governance surfaces can truthfully say that the only shipped
`vjpm publish` dispatch is the focused `VJPM_REGISTRY=file://...` validation lane.
Until a shipped public package-distribution lane and its behavior proof land, do not present
`publish` as a shipped `experimental` command, a GA feature, or the default onboarding path. An
npm-style distribution lane is acceptable transition scope; a VJ-owned public registry remains
later ecosystem work.


### Additional Stage 9 package-manager contract notes
## Stage 9 `search` / `info` Classification
Use this section as the Stage 9 owner for the current package-manager child `classify `search` / `info``.
`search` and `info` are classified as `Beta-only placeholders` at Stage 9. They are named only so
the package docs, `vjpm --help`, and release-governance surfaces can truthfully say that no public
`vjpm search` or `vjpm info` dispatch is shipped yet.
Until a shipped public registry exists and the real `src/package/vjpm.cpp` CLI dispatch lands with
focused behavior proof, do not present `search` or `info` as shipped `experimental` commands, GA
features, or supported package-discovery onboarding paths.


### Additional Stage 9 package-manager contract notes
## Stage 9 `outdated` / `audit` / `cache clean` Classification
Use this section as the Stage 9 owner for the current package-manager child `classify `outdated` / `audit` / `cache``.
`outdated`, `audit`, and `cache clean` are classified as shipped `experimental` commands at Stage 9.
They already have real `src/package/vjpm.cpp` dispatch plus dedicated CLI behavior proof in
`tests/package/test_vjpm.cpp`, so they are not `Beta-only placeholders`.
Until broader registry freshness, vulnerability-data, and cache-policy guarantees gain the same
focused release proof as the core package lifecycle, do not present `outdated`, `audit`, or
`cache clean` as `GA` package-manager features.


### Additional Stage 9 package-manager contract notes
## Remaining VJPM Commands Required Before First GA
`record the exact remaining `vjpm` command implementations, if any, that are still required before first GA`.
The current Stage 9 remaining GA-required `vjpm` command set is empty.
- the shipped first-GA public onboarding path remains the unpacked release bundle `bin/vj` path
- package-manager-based public distribution stays off the default onboarding lane until one shipped public package-distribution lane is explicitly owned and verified


### Additional Stage 9 package-manager contract notes
Low-level registry-facing declarations in `include/vj/package.hpp` do not promote these surfaces into
Stage 9 note: `include/vj/package.hpp` still contains lower-level registry/publish/search declarations
Verify that the package already exists under `vj_packages/<name>/` or a configured `VJPM_REGISTRY=file://...` source
At Stage 9, checksum/integrity verification is not part of the shipped package-manager contract yet.
the install from a known-good local source instead of expecting a shipped integrity checker.
