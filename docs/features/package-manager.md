# Package Management: Policy and Existing Implementations

Date: 2026-10-02. Status: Source-inspected distinction; remote distribution not certified.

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

Future package work must pass the [three-question review](../design/vj-agent-first-direction-2026-10-02.md).
It needs reproducible identities, compatibility requirements, version-aligned API
documentation, and explicit boundaries for dependency code execution. These are
requirements to design and validate, not implemented capabilities claimed by this page.
See [current source state](../design/vj-current-state-2026-10-02.md).
