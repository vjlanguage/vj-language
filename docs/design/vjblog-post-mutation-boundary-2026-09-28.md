# VJBlog Post Mutation Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: The replacement post routes are implemented and covered through the
ordinary VJ application entry. Full VJBlog equivalence and performance remain
unverified.

## Ownership

`postMutationRoutes.vj` owns the POST, PATCH, and DELETE routes for
`/api/v1/admin/posts`. It accepts the typed HTTP request, database capability,
and startup-validated authentication configuration. It depends on the
replacement Markdown renderer and the authentication route's verified
principal response. It does not call the legacy Express handlers or their
repository graph.

The handler layer owns HTTP validation order and response mapping. SQLite
statements are parameterized. The post plus category/tag association changes
share one connection-pinned database transaction. Revision insertion follows
the committed mutation as best effort, matching the Node oracle's documented
failure policy. Delete removes category and tag associations before deleting
the post in the same transaction. Existing revision retention follows the
oracle behavior.

## Invariants and behavior

- Authentication is checked before body or resource validation.
- Update and delete return 404 for an absent post before attempting to parse
  an update body.
- Slugs are generated from the title when omitted and normalized using the
  Node fixture contract. Duplicate slugs return 409.
- Invalid cover media, scheduled posts without a timestamp, and invalid form
  fields return the oracle's status and JSON error shape.
- Post content and its category/tag associations commit together. Any failed
  write rolls back the entire mutation.
- Revision persistence is best effort after commit. A revision failure does
  not undo the successful post mutation.
- Create and update persist generated HTML from the VJBlog-specific Markdown
  owner, not the generic Markdown API directly.

## Design rationale

The implementation uses an explicit transaction capability pinned to one
SQLite pool connection, following the ownership model used by SQLx and
transaction-scoped APIs in Rust and Go database libraries. This avoids
interleaving the delete/insert association replacement across pool connections
and makes the post-plus-taxonomy invariant explicit. The transaction holds the
connection only for database work; rendering and revision writes occur outside
it. Revision history is intentionally separate because the Node contract
treats that write as best effort.

## Verification

The ordinary product-path CLI test launches the composed VJBlog application,
authenticates over HTTP, and exercises create, update, validation failures,
generated excerpt and HTML persistence, taxonomy association replacement,
revision persistence, missing-record ordering, and deletion cleanup against a
file-backed SQLite database. The corresponding Node oracle fixture is
`benchmarks/http/nodeVjblogPostMutationHandlers.test.mjs`.

This evidence covers the tested requests and fixture schema. It does not prove
all Node error/fault-injection behavior, complete application equivalence, or
any startup/runtime performance ratio.
