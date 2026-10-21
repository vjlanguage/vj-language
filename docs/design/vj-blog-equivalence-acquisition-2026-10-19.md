# Blog application equivalence acquisition

Status: acquisition contract before implementation. This population is diagnostic correctness, not performance acceptance. The full goal still requires complete application effects, background publication, active cancellation/shutdown and independent startup/runtime metrics.

## Fixed inputs and boundaries

Require an authenticated passed replacement correctness gate before launching a Node comparison. Recheck the VJ producer, installed stdlib/artifacts and every source identity bound by that gate. Bind the current Node executable, installed dependency tree, application modules, VJ package/source tree, checkers and cryptographic verifier to the new acquisition. Reject drift at completion.

Run the ordinary VJ migration once to produce the initial database and application directories. Freeze seed time fields to declared fixture dates after migration, then byte-copy the same small closed seed into each runtime. Record initial file hashes and complete SQLite logical state. Use normal `vj run vjblog/api.vj` and the full Node application. No prepared image, cache-only entry, reduced reference or performance selector is used.

Exercise public reads, misses, methods, input policies, authentication, authenticated admin reads, taxonomy/post/page/settings/media mutations, refresh replay/logout and their database/file effects. Each step has an independent expected status and effect predicate, plus a cross-runtime comparison of complete canonical payload, required headers and complete logical database/files. Failed prerequisites create blocked records rather than invented matching requests. Route-pattern coverage is recorded against the actual VJ route registration sources; unexercised patterns remain gaps.

## Nondeterminism and validation

Raw request/response bytes and all headers are retained before decoding. Reject malformed output, duplicate JSON fields, wrong types, incomplete response framing and missing required policy headers. Compare complete JSON values with strict type equality. Transport-owned rejections remain a separate boundary from application policy responses.

Generated access tokens must have a valid Ed25519 signature under the fixed fixture public key, the declared issuer/audience/type/subject/role/version, integral bounded iat/nbf/exp with the configured lifetime, and a valid fresh UUID. Only after verification may their random identity/time fields become semantic placeholders. Refresh tokens must have the declared shape, fresh opaque value and a corresponding correctly hashed database row. Preserve family relationships and replay/revocation state; never discard the entire refresh-token table.

Generated clock fields must parse as UTC and fall within the observed run window or the explicitly configured refresh expiry offset. Fixed seed/request dates remain literal. Media paths can normalize only after validating that their database row, response metadata and actual in-root file bytes agree; complete inventories retain unexpected files and side effects. Health root paths normalize only to the actual owned runtime root.

## Lifetimes, failures and storage

The acquisition owns migration/API subprocess groups until terminal exit and reaping. Every attempted request and failed readiness is retained. Failure finalizers record terminal acquisition state without replacing the original error. Per-step database snapshots use independent short-lived read connections. Shutdown validates SQLite integrity and final side effects, and records actual process outcomes. Ordinary signal shutdown alone does not establish active cancellation; separate pending-work controls remain required.

Declare one evidence budget and fixture budget before acquisition. Keep raw reports outside shared build/cache roots. No product rebuild is needed for a checker or Node application-only change. Preserve each baseline and rerun in a new child directory after changes. Earlier paired results become historical after any application/package change.

## Acceptance

This acquisition may expose mismatches and route gaps; those are progress evidence, not completion. Do not turn a bounded HTTP or CRUD pass into full Blog equivalence. Background-worker parity, active database/file/computation cancellation, all execution/startup lanes and six independent quantitative metrics remain explicit until proven. No performance comparison is authorized by a passing diagnostic subset.

Product assessment: complete backend-effect comparison benefits backend developers and gives agents reproducible failure inputs. The harness belongs in product checks; Node behavior fixes belong in the reference application, and VJ behavior fixes belong at the owning language/runtime/application boundary. Complexity is one stateful acquisition runner and explicit nondeterminism oracles, not a production adapter.

## Baseline decisions before application repair

The initial Node startup failed because the migrated seed creates the database but the Node application did not prepare the required content/media directories. After fixing directory ownership, the 71-case diagnostic set has 48 matching pairs. All 42 registered route patterns were exercised on VJ. The remaining differences include Express case/trailing-slash/HEAD/OPTIONS defaults and missing API miss/method contracts; policy headers/CORS preceding parse failures; unequal one-MiB versus 64-MiB request limits; unsupported content coding; and a refresh replay that returns before the transaction can revoke the token family. Later full-state mismatches descend from that missed revocation and must not be counted as independent root causes.

Use [Express's raw parser and public routing configuration](https://expressjs.com/en/5x/api/) to collect one bounded raw request body before API admission, then decode application JSON after policies. The ordinary multipart handler consumes this same raw buffer through Busboy; remove its alternate live request pipe. Reuse one identity-coding middleware across the Express and Blog applications. Retain the shared strict JSON lexical validation and native JSON.parse. A route-registration owner records paths once, installs explicit HEAD behavior and final method handlers through public Express APIs, and delegates all business handlers normally. No alternate execution selector or duplicated route implementation is introduced.

API policies validate first raw request/correlation headers, generate a UUID only when neither is valid, preserve the declared production/local-host and configured/development-origin rules, rate-limit before business dispatch, and emit CORS/preflight/security/error headers and bodies at the same application boundary. Content-coding and body-limit rejection remain transport-owned before those policies. Whole-body parsing errors are delegated to the actual business handler rather than replaced by a generic parser error page.

Refresh rotation, replay-family revocation and inactive-user revocation move into one exclusive writer transaction. The handler must not perform an active-token precheck that bypasses replay handling. Look up the user under the same lease; commit the replacement and prior-token link together. Canceled native work follows the existing rollback contract; no partial success is reported before commit. Add a real concurrent-refresh regression to verify one replacement and family revocation on replay. General full-workload background/cancellation parity is still open.
