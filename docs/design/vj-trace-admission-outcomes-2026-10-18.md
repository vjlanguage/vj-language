# Trace admission outcomes

Status: implementation decision before diagnostic runtime changes.

## Baseline and attribution gap

The current Fast full backend gate passes, with typed-slot, baseline, JIT and AOT
work, but zero trace instructions. Repeating 512 real Blog `/api/posts` reads with
all bodies/headers and database state validated also yields zero trace publication
and zero trace instructions. The original default-limit diagnostic correctly
received HTTP 429 and is retained as a workload failure, not a runtime defect.
The second uses the application's existing 1024-request rate-limit setting; no
application feature or product execution selector is removed.
Evidence: `coordinated-tier-audit-20261018T134539Z`.

The tier worker currently discards the trace planner's rejection reason. Zero
publication cannot distinguish no eligible region from an unavailable plan,
baseline prerequisite, code emission or retirement. Do not alter trace safety or
thresholds before attributing this missing backend observation.

## Design comparison and decision

V8 separates typed bailout reasons from hard aborts in its compiler diagnostics:
https://chromium.googlesource.com/v8/v8/+/c310bfa7b81db3b36c34bacdbdeac938ed4937c7/src/codegen/bailout-reason.h

Use a small typed local build outcome and fixed diagnostic event names. Do not
parse error strings, add an eligibility cache, lower thresholds, or introduce a
benchmark selector. This belongs in core tier admission diagnostics; it helps
agents distinguish unsupported/profitless regions from failed compilation.

## Boundaries and invariants

- Outcomes distinguish unavailable checked input, asynchronous bodies, absent
  blocks, no contiguous safe region and a ready immutable plan. Existing error
  strings and admission decisions remain authoritative and unchanged.
- The outcome is local borrowed output of the existing builder, reset on every
  call. It creates no persisted state, wire schema, runtime root or code owner.
- Optional startup tracing receives bounded fixed stage/reason tags and existing
  function identity. No trace hook means no event string construction. One settled
  background attempt remains one attempt; no new retries or compilation work.
- Baseline-prerequisite and native-version failure are distinct from plan rejection.
  Exceptions preserve existing optional-tier fallback and retry classification.
- Existing task lifetime/drain and publication mutex/retirement rules remain
  unchanged. Diagnostic callbacks retain their current thread/lifetime contract.
- A missing trace is not automatically a correctness defect. G3 remains open until
  representative all-tier coordination is established; no performance claim.

## Acceptance

Keep ready-plan and rejection outcomes tied to the actual planner decisions,
including reusing the same outcome variable after success/failure. Run current
product/database suites in Fast/Safe, then replay the exact validated Blog load
against the new product and attribute its first decisive reason. Preserve all
original diagnostics and product identities. Any resulting semantic or tier
redesign requires its own invariants, root-cause decision and acceptance.
