# VJBlog HTTP composition migration record

<!-- VJ-DOC-SCOPE: historical migration record with current source status; claim-audited 2026-12-05 -->

This 2026-09-28 record captures the migration from the legacy Express graph to typed VJ-owned routes. Its phase order and route counts are historical. Current implementation ownership is `vjblog/api.vj`, `vjblog/src/api/applicationRoutes.vj`, and `std.httpRouter`; this page is not a current implementation contract or release-acceptance record.

## Current source boundary

`vjblog/api.vj` validates configuration and schema, creates process-owned database and signing capabilities, builds one `ApplicationServices` value, creates the route table through `applicationRoutes`, and serves it with `std.httpRouter.serveWithMiddleware`. The composition imports public routes, authentication, admin reads, comments/users/preferences, working copies, revisions, templates, reviews, taxonomy/settings mutations, plugins, and page/post/media mutations. No current `vjblog/api.vj`, package manifest, or route composition import references `vj-express`.

Route families return typed `std.httpRouter.Route` values and receive process-owned capabilities. `ApplicationServices` contains `Database`, root directory, environment, login configuration, and public origin; `applicationRoutes` also receives the validated runtime schema. The API process opens resources before route construction and awaits the service-lifetime listener before closing the database. Development can generate ephemeral Ed25519 keys; production requires configured signing keys.

The composition is a unified VJBlog API route table, but that alone does not establish full behavior parity or release qualification. Current real-listener coverage includes public API, authentication/JWT, admin lists, settings, comments/reviews, media, and post/page CRUD scenarios. The integration scripts are the owners of executable expectations.

## Retained runtime boundaries

- API middleware owns request IDs, response security headers, configured CORS, API error mapping, and optional process-local rate limits (`vjblog/src/api/httpPolicies.vj`).
- The web ingress owns web asset and fallback routing (`vjblog/src/api/webIngress.vj`). The transport enforces request body limits; current transport behavior is not the JSON body-limit error mapping proposed in this record.
- `queryOrNull`, `executeOrNull`, and `executeTransactionOrNull` are explicit database absence/failure policies. Strict DB functions continue to propagate task failures.
- Production TLS is terminated by the configured reverse proxy; trusted-proxy behavior, distributed rate limiting, TLS listener support, full error-policy parity, and whole-product semantic/performance qualification require their own current acceptance evidence.

The large historical route inventory, Express comparison details, migration sequence, and benchmark queue have been removed here. Dated measurements and acceptance state remain in the [performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md); current route behavior is defined by implementation and maintained integration tests.
