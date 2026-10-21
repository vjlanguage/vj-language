# Typed JSON and HTTP input-policy qualification

The public typed JSON lookup now selects the last matching field while retaining its explicit ordered-field representation. The ordinary HTTP transport rejects unsupported content codings before allocating an application request or consuming its request identity. All native bodyless responses now complete their logical write state, fixing the HEAD failure exposed by the new rejection tests and allowing subsequent requests on persistent sockets after HEAD/204/304.

The Node reference application declares the same coding policy and validates Unicode scalar strings and finite numbers across the entire JSON document, including members later overwritten by duplicates. It retains ordinary Express routing and the native JSON parser. There is no runtime selector, precomputed response or alternative benchmark path.

## Current executed evidence

Evidence root: `docs/plan/evidence/input-policy-20261019T060910Z`.

| Check | Fast | Safe |
|---|---|---|
| Guarded installed product, product/session, scheduler, GC, database and parser graph | Passed after retained Fast failure/fix | Passed |
| Maintained package/artifact/service/promotion/cancellation qualification jobs | 61 passed | 61 passed |
| Added typed JSON job: 12 branches through source/program/AOT | Passed | Passed |
| Ordinary Express/Blog validated service responses | 240 | 240 |
| Native coding controls | Eight rejected before admission; four contiguous accepted IDs; zero abort callbacks | Same |
| Native bodyless controls | HEAD/204/304 each allow a subsequent request on the same socket | Same |
| Final paired HTTP cases | 53 matched; zero differences | 53 matched; zero differences |

Eleven focused evidence-oracle controls pass, including actual HEAD-byte capture, physical EOF versus advertised close, partial/malformed response retention, installed dependency changes and an absolute wire deadline. Three maintained Node JSON test groups pass. Final paired servers have four clean exits. Earlier expected RED baselines, the implementation failure, the 42-case passes and the expanded Unicode baseline are retained.

The current correctness gate binds fresh installation output, actual CLI build-info, installed artifacts/stdlib sources, full source identities, 122 maintained jobs, two added JSON jobs and the inherited 16 source-owner invariants. The comparative checker requires this gate before launching Node. The fresh source inventory additionally binds 23 standard-library source inputs that were not in the predecessor's top-level source manifest; installed package/source identities and service snapshots were already separate evidence boundaries.

## Root cause and limits

The first native implementation attempt failed because uWebSockets reports a bodyless representation length without advancing its internal offset; its completion condition therefore stayed false. The owning transport now sets that logical offset before ending without a body. A dummy abort owner was not introduced. Existing request/cancellation/drain ownership remains shared. The native helper and new test coverage received C++ review; Node application/validation changes received JavaScript review; acquisition and raw-wire corrections received Python review. A narrow C++ 204-header oracle limitation is documented in the design; the actual helper's no-framing branch and same-connection behavior remain supported independently.

All six performance metrics and Node ratios remain unknown. The final eight-condition goal is incomplete. G1-G5 are requalified within the current macOS/arm64 scope; G6/G7/G8 remain open or unknown. Full Blog database effects, files/auth, background work, cancellation and shutdown equivalence are the next required population. No performance acquisition, release, commit or push is claimed.
