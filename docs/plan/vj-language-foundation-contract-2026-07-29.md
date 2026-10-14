# VJ language foundation contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Authority:** `docs/plan/vj-language-foundation-tasklist-2026-07-29.md`

VJ is a simple, gradual, general-purpose language for building servers, games,
tools, desktop applications, and other products. It prioritizes a small
understandable core, explicit dynamic boundaries, GC by default, native
performance where useful, deterministic resource ownership, and VM/native
semantic parity. It does not define itself as a Web language.

## Contract map

The foundation is split into one owner document per capability:

- charter, core surface, and complexity budget;
- value/type boundary and dynamic-boundary ergonomics;
- type composition and typed collections;
- errors, deterministic cleanup, modules, packages, and FFI;
- VM/native parity;
- concurrency/task baseline and GC/real-time behavior;
- developer tools and representative product validation.

The canonical task list records the ordered closure and evidence. This contract
does not promote deferred async syntax, channels, borrow checking, HKT,
reflection-first APIs, or Web-specific language forms into the current core.

## Supported onboarding path

From a clean source checkout:

```text
zig build
$VJ_ARTIFACT_ROOT/bin/vj run <program.vj>
$VJ_ARTIFACT_ROOT/bin/vj build <program.vj> --emit exe -o <program.out>
zig build test-test-runner
zig build test-diagnostics-abi
zig build test-mem-profile
```

The product, parity, and tooling evidence documents define the exact fixture
and target scope behind these commands. Auxiliary tools remain source-checkout
tools until a separate public distribution contract promotes them.

## Machine gate

Run:

```bash
python3 scripts/checks/language/check_vj_language_foundation_contract.py
```

The gate requires all 16 foundation tasks, all evidence documents, and the
current README/formatter wording to agree with the deferred-feature boundary.
