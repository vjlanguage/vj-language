# Testing and Evidence

Date: 2026-10-02. Status: Current verification guidance; no test run implied.

Use the guarded repository entry points:

```sh
make test
```

The [Makefile](../../Makefile) forwards this to the [build wrapper](../../scripts/maintenance/vj_build.sh).
The default aggregate excludes the independent formatter lane; use make test-vjfmt
when formatter behavior is in scope. Check target definitions and selected options
before running focused suites. Do not bypass build/resource ownership guards.

Choose checks from the change's actual owner and acceptance contract. Functional
changes need relevant positive, negative, and boundary behavior; resource and task
changes need failure, cancellation, and cleanup evidence. Run broader checks only
when the contract or new evidence requires them. A legacy suite cannot certify a
replacement path, and a component test cannot establish full application parity.

For examples, declare the language/toolchain version, dependency identities,
strategy, invocation, expected output, and side effects. Promote examples only
after executing that contract. Historical/manual snippets remain unqualified.
For agent tasks, use independent behavioral acceptance and report budgets, model
and tool versions, repair rounds, and human intervention separately from runtime
correctness and performance.

For documentation-only changes, inspect the diff, verify local links and anchors,
and check scope labels and current-source references. See the
[documentation audit](../completed/vj-documentation-reconciliation-audit-2026-10-02.md)
for reproducible checks. No language build is needed to prove a corrected link.

Report checks actually run, failures, unverified scope, commits, push state, and
release/runtime evidence separately. Never replace missing evidence with a different
implementation's result or treat a plan/checklist as completed implementation.
