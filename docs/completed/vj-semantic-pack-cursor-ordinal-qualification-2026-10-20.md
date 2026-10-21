# Semantic-pack cursor qualification

The maintained component-product suite failed in both Debug and ReleaseFast
after the checked type-parameter ordinal was added to the semantic-pack wire
format. The failure was in the test fixture cursor, not in pack decoding: its
manual parser skipped the former eight-byte type-parameter payload and became
misaligned before the next type kind. The cursor now consumes the twelve-byte
payload that includes the authenticated ordinal.

Validation used the guarded build entry point against the current worktree:

```text
scripts/maintenance/vj_build.sh test-component-product             PASS (Debug)
scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast test-component-product PASS
scripts/maintenance/vj_build.sh -Doptimize=ReleaseSafe test-component-product PASS
```

The suite still prints expected negative-admission diagnostics for forged
package/body inputs; those cases are followed by their passing rejection
assertions. This closes the stale fixture-format failure only. It does not
change the full replacement-goal status, cross-runtime acceptance, or the
unknown performance metrics.
