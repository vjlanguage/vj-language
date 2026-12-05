# Function Admission Certificate

## Problem

The checked artifact now stores canonical program tables, derived type-transfer
facts, and a version-3 pointer-free function certificate. Before this slice,
loading reconstructed the semantic `Function` graph and repeated CFG copying,
local/type validation, dominance, borrow, capture, and body checks.

The current diagnostic trace attributes the largest remaining admission cost to
these operations:

| Phase | Latest measured cost |
| --- | ---: |
| Function admission | 24.838 ms |
| CFG copy and validation events | 12.699 ms total |
| CFG dominance and borrow events | 8.828 ms total |
| Body admission | 6.862 ms |

Evidence for the pre-certificate baseline: [`summary-execution-image-transfer-v3.json`](../plan/evidence/vj-artifact-startup-20261011/summary-execution-image-transfer-v3.json) (unavailable).

## Decision

Add a producer-owned function admission certificate to the checked execution
image. The certificate is a derived execution section, not a source cache and
not an authorization token. It records the canonical function facts that were
already admitted by the producer so the loader can construct the immutable
execution owner without rebuilding the same C++ graph.

The certificate must be versioned and length-bounded independently from the raw
program-table section. A new image version must contain explicit lengths for
the table, type-transfer, and function-certificate sections. Older image
versions remain readable until their normal retirement point.

## Certificate contents

For every function, the certificate contains:

- scalar header: value/local counts, entry block, result type, async state,
  closure state, and body-materialization state;
- parameters and capture layouts;
- canonical value and local type vectors;
- block order, terminators, and phi incoming edges;
- normalized instructions, call arguments, and closure capture sources.

All indices remain image-local integers. No section may contain pointers,
allocator handles, callbacks, AST addresses, source objects, or runtime-owned
arena identifiers.

## Loader verification

The loader must reject a certificate before publication when any of these hold:

1. counts exceed the artifact limits or section bounds;
2. function count, dimensions, scalar types, or instruction fields disagree
   with the canonical program tables;
3. block, phi, call, capture, local, or target indices are out of range;
4. the entry contract, initializer contract, closure contract, or async
   suspend/resume contract is inconsistent;
5. the certificate's canonical type vectors disagree with the serialized
   type-transfer facts;
6. the certificate digest does not cover the exact table and derived sections.

The verifier is structural and bounded. It must not call the source semantic
analyzer or rerun `admit_cfg_function`, `validate_cfg_dominance`,
`validate_aggregate_borrows`, or `admit_cfg_program_body` after successful
verification. Aggregate/layout and host-contract checks remain separate until
their own image sections are serialized.

## Migration order

1. Add an owned `admitted_functions` field to `CheckedSourceProgram` and keep
   source publication as the certificate producer.
2. Implement bounded encode/decode with an explicit section length and a
   round-trip check against the current raw tables.
3. Implement the independent structural verifier and malformed-image cases.
4. Pass verified functions into baseline publication and remove the repeated
   function/body admission from artifact startup.
5. Measure the ordinary artifact path. Treat the result as a diagnostic until
   multiple equivalent rounds and the full correctness gate pass.
6. Serialize aggregate/layout, operation-plan, host-binding, and runtime
   baseline sections so the complete image can remove the remaining freeze
   work as well.

The certificate is complete only when it preserves the same rejection behavior
as source admission and the normal product path passes the existing semantic,
lifecycle, and response-contract tests.

## Current implementation evidence

The version-3 producer, bounded decoder, and independent table comparison are
implemented in `checked_function_certificate.hpp`,
`checked_program_artifact.hpp`, and `checked_program_cfg_admission.hpp`.
`summary-function-certificate-v3.json` records one ordinary artifact run with
a valid health response and clean process exit. Function admission fell from
24.838 ms to 7.131 ms and initial admission from 42.566 ms to 17.703 ms in
that diagnostic round. The later ReleaseFast run in
`summary-function-certificate-v5.json` passed the same response contract with
0.759 ms of function admission and 1.475 ms of initial admission after the
one-pass table decoder was added. These runs use different build
configurations and are diagnostic evidence, not a controlled performance
claim. Multi-round correctness and the remaining image sections are still
required; this is not a Node.js parity claim.
