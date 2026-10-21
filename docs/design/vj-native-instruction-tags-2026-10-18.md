# Native instruction tag admission

Status: implementation contract, 2026-10-18. Current and archived ordinary source
controls succeed, program builds succeed, and program restore rejects ScalarUnary.
The runtime emits kind13 but image admission still bounds tags at InlineString12.
This is a format/admission contract contradiction, not a measured performance cost.
Retained baseline: reexport-binding-20261018T021447Z/numeric-artifact-*-v2.

## Decision and invariants before implementation

Keep one native instruction record and tag authority for source/runtime/artifact.
Put nonserialized Count sentinels after the contiguous Kind and Binary enums, and
validate both tag fields through a constexpr member owned by that record. Preserve
all existing numeric assignments, including Invalid0 (a legal unavailable-native
record tag, not arbitrary input). Count and unknown bytes reject. Both wire decode
and component image restoration consume the same predicate. Do not route rejected
images through a source compiler, alternate selector, or permissive native fallback.
Existing frame/operand/type/slot admission remains mandatory. A valid tag alone is
not proof of a valid instruction or checked program.

No value, scheduler, roots, ownership, host effects or concurrency policy changes.
The predicate allocates nothing and retains nothing; existing immutable generation
and loader lifetimes remain. Failure returns the existing image-kind diagnostic
before runtime effects. Existing tags/wire bytes stay stable; no compatibility decoder
or version bump is needed for correcting admission of an already-emitted tag.
Source changes invalidate producer qualification and require fresh evidence.

Compare: changing one hard-coded upper bound fixes only today's omission and leaves
the same drift risk. Removing range validation accepts malformed data. A Count-based
predicate at the declaring owner preserves compact contiguous tags and shared checks.
LLVM documents explicit instruction record codes in its bitcode format; apply the
single format-contract principle without adopting its wire representation:
https://llvm.org/docs/BitCodeFormat.html

Acceptance: current numeric source/program/AOT equivalence, full maintained signature
regression, conversion artifact product roundtrip with execution, direct restored-image
rejection of sentinel/255 in each tag field, exhaustive byte-domain predicate checks,
and Fast/Safe product/database regressions. Renew re-export and representative service
qualification as applicable; none of these scoped controls closes the final goal.
Benefit: ordinary backend/automation artifacts execute valid numeric conversions.
Agents get reproducible format errors for invalid tags. Placement: core artifact/runtime
contract. Complexity: two sentinels and one shared bounded predicate; expected speedup
and remaining effort unknown. Full lifecycle/tier/performance acceptance stays open.


Test-fixture qualification: direct component image hydration requires serialized
value layouts as well as execution metadata. The first two negative acquisitions
failed at the fixture's missing-layout precondition and are retained. The maintained
test now supplies the actual source layout vector, demands lazy plans before runtime
execution, and first proves the identical unmodified image admits successfully.
Only then do Count/255 mutations qualify the malformed-tag rejection checks.
