# VJ Language

Final Stage 9 GA decision: public onboarding stays on that release bundle path, and the first
shipped public package-distribution lane may be an explicit npm-style transition path. A
VJ-owned public registry remains later ecosystem work, not a first-GA requirement.

Its shipped package-source contract is still narrow: `install`, `add`, and `update` only use
already staged `vj_packages/<name>/` content or `VJPM_REGISTRY=file://...` for focused
validation, while authenticated remote/private registry flows remain future work.

VJ is being developed for AI agents building backend services and automation tools.
Its direction is reliable program understanding, modification, verification, and
delivery, with code that remains readable and reviewable by people.

## Direction and status

The [accepted product direction and change-review policy](docs/design/vj-agent-first-direction-2026-10-02.md)
is the current product-priority reference. The immediate focus is values and
sharing, errors, task lifecycle, and resource release, validated through real
backend and automation tasks. These are priorities, not claims of completion.

VM, JIT, and high performance remain relevant alongside fast feedback, startup,
deployment, and runtime stability. Workflow and visual platforms may evolve as
packages or independent projects; they do not define the language core.

The repository contains historical implementations, replacement work, and scoped
experiments. Their existence does not establish complete language support,
release readiness, platform parity, or performance. Older Stage 9/11 and workflow
queues are historical and do not define current work.

## Start here

- [Product direction and feature review](docs/design/vj-agent-first-direction-2026-10-02.md)
- [Repository working rules](AGENTS.md)
- [Documentation index](docs/README.md)
- [Design records and scope notes](docs/design/README.md)
- [Current source-state reference](docs/design/vj-current-state-2026-10-02.md)
- [macOS ARM64 candidate installation](docs/guides/macos-candidate-install.md)
- [Documentation audit](docs/completed/vj-documentation-reconciliation-audit-2026-10-02.md)

## Repository development

The existing Makefile routes build and test commands through the guarded build
entry point:

```sh
make build
make test
```

These are source-checkout workflows, not an end-user installation or release
promise. Follow [repository rules](AGENTS.md) and inspect the
[build wrapper](scripts/maintenance/vj_build.sh) for the applicable environment.
The [setup guide](docs/guides/first-time-setup.md) explains the inspected build
boundaries; verify version-specific prerequisites before using it. No build or test result
is implied by listing these commands.

For shipped GA `release-*` artifacts, treat the [Supported GA Platform Matrix](docs/project/RELEASE.md#supported-ga-platform-matrix) in `docs/project/RELEASE.md` as the canonical public support list.
Current implementation/platform docs may mention additional runtime or experimental targets, but shipped GA support claims must stay aligned to the canonical matrix above.
Buildable non-matrix targets such as WebAssembly/WASI flows or ad-hoc `zig build -Dtarget=...` outputs count only as implementation/runtime coverage until they are promoted into the GA matrix.
This WebAssembly/WASI lane is buildable repository coverage, not a shipped GA `release-*` platform promise unless it is later promoted into the Supported GA Platform Matrix.

## Documentation transition

Older architecture, feature, package, and release records carry explicit lifecycle
notices. Dated Rust replacement decisions and C++ implementation records are
separated by owner in the [source-state reference](docs/design/vj-current-state-2026-10-02.md). This product direction does
not select or change the host implementation language or build system.

Use dated evidence only for its stated implementation and workload. Report
unknown or conflicting status explicitly. See the
[cleanup audit](docs/completed/vj-documentation-reconciliation-audit-2026-10-02.md) for the inspected scope and evidence limits.

## License

See [LICENSE](LICENSE).
