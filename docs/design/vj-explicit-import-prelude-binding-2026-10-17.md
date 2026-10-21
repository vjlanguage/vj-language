# Explicit imports own their lexical binding

Date: 2026-10-17. Status: implemented; scoped correctness qualification passed.

## Confirmed ordinary-path failure

Producer 76705a2db33edbb56aa2b51395e57afe6bb5952507cfccdc7de590e36cc86fc0
accepts a named package import of `len` aliased as `customLen`, but rejects the
identical imported declaration without that alias during executable discovery.
Evidence: docs/plan/evidence/package-owner-collision-20261017T140414Z/.
Other tested names (hasText, scalarLen, substring, fromInt) pass. These controls
reject the initial hypothesis that all same-name standard-library exports cause
this failure. No performance result is claimed.

The package import collector declines an existing local builtin. The general
named-import binder then silently skips that import because a builtin exists.
Consequently the checked call retains the prelude `len` instead of the explicitly
imported declaration. Executable discovery reports a missing external callable.
Namespace imports already replace builtin bindings. Named imports must follow
the same ownership rule.

## Design comparison and decision

Rust separates lexical resolution from crate metadata and executable identity:
https://rustc-dev-guide.rust-lang.org/name-resolution.html
https://rustc-dev-guide.rust-lang.org/backend/libs-and-metadata.html

VJ already has a canonical export resolver and a builtin-rebinding operation.
Rejecting every collision would unnecessarily reserve prelude names; skipping
imports is the observed incorrect behavior; a runtime alias or special-case len
would preserve the wrong owner. Select one compiler helper for named binding
publication, used by both package collection and authenticated module binding.
It replaces a local builtin after resolving the export and otherwise defines a
new binding. An existing non-builtin declaration remains a duplicate error.
This is lexical publication, not execution selection or a compatibility adapter.

## Invariants and boundaries before implementation

- Explicit valid imports own their local spelling, type, declaration, effects,
  and canonical source/package linkage. Builtin identity must not survive.
- Replace only a builtin in the importing analyzer's current scope. Never mutate
  a shared prelude, parent scope, dependency owner, or exported declaration.
- Export lookup and candidate validation precede replacement. Missing exports
  remain errors and do not become builtin calls.
- A second import/local declaration with the same spelling is a duplicate even
  if the first import replaced a builtin. No second owner is admitted.
- Existing symbol table owns allocation and destruction; the helper borrows
  symbols. Rebinding uses the existing field-reset operation, with no new
  lifetime, thread, runtime, GC, scheduler, or host-effect owner.
- Failure returns to existing semantic diagnostics. Full static-import checking
  must reject an invalid program before main or user effects.
- No artifact format changes; rebuilt executable identity invalidates prior
  checked packages through the existing producer authentication.

## Migration and acceptance

Replace the silent builtin-skip behavior at named import publication. Keep all
non-collision package behavior under its existing canonical owner. No legacy
runtime path is restored.

Retain the failing producer and exact source before edits. Test relative and
manifest dependency imports, unchanged and aliased spellings, direct and
function-value calls, source/program/AOT, and missing/duplicate exports before
observable effects. Run maintained product/database/scheduler/GC suites and
representative Express/Blog service correctness on the new producer. Prior
performance results are historical; no Node comparison is permitted yet.

Backend/automation benefit: dependency APIs may use prelude names without hidden
binding changes. Agent benefit: declared imports predict the executed function;
failures belong to semantic diagnostics. Placement: compiler semantic binder.
Complexity: one shared helper and deletion of a silent skip. Numeric speedup is
unknown. G1 and G4 remain unproven until their full acceptance scope is covered.

## Verified disposition

The new producer 37a52aebf5f78fd41fbfe940a90a849b8651a3f7c76709c925bf78c3cc72b26e
passes 36 explicit-import checks, including direct/function-value calls to a
custom assert that must replace the prelude host identity, all three execution
lanes, and specific before-effects rejection diagnostics. Fresh Fast/Safe suites,
10 source-authority cases, 6 ordinary promotion cases and 240 representative
service responses pass. Current evidence is retained in the named cohort above.
The separate global-prelude registration defect remains open and G1/G4 remain
unproven; no full-goal or performance acceptance is claimed.
