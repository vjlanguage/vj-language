# VJ Blog HTTP Drain Acquisition (2026-10-20)

The VJ-only drain acquisition exercised source, checked program, and optional
AOT lanes against the same seeded Blog workload. It ran nine cases and checked
that completion drained background work, durable effects were preserved, and
shutdown returned successfully. Input stability was verified.

The acquisition is scoped to VJ. Node.js comparison was not run because the
replacement correctness gate is not complete. The raw cohort was sealed with
cryptographic member digests and archived outside the checkout under the local
evidence archive. The evidence remains historical until the full replacement
gate and current equivalent workload matrix are complete.
