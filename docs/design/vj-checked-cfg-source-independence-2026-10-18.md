# Checked CFG execution metadata authority

Date: 2026-10-18. Status: implementation and qualification pending.

## Boundary and evidence

The portable-template gate still fails for all six fixed consumers. A portable
body codec is absent. Before encoding bodies, the ordinary CFG producer must
consume copied checked execution metadata rather than recover it from syntax.
Current inspection finds remaining syntax reads in assignment classification,
statement-kind validation and host/indirect call source positions. A post-seal
payload-retirement control will establish the executable contradiction before
repair. These are one authority defect, not separate delivered features.

Rust MIR uses explicit types and indexed locals and basic blocks, with source
information carried alongside the IR:
<https://rustc-dev-guide.rust-lang.org/mir/index.html>. VJ adopts the checked
metadata authority principle here. This does not claim MIR equivalence or a
complete portable representation.

## Design comparison and invariants

Rechecking AST tags after sealing would preserve two mutable authorities. Copying
syntax into replacement AST objects would preserve the same dependency. Instead,
use the admitted statement/expression kind, target operand type and source offset
already present in the shared immutable checked body. No additional cache,
selector, adapter or runtime is introduced.

Checked lowering must never use syntax payloads to choose assignment storage,
validate statement kinds or publish call source offsets. Invalid checked offsets
must still reject before narrowing to the instruction ABI. Expression-only
unsealed test entry points retain their existing syntax contract. Typed lookup
must fail closed when metadata is absent; it must not fall back to syntax.

## Lifetimes, concurrency and failure

This change does not release the source arena: declaration, binding, type and
expression identities still borrow it. It introduces no new allocations or
shared mutation. The source generation remains retained through lazy lowering;
checked bodies remain immutable and instance type views remain instance-owned.
Payload mutation occurs only in an isolated test after collection/sealing, with
no concurrent reader. Existing malformed-body admission and depth checks remain.
On unsupported or malformed metadata compilation fails; no source reparsing or
alternate execution route is allowed.

## Migration and acceptance

1. Extend original/poisoned sync and async controls with assignment and indirect
   closure calls. After sealing every retained body, overwrite expression and
   statement execution payloads and source positions before lazy lowering.
2. Retain the exact failing baseline command, source and executable identities.
3. Replace the residual execution reads at the common CFG owner.
4. Require result 42 for original and poisoned cases in Fast and Safe, and verify
   indirect instruction positions against original sealed call locations.
5. Run product/database and applicable ordinary package/service regressions on
   fresh producers. Preserve unchanged template failures and unknown performance.

This gate does not admit pointer-free decoded bodies, remove borrowed identity
lifetimes, close either blocker family, or authorize Node comparisons. Complete
body/reference transport and its ordinary consumer admission remain required.
