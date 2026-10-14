# VJ Language Foundation Stage One Acceptance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Scope:** `VJLANG-LT-001` through `VJLANG-LT-010`
**Acceptance owner:** VJ Language Foundation task list

## Result

Stage One is accepted for the current owner-controlled task model. The public
surface is `std.task`; no `async`/`await`, promise-chain, channel, actor, or
implicit-worker syntax was introduced.

The task lifecycle is covered by executable server, game, and compiler-tool
fixtures on both the VM and native paths. Native runtime cleanup, closure and
aggregate-result ownership, failure propagation, cancellation, timeout
observation, cross-module capture, repeated observation, and explicit close
are included in the evidence.

## Evidence commands

The following commands passed on the current macOS ARM64 development host:

```text
python3 scripts/checks/language/check_vj_language_foundation_contract.py
python3 scripts/checks/language/check_vj_language_complexity_budget.py
python3 scripts/checks/language/check_vj_language_dynamic_boundary_tax.py
python3 scripts/checks/language/check_vj_language_type_composition_contract.py
python3 scripts/checks/language/check_vj_language_value_type_boundary.py
python3 scripts/checks/language/check_vj_language_grammar_contract.py
python3 scripts/checks/language/check_vj_editor_grammar_contract.py
$VJ_ARTIFACT_ROOT/bin/vj lex docs/plan/vjTaskApiPrototype.vj
$VJ_ARTIFACT_ROOT/bin/vj dump --ast docs/plan/vjTaskApiPrototype.vj
zig build test-parser
zig build test-semantic
zig build test-async
zig build test-vm
zig build test-native-runtime-strings
scripts/checks/workflow/check_vj_task_vm_native_parity.sh
scripts/checks/language/check_vj_product_fixtures_vm_native.sh
```

Observed focused results:

- foundation contract: `16/16` tasks and deferred-feature checks passed;
- complexity budget: `49/49` keywords, `46/46` operator-like tokens,
  `121/121` grammar tokens, `83/83` grammar rules, and `287/287` inventory
  rows;
- parser: `98/98` passed;
- semantic: `22/22` passed;
- async runtime: `61/61` passed;
- VM: `79/79` passed;
- native runtime: `330/330` passed;
- the aggregate task VM/native parity matrix passed;
- the server, game, and tool product fixtures each passed VM/native execution
  and the aggregate product-fixture gate passed.

## Public reference

The current API is documented in
[`docs/reference/vj-task-api.md`](../reference/vj-task-api.md) and linked from
the Concurrency section of
[`docs/reference/language-reference.md`](../reference/language-reference.md).
The reference records the actual `std.task` signatures, owner-thread boundary,
timeout behavior, failure and cancellation semantics, explicit shutdown, and
the deliberately deferred channels, actors, and async syntax.

## Deferred scope

The following remain explicitly outside Stage One:

- `async` and `await` language syntax;
- channels and actor syntax;
- implicit worker execution of VJ callables;
- a generic public `Task<T>` syntax surface;
- a portability or throughput guarantee based on the host-local measurements.

These are future owner tasks, not hidden acceptance assumptions.
