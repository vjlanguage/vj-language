# HTTP workload equivalence qualification

## Boundary and invariant

This acquisition follows the accepted G1-G5 correctness contract in `docs/plan/evidence/contract-disposition-20261019T055232Z`. The ordinary VJ source command and Node Express application receive the same request bytes. This is differential correctness evidence, not a performance comparison. No timings or resource ratios are scored. Existing runtime, VJ workload and standard-library bytes remain unchanged.

The application contract covers route matching, decoded path parameters, JSON echo behavior, malformed requests, raw request-body limits and clean signal shutdown. Status, complete UTF-8 body/strict response JSON, Content-Type and declared response length are compared. Incidental server headers are retained in raw records but are not application requirements. Database effects and background tasks are absent in this small application. Active cancellation and complete Blog equivalence are outside this bounded check and remain required before final performance acceptance.

For backend development, this prevents measurements of different application behavior. For agent verification, retained input/response bytes and exact installed dependencies permit diagnosis rather than inferred parity. Placement is application configuration plus verification tooling; no VM, GC, scheduler or compiler change is made. Complexity cost is one maintained differential checker and explicit Express configuration. Expected improvement is valid workload qualification, not faster execution.

## Baseline and design comparison

The original Node reference loaded Express through the website package, whose installed dependency was absent. Express 5.2.1 is now an explicit locked dependency of the HTTP application package, and the small reference imports it normally. Installation used `npm install --prefix benchmarks/http --save-exact --ignore-scripts --no-audit --no-fund express@5.2.1`. This only qualifies the Express application; skipped native dependency scripts do not qualify Blog markdown or other native modules.

After repairing dependency ownership, 31 identical cases exposed 22 behavior mismatches. Express defaults contributed case-insensitive and trailing-slash routes, implicit HEAD, JSON-only media handling, strict object/array parsing and a 100 KiB limit. The old reference also omitted or copied non-string echo fields, classified malformed dynamic URLs as 500, used a prefix heuristic for 405, and parsed invalid JSON before route dispatch. The [official body-parser documentation](https://expressjs.com/en/resources/middleware/body-parser/) describes its media-type, size, strictness and inflation behavior.

The chosen application design declares strict case-sensitive routes, explicit methods, a one-MiB raw transport limit and handler-owned JSON parsing. It preserves Express as the ordinary router and uses its public configuration/middleware API. It adds no runtime selector, precomputed response or benchmark bypass. Parser failures now remain client errors, including explicit 415 for unsupported encoding. This choice closes 21 of the original 22 mismatches, but does not establish complete equivalence.

## Confirmed remaining boundaries

1. Duplicate JSON names: `{"name":"a","name":"b"}` produces echo `a` through VJ `std.json.objectGet`, versus `b` through Node `JSON.parse`. The typed VJ representation preserves fields in order, and `objectGet` returns the first match. [RFC 8259 section 4](https://www.rfc-editor.org/rfc/rfc8259#section-4) identifies duplicate-name interoperability differences; it does not require one winner. Treat this as an explicit language/application policy decision. Do not silently change core semantics, implement a comparison-only parser or exclude the failing case to score performance.
2. Request Content-Encoding: VJ currently consumes raw bytes without interpreting the encoding header. Express raw parsing with inflation disabled rejects nonidentity encodings. Both an encoded GET and POST therefore differ (VJ 200, Node 415). A shared raw/decoded/rejected input contract must precede another implementation change. The incorrect Node 500 classification has been fixed; cross-runtime equivalence has not.

The next design must cover duplicate-field lookup, object enumeration/updates/serialization, malformed UTF-8 and encoded transport bytes across ordinary backend APIs. Compare accepting with a declared winner against rejecting ambiguous inputs at the common application boundary. Any standard-library/runtime change must invalidate and requalify its affected correctness/artifact populations before new performance comparisons.

## Evidence and acceptance

Evidence: `docs/plan/evidence/http-equivalence-20261019T060306Z`.

Final checker execution: 33 request cases per runtime, Fast and Safe separately. Each configuration has 30 matching cases and three mismatches in the two families above. All four final server processes exit cleanly after SIGTERM. Exit status 1 from the checker means captured inequality, not accepted equivalence. Earlier acquisitions and reviewer-discovered failures remain retained. Six focused oracle checks cover malformed JSON, invalid UTF-8, partial reads, added dependencies, retargeted file symlinks and rejected directory-root symlinks.

The checker authenticates logical installed dependency paths, file hashes and file-symlink targets both before and after acquisition, and rejects directory symlinks. It captures raw HTTP status/headers/body before decoding. Current G1-G5 producer/source identities were separately reauthenticated. The gate remains accepted for its prior pinned contract; the stricter comparison prerequisite is RED. G6/G7/G8 remain open or unknown and all six performance values and Node ratios remain unknown.

Blog source review separately finds an unresolved sync/worker database selector, no request-abort cancellation interface in the worker queue, parser-before-request-ID ordering and incomplete error/method parity. These are source findings, not newly executed Blog differential tests. Full Blog business effects, background work and shutdown still need a fixed equivalent reference and acceptance population. Sampled Express parity cannot substitute for that work.
