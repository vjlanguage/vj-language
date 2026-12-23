# VJ package registry architecture

Status: product contract with local implementation slices. No live registry, remote `vjpm` install, or published package is established by this document.

## Decision and product boundary

Launch a dedicated package website and registry service at the proposed origin `https://packages.vjlang.com`. Its frontend uses React and shadcn/ui; it has its own VJ API process, SQLite database, operator credential, and deployment. It reuses the existing private Alibaba Cloud OSS bucket under a dedicated `vj-packages` prefix. The main VJ website adds a link to it and does not own package records or publication. The registry serves both a human catalog and a versioned machine API from one origin. Only the project operator can publish in the MVP.

The public contract is package identity, versioned metadata, dependency source and lock semantics, and downloadable compiled artifacts. HTML layout and OSS object keys are private implementation details. The registry owns name/version publication state; OSS owns artifact bytes; `vjpm` owns dependency resolution, installation and `vj.lock`; the selected C++ product owns admission and import of an installed compiled package. A later publisher-registration system stays inside the registry boundary and does not require moving package data out of the editorial website.

Reuse established HTTP, database, OSS signing and deployment code where its contract fits, especially [Backend Boot](../../vj_packages/backendBoot/vj.json) and the [website OSS implementation](../../website/api/src/oss.vj). The registry is a separate application and deployment, not a website API module or a CMS release type. The current website's [release records](../../website/api/src/releases.vj) cover toolchains and the editor extension, not package versions.

## Current state

- The selected product is the Zig-built C++ component runtime; the Rust package resolver is a separate scope: [current architecture](vj-current-architecture-2026-11-09.md).
- The [current `vjpm` CLI](../../src/package/vjpm.cpp) accepts only `VJPM_REGISTRY=file://...`. Local v1 workspaces and a graph lock are implemented; registry dependencies inside those workspaces are not. `search`, `info`, online `publish`, and registry authentication are not shipped: [package policy](../features/package-manager.md).
- The [file-registry publisher](../../src/package/package.cpp) removes an existing package directory and copies its source tree. A public publisher must not call that path. Current file installs copy a directory, and the lockfile records local source identity; this does not establish an HTTPS archive install.
- The selected C++ package resolver admits declared package imports from installed local roots. A focused checked-package fixture now imports two exports from a source-free package; the complete `backendBoot` candidate has not passed the same clean-consumer gate.
- The [public distribution rule](../../AGENTS.md) permits approved compiled libraries and binary package payloads, while excluding implementation source, headers, examples and repository documentation, including inside archives. Every public package archive must be admitted after extraction outside the checkout with no source tree available.
- The independent [registry API](../../registry/api/README.md) implements operator-only publication, immutable version records, catalog reads, and private OSS artifact redirects. Its [React catalog](../../registry/web/) is built separately. Local fake-OSS tests do not establish a live deployment or published package.

## Deployment shapes considered

| Shape | Benefit | Cost |
| --- | --- | --- |
| Extend the existing website API and database | Reuses one running service. | Package publication and future publisher identity remain coupled to CMS migration, administration and deployment. |
| Independent registry site and service | Owns package state, API and release cycle from its first version; the main site remains a navigation entry. | Requires one small additional service, database, OSS prefix and deployment target. |

The independent service is the selected shape. Its public API and catalog share `packages.vjlang.com` so the browser and `vjpm` see the same canonical package origin. The API listens on loopback behind HTTPS Nginx. The existing OSS bucket stays private; registry objects use `vj-packages/`, separate from website objects under `vj-website/`. Stable registry artifact URLs can issue short-lived signed redirects. Package credentials and database files stay with the registry service account. This follows the existing [website deployment pattern](../../website/DEPLOYMENT.md) without sharing its runtime state.

## Initial package inventory

| Checkout directory | MVP publication decision |
| --- | --- |
| [`vj_packages/backendBoot`](../../vj_packages/backendBoot/vj.json) | First formal candidate: it has a versioned manifest and explicit exports. Publish only after its compiled archive imports and runs outside the source tree on declared targets. |
| `vj_packages/math`, `mymodule`, `utils` | Single-file examples without package manifests. They enter the catalog only after gaining an owned API, manifest, exports, compatibility statement and real consumer verification. |
| [`vj_packages/test-pkg`](../../vj_packages/test-pkg/vj.json) | Test placeholder without its declared entry file. Keep it outside the public registry, per the user's publication scope. |

The MVP publishes every **qualified formal package**, beginning with `backendBoot`; it does not equate every directory name with a package. `vjblog` and `websiteApi` are applications outside `vj_packages/` and are not automatically added to the library catalog. `vjAgent` becomes a registry package after its own compiled-package and ACP acceptance gates pass: [agent architecture](vj-agent-interoperability-architecture.md).

## Package identity, versions and artifacts

A package's public coordinate is `name@version`; an install selects one published target artifact for the consumer's declared platform and VJ compatibility. Names have one canonical spelling. Versions follow SemVer, with prereleases selected only by an explicit prerelease request. A published `name@version` freezes its dependency graph, required VJ range, target set and archive bytes. Corrections and added targets use a new version; deprecation changes only advisory metadata. This adopts the stable version principle documented by [SemVer](https://semver.org/spec/v2.0.0.html) and [npm's publication policy](https://docs.npmjs.com/policies/unpublish/) without copying npm's wire protocol. The optional `latest` tag points to the preferred stable version; `beta` can point to a prerelease. Tags can move, while versions and lockfile selections cannot. This follows [npm's dist-tag model](https://docs.npmjs.com/adding-dist-tags-to-packages/).

Each version record contains name, version, summary, license, canonical documentation URL, exported API reference, declared dependency graph, required VJ release/ABI, and available target artifacts. Artifact URLs belong to the registry origin. A target without an admitted source-free compiled package is not advertised as installable. The package site derives its list and detail views from these records rather than maintaining a second catalog in CMS text.

## Dependency source and lock contract

Use one versioned manifest schema with explicit source kinds. The proposed next schema is illustrative until the selected C++ product and auxiliary CLI accept it:

```json
{
  "manifestVersion": 2,
  "dependencies": {
    "backendBoot": { "source": "registry", "version": "^0.1.0" },
    "localTool": { "source": "path", "path": "./packages/localTool" }
  }
}
```

`registry` resolves a version range against the configured default HTTPS VJ registry. `path` resolves relative to the declaring manifest and is an explicit workspace-development dependency. There is exactly one source selector for each dependency; a missing registry version never falls back to a same-named local directory. A published package may depend only on published registry coordinates. This follows the useful distinction between registry and local development dependencies in [Cargo's dependency guide](https://doc.rust-lang.org/cargo/reference/specifying-dependencies.html), while keeping the VJ syntax small.

The current C++ `vjpm` does not ship arbitrary manifest path dependencies. The Rust resolver's path support is a separate implementation and cannot establish this product behavior. Both source kinds need selected-product validation before the new schema is published. New independent projects use the registry source by default; workspace projects can still opt into local paths while jointly editing packages. `vjpm add backendBoot@^0.1.0` writes the canonical registry form.

## Local workspace and dependency graph

An application project may contain several packages that depend on one another. Its root `vj.json` declares explicit workspace members; each member has its own name, version, exports and direct dependencies. A folder's position does not declare a dependency. The root owns one `vj.lock` for the entire workspace, including registry and local member edges. This follows [npm workspaces](https://docs.npmjs.com/cli/using-npm/workspaces/) as a user workflow, without adopting Node's `node_modules` lookup rules.

```text
shop/vj.json                 # workspace members: apps/api, packages/domain, packages/store
shop/vj.lock                 # one resolved graph
shop/apps/api/vj.json        # domain -> local path, backendBoot -> registry
shop/packages/domain/vj.json # store -> local path
shop/packages/store/vj.json  # no local package dependencies
```

`vjpm init --workspace` creates a root workspace manifest, and `vjpm init` in a member creates that member's manifest; both are proposed extensions of the current CLI. `vjpm add --workspace apps/api domain@path:../../packages/domain` writes an explicit relative path edge to the member manifest; `vjpm add --workspace apps/api backendBoot@^0.1.0` writes a registry edge. The exact CLI spelling must be settled with a compiling command fixture before publication. A clean checkout runs one `vjpm install` at the root, then `vjpm build --workspace apps/api` selects the requested application and builds its reachable dependency graph. The package manager need not build unrelated workspace members.

Resolution starts from the requested workspace member and follows declared runtime edges recursively. It checks the target member's manifest identity and exports, resolves each registry range, records each edge and selected source in the root lock, then installs and builds packages in dependency order. Shared dependencies are resolved once for the graph; a cycle reports its path and stops. The first public resolver admits one selected version per package name in a workspace graph. Incompatible ranges report the requesting chains instead of silently choosing one version or changing import meaning. Parallel versions require a later explicit import-identity contract; nested directories or hoisting cannot decide semantics. Local path dependencies resolve relative to the declaring member, not the current shell directory. A registry dependency never changes to a matching local member implicitly.

Normal reinstall reuses valid locked selections; `vjpm update <name>` intentionally re-resolves the affected package and its dependent constraints; `vjpm install --frozen` requires the complete graph to match the manifests and never rewrites the lock. Development dependencies belong to the workspace member that declares them and are excluded from its published runtime dependency graph. Before publishing a workspace member, every local runtime dependency must be replaced by a published registry coordinate and the external clean install must pass. The lock records parent-to-child edges with full identity, source and selected version, rather than a flat set keyed only by name. [npm's clean-install contract](https://docs.npmjs.com/cli/commands/npm-ci/) provides the model for an immutable CI install.

The current [`vjpm` implementation](../../src/package/package.cpp) resolves and validates staged-local and `file://` dependency graphs before copying packages. It also installs schema-marked v1 workspaces whose dependencies point only to declared local members by path. Those workspaces use one root lock and leave member directories in place. The compiler can run an application through a local member chain. The proposed `vjpm init --workspace`, `vjpm add --workspace`, mixed registry/local workspace graph and workspace build commands are not yet available. Registry sources and a general published-package import still need selected-product implementation and validation.

The manifest describes allowed versions; `vj.lock` records the exact selected name, version, source kind and registry origin, stable registry artifact URL, target, VJ compatibility and dependency edges. It never records an expiring OSS redirect. `vjpm install --frozen` uses that exact graph and fails if the manifest and lock disagree or the artifact cannot be admitted. A lockfile integrity field is meaningful only if installation verifies it before using downloaded bytes. These rules follow the manifest/lock distinction in [npm's install documentation](https://docs.npmjs.com/cli/install/). The online installer must define deterministic stable/prerelease selection, atomic installation and cache reuse rather than treating a successful HTTP request as an installed package.

Additional sources, such as Git or a direct HTTPS archive, require distinct source kinds and exact locked revisions or artifact identities when a real use case justifies them. They do not become implicit alternatives to the registry. The registry endpoint is package-manager configuration, not a URL repeated in every dependency declaration.

## Registry API and publication

The API version is independent of package SemVer. The first public surface is:

| Endpoint | Purpose |
| --- | --- |
| `GET /api/v1/packages?query=...` | Bounded, paginated search and catalog listing. |
| `GET /api/v1/packages/{name}` | Package summary, published versions and preferred stable version. |
| `GET /api/v1/packages/{name}/versions/{version}` | Exact immutable install metadata, compatibility and target descriptors. |
| `GET /api/v1/packages/{name}/versions/{version}/artifacts/{target}` | Stable package-origin URL that serves or redirects to the approved OSS artifact. |

The proposed CLI lifecycle takes the useful shape of [npm pack](https://docs.npmjs.com/cli/v12/commands/npm-pack/), [publish](https://docs.npmjs.com/creating-and-publishing-unscoped-public-packages/), [install](https://docs.npmjs.com/cli/install/), and [deprecate](https://docs.npmjs.com/cli/deprecate/) while keeping VJ's own artifact and manifest format:

| Proposed command | Contract |
| --- | --- |
| `vjpm pack --dry-run` | Build privately and list the exact public archive inventory, target and declared exports without uploading. |
| `vjpm pack` | Produce the admitted source-free archive for each declared target. |
| `vjpm publish` | Authenticate the publisher, validate and upload a new immutable `name@version`; only the operator can do this in the MVP. |
| `vjpm add backendBoot@^0.1.0` | Write a registry dependency to the manifest and resolve an exact version into `vj.lock`. |
| `vjpm install --frozen` | Install exactly the locked graph without changing the manifest or lockfile. |
| `vjpm info backendBoot` / `vjpm search boot` | Read version, compatibility, owner and documentation metadata from the registry API. |
| `vjpm deprecate backendBoot@0.1.0` | Let the owner add an advisory to an existing version without replacing its artifact. |

These are product contracts, not a claim that the current CLI implements them. The first implementation needs pack, publish, add and frozen install for the end-to-end MVP; search, info and deprecate can follow before third-party publication opens. The MVP operator uses `vjpm publish` as the single release action, and the administrator page displays published records and artifact inventories. Publication verifies the approved archive contents, extracts and imports it outside the checkout, uploads it under an unpublished OSS key, confirms the stored object, then makes the version visible in the registry database. An incomplete upload never produces a public version. Duplicate `name@version` publication and overwriting any published target are rejected. The database owns visibility; OSS holds bytes; failed staging products retain provenance until retirement.

The site offers search, package/version pages, target support, install commands, API and documentation links, license and deprecation notices. Public reads and `vjpm` consume the same API. The site publishes a short machine-readable discovery entry and Markdown documentation links so coding agents can locate the exact install contract without scraping HTML. The main website adds a Packages link to this independent origin.

The registry service's own production build includes its pinned, admitted dependencies. Starting or restoring the registry never fetches `backendBoot` from the live registry it serves. A release can use the verified local build input to produce that deployment artifact, while clean external consumers prove the public online install path separately.

## Delivery sequence

1. **Graph contract and inventory.** Finalize workspace-member identity, manifest source kinds, graph conflict and cycle diagnostics, lock schema, package target rules, public archive allowlist and qualified package inventory. Record the current release lines and supported targets. Keep the placeholder package unpublished.
2. **Local graph implementation.** Extend the selected C++ `vjpm` and compiler import owner to create a multi-member workspace, resolve explicit local paths and transitive registry edges, write one graph lock, and build only the requested member's reachable packages. Prove a diamond graph, a chain, a cycle, conflicting version ranges, frozen reinstall and an undeclared import in a clean project. Keep unrelated workspace members out of the selected build.
3. **Compiled package admission.** Make a privately built, source-free `backendBoot` archive importable by a clean selected-product consumer outside the checkout. Qualify source and checked-program use on each claimed target. This is the prerequisite for an installable catalog entry.
4. **Online `vjpm`.** Add HTTPS metadata and artifact fetch, version/target selection, atomic install, cache and frozen-lock behavior to the owning C++ package-manager path. Keep compiler imports bound to the resolved graph identity.
5. **Independent registry.** Build and deploy the registry frontend, VJ API and database on Alibaba Cloud; configure the dedicated prefix in the existing private OSS bucket. Publish `backendBoot` through the operator-only flow. Verify public metadata, artifact retrieval, duplicate-version rejection, and no source files in the extracted archive.
6. **RC distribution and documentation.** Add the qualified `bin/vjpm` executable to each selected RC release bundle and its source-free release allowlist. The owning build and stage surfaces are [`build/tools.zig`](../../build/tools.zig), [`build/runtime.zig`](../../build/runtime.zig), [`stage_manifest.sh`](../../scripts/build/release/stage_manifest.sh), [`stage_artifacts.sh`](../../scripts/build/release/stage_artifacts.sh) and the [release content contract](../../scripts/build/release/cpp_release_content.py). Update extracted-archive checks and version identity so `vjpm --version` matches `vj`. Replace the [current release rule](../project/RELEASE.md) that explicitly excludes `vjpm` only when those acceptance checks pass. Publish matching CLI, manifest, lock and workspace reference pages, a multi-package tutorial, migration instructions, agent-readable examples and troubleshooting through the documentation site; update release notes and the main-site Packages link. The archive contains binaries and required runtime assets, while learning material remains on the documentation site.
7. **Adoption.** Point new-project templates and documentation to registry dependencies after the end-to-end path passes. Migrate a representative project from a local `backendBoot` path to a pinned registry version and run it without checkout-local package files. Preserve intentional workspace dependencies, such as a jointly edited local application, and prove a clean install from the published RC archive.
8. **Agent acceptance.** In a clean external project, have a coding agent discover the registry, create a workspace with a three-package chain, choose a compatible online dependency, add it, build the selected application with the published RC tools, and diagnose a version conflict or missing target from typed CLI errors. Record versions, target, archive and observed behavior.

Each step qualifies only the exercised runtime, platform and workload. Update `vjpm` help, package policy and release status together when the online path actually ships. Package publishing is a separate release decision from deploying a catalog page.

## Later publisher expansion

When publishing opens to others, add registration, verified publisher identity, namespace ownership, scoped upload authority and publication audit inside the registry service. The current operator account becomes one publisher. Reserve the first-party namespace and existing first-party names for the VJ operator; third-party owners cannot claim them. A package page identifies its publisher and whether it is first-party. Existing package coordinates, install metadata, artifact URLs and lockfiles retain their meaning. The editorial website never becomes the publisher-account authority.

The selected review policy is **publisher and new-package approval, then contract validation for every version**. A new publisher registers and receives operator approval before any public release. Every new package name and its initial version enter a staging queue for an operator decision about ownership, documentation, license, declared targets and admitted artifact. Later versions from that approved owner publish without routine human approval, but still pass the same manifest, name/version, target, archive-content and clean-import checks. A changed owner or disputed name returns to operator review. This keeps the small early catalog curated without making every maintenance release wait for a manual queue. Approval identifies a publisher and package contract; it is not a guarantee of code quality or safety.

Owners can deprecate a version while keeping existing locks installable. The registry operator can suspend a version or publisher when a reported problem is confirmed; that removal is a visible registry state with a reason, not a silent artifact replacement. A report channel and investigation record belong to the registry service before third-party publishing opens. This adapts [npm's optional staged-publishing approval](https://docs.npmjs.com/staged-publishing/) and [malware report handling](https://docs.npmjs.com/reporting-malware-in-an-npm-package/) to VJ's initial scale.

## Current limitations

The registry origin is proposed, not a verified DNS or live deployment. Current `vjpm` supports local file-backed sources and path-only v1 workspaces; the selected product has no qualified general source-free compiled package import. Only `backendBoot` is a current formal candidate under `vj_packages/`, and it is not yet qualified as a public package archive. The example registry manifest and API paths are design contracts, not accepted syntax or running endpoints.
