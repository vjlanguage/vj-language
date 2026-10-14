# HTTP Product Cutover Checkpoint — 2026-10-11

## Decision

The maintained HTTP product boundary is `std.http` plus `std.httpRouter`.
`vj-express` and the older `express` package are retired implementation
surfaces. They are no longer part of the C++ release content contract.

The VJBlog production entry already imports the maintained boundary through
`vjblog/api.vj` and `vjblog/src/api/*`. The current C++ product runner admits
that entry through `ComponentProductSession`, `ComponentJobRuntime`,
`ComponentJobScheduler`, and `ComponentHttpJobCoordinator`.

## Evidence from the current tree

- `engine/stdlib/vj-express/` has been removed.
- The release manifest no longer stages `vj-express` or the old `express`
  package.
- No VJBlog production source under `vjblog/` imports `vj-express`.
- The maintained production sources import `std.http` and `std.httpRouter`.
- The representative HTTP source/program contract passes health,
  path-parameter JSON, POST JSON echo, response headers, and content-length
  checks, rejects malformed JSON with the shared `400 invalid_request` oracle,
  and verifies clean termination through `check_vj_http_representative_contract.sh`.
- The maintained VJBlog integration fixtures and HTTP benchmark fixtures no
  longer import the retired package. Historical `tests/express` fixtures and
  the public `examples/express` reference lane still contain retired examples;
  they are not current product evidence and must not be used as a cutover or
  performance claim.

## Required migration order

1. Keep the maintained VJBlog integration and HTTP benchmark closures on
   `std.httpTypes` and `std.httpRouter`.
2. Delete or rewrite the historical benchmark and example fixtures; no new
   benchmark may import a retired package.
3. Remove the remaining `tests/express` fixtures after equivalent maintained
   boundary tests exist.
4. Keep the source-tree check that rejects retired package imports from
   product, release, and benchmark paths.
5. Only after this cutover is complete, measure the single canonical
   `component-runtime` product path against Node under the benchmark contract.

This checkpoint deliberately makes no performance claim. It closes a product
ownership boundary so later measurements cannot accidentally exercise a
retired transport or compatibility implementation.
