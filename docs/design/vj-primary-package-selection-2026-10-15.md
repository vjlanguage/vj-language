# Primary package selection boundary

Status: Implemented and scoped verified. Pre-implementation boundaries and diagnostic configurations are retained.

## Root cause and design

Component build proves that an explicit primary or a unique package exists, then uses `declared_primary.value_or(*single_package)`. Function arguments are evaluated before value_or selects its value; for multi-package metadata with an explicit primary, single_package is empty. This violates the optional dereference precondition even when healthy Blog runs appear to work. It is an identity correctness defect, not a measured performance bottleneck.

Select the explicit primary with a conditional expression; evaluate the unique-package alternative only in the branch whose prerequisite proves it exists. Keep existing membership and owner checks. Reject catching optional access exceptions, unchecked sentinel identities, a second owner resolver, and silently selecting an arbitrary package. No new architectural subsystem or policy is needed.

[LLVM libc++ hardening documentation](https://libcxx.llvm.org/Hardening.html) treats optional as a container for valid-element-access checks. A temporary hardening definition in the product test translation unit will reproduce the actual component build precondition failure. This diagnostic configuration is separate from ordinary release measurements, does not certify the prebuilt library or ABI, and will not become a product build mode.

## Invariants, lifetime and failure

Exactly one authenticated primary is selected before package units and linked ranges are bound. Explicit primary wins; if absent, a unique package is required. Empty/multiple metadata without an explicit primary rejects before user effects. Foreign explicit primary rejects even when a single registered package could otherwise be selected. Existing package count, body ranges, type signatures and relocation checks remain mandatory. Metadata ownership/lifetime, locks, GC roots, scheduler, cancellation, shutdown and tier contracts do not change. No mutation or allocation is introduced by the selection expression, and failures retain existing component admission diagnostics.

This is core package identity logic used by backend dependency graphs. A direct primary-owner matrix makes identity rules inspectable and repairable by agents. Complexity is one guarded branch plus focused regression coverage.

## Acceptance

Exercise actual component freeze with two complete package units and either explicit primary, the unique implicit primary, missing multi-package primary and foreign primary. Validate selected function owners and execute admitted functions through a product session. These projected checked-table tests do not prove AST/package manifest parity; current real imported capture fixtures and Blog acquisitions remain independent. Retain hardened red/green source and result identities, remove diagnostic hardening, then run normal Fast/Safe and guarded product build. Reacquire owner/compiler-owner/middleware, source/artifact/AOT capture lanes, Blog GA, current startup/GC and invalidation. All Node comparisons remain disabled until the full replacement correctness gate; net metric effects remain unknown.

## Scoped results

Temporary extensive hardening causes the old expression to SIGTRAP. LLDB locates the stop in component build invoked by the new primary identity fixture. Changing only the selection expression makes the same hardened suite pass all seven cases. Remove the temporary hardening prefix before final ordinary Fast/Safe and product builds; those gates pass. No claim is made about whole-library hardening, sanitizer coverage or ordinary release crash frequency.

The matrix covers either declared primary with reordered actual checked tables, unique implicit primary, absent multi-package primary, foreign single/multiple primary and empty metadata. Valid owner identities map correctly and sessions execute each package's 42/7 result. Final current producer owner/compiler-owner/middleware, full Blog GA, two-mutation invalidation and four real capture execution lanes pass. Five independent acquisitions validate 1,500 capture iterations per source/artifact/AOT-source/AOT-artifact lane, 325 Blog responses, and a distinct 2,049-response GC window with four collection attempts. Separate five-round source and artifact startup traces remain attribution only.

Evidence: `docs/plan/evidence/primary-package-selection-20261014T181429Z/`, including current binary/source identities, diagnostic/ordinary raw outputs, debugger backtrace, exact commands, package artifacts and SHA-256 manifests. Full replacement correctness, net metric improvement and Node parity remain unknown; no Node comparisons were run.
