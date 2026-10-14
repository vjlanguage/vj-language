# Health Control Admission Contract

Status: Design for the Express control used in expanded C++ production acceptance.

## Owner and decision

The VJBlog application owns the health business contract. The Node Express control must implement the same observable contract and SQL phases. This change repairs control equivalence; it is not an engine optimization or a performance result. Previous captured timings retain their original control identity and cannot be reused as scores for this revision.

Each request reads the presence of users, posts, pages, site_settings and vjblog_schema_migrations. Only when all five exist does it issue a separate aggregate query for the admin user, visible posts, site title and migration version. Otherwise all four aggregates are zero. Four directory checks remain in the response projection. A healthy result returns HTTP 200; an unhealthy health result returns HTTP 500 with the structured health payload.

## Boundaries and failure

The control shares one query/probe owner between synchronous and worker database modes through a shared sequential probe interface. Worker mode submits two separately awaited queries for healthy schema and one for absent schema, matching VJ's statement phases. No request-result cache, special benchmark path or additional transaction is introduced. Node retains its normal per-connection prepared-statement reuse for both health phases. Worker mode exposes each phase as a separately submitted operation; it does not merge both into one worker trip.

The two reads do not promise a single transaction snapshot. Concurrent removal between schema and aggregate reads can fail and propagates through the existing request error boundary. Storage failures are not converted into healthy results or schema absence. Database ownership, worker drainage and close policy remain with the existing storage/pool owners. Startup still validates health before listening; this change does not promise startup acceptance of a missing application schema, because other application statements require that schema.

## Validation

Tests must prove query order and conditional execution, count values, missing-table zero values, exception propagation, actual SQLite drop/restore behavior and worker behavior. A product fault test must compare VJ, Node synchronous and Node worker source servers after readiness, checking status, payload and required response headers and awaiting every child exit. Concurrent schema mutation snapshot equivalence remains unqualified until an explicit concurrency contract is tested.

Backend value: trustworthy service diagnostics and comparison. Agent verification: explicit phases and reproducible fault cases. Placement: application control/harness, not language core or standard library. Complexity: one shared probe function replaces duplicated combined health SQL.
