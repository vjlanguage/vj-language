# VJ Replacement Progress

This table records the current replacement state. A correctness result does
not imply a performance result. Missing or stale measurements remain
`unknown`.

| Workload and package identity | Current evidence | Confirmed bottleneck or root cause | Design decision | Implementation status | Expected improvement | Acceptance result | Remaining gap |
|---|---|---|---|---|---|---|---|
| Express-shaped HTTP replacement; checked component package produced by the current ReleaseFast `vj` build | `make check-vj-http-cutover`; full `make check-vjblog-ga` on 2026-10-11; product-owner and retired-import checks; checked-package startup and 404/405 response checks pass | The previous launcher treated a checked package as an executable and bypassed the ordinary product owner | Build a checked program package and always execute it through `vj run` and `ComponentProductSession` | Maintained Express-shaped HTTP and VJBlog paths use the unified product owner; retired `vj-express` imports and legacy backend owners are rejected by product checks | Removes product-path divergence and makes package startup use the same ownership, scheduler, GC, host, and shutdown contracts | Express cutover passed representative source/program JSON, invalid input, route errors, async settlement/rejection, captured middleware, response dispatch, and shutdown; full VJBlog GA passed package boundary, invalidation, cycle rejection, client build, schema, worker, host effects, real HTTP CRUD/auth, JWT security, and Linux client substitute; performance metrics are `unknown` | Complete whole-language/host acceptance |
| VJBlog API and migration; `.vjbuild/api` and `.vjbuild/migrate` checked packages | `npm --prefix vjblog run build:api`; `npm --prefix vjblog run verify:artifacts`; `vjblog/tests/integration/test_jwt_api_http.sh`; `test_checked_graph_edge_order_is_not_semantic_order`; `test_checked_graph_reexport_uses_one_canonical_owner`; `make check-vj-checked-package-invalidation`; `make check-vj-package-cycle-rejection` | Checked graph matched imports by edge insertion order; deferred package binding and re-export processing changed that order | Match checked module edges by canonical `ASTDecl*` identity and reject duplicate or unconsumed edges; reject a checked package when any reachable source digest changes; reject cyclic package graphs before effects | Implemented in `include/vj/checked_compilation_graph.hpp` and the checked-package manifest path; reordered-edge, re-export, dependency-mutation, and cycle-rejection regressions now pass | Prevents valid multi-module packages from failing before lowering, prevents ordinary source runs from executing stale dependency artifacts, and keeps cyclic packages out of execution | ReleaseFast build, Debug full test suite, package build, artifact manifest, migration, health, auth, CRUD, CORS, error responses, clean shutdown, stale-package rejection, and cycle rejection pass | Close the broader language and host coverage gate |
| Authenticated semantic dependency pack; body-complete replacement pending | Declaration checking is supported; executable lowering rejects declaration-only owners | The old promotion path reparsed source and rebuilt the dependency owner during execution | Require a body-complete checked package and authenticated executable aggregate | Source promotion and its focused test were deleted; package boundary is fail-closed | Removes repeated source reconstruction once the body-complete owner is installed | No performance result; metrics remain `unknown` | Publish and consume the standard-library body-complete package |
| Ordinary source and checked package launchers | `vj check examples/demos/expressDemo.vj`; `make check-vj-component-tiers`; VJBlog checked-package startup | The replacement runtime was only partially represented at the product boundary | Keep one checked program, value model, scheduler, root/GC, host-effect, cancellation, and shutdown owner | Component product owner is active for the maintained VJBlog path; typed-slot, native baseline, owner-managed background tiered JIT, eager native optimized, guarded single-block trace, and eager checked-package modes publish through one tier owner | Eliminates legacy launcher/runtime divergence, removes first-use code emission after promotion, avoids the generic block-index lookup on proven linear hot paths, and supports an eager package launch mode | Product owner, package invalidation, cycle rejection, coordinated five-tier lifecycle test, Debug build, and full tests pass | Portable serialized native image and complete language/host coverage plus Node-equivalent performance evidence remain open |

The package-cycle gate now exercises the ordinary CLI with a re-export cycle.
The module loader rejects the cycle before checking completes, and the semantic
diagnostic preserves the loader-owned circular-dependency reason instead of
reducing it to a generic package-owner failure.

## Quantitative status

No new Node.js comparison is published by this checkpoint. The replacement
correctness gate is still open for the complete language, standard library,
all five execution tiers, and platform coverage. Startup,
throughput, p95 latency, CPU per validated response, and memory therefore remain
`unknown` for the current generation.


## 2026-10-11 source graph ownership correction

The ordinary source launcher no longer creates the syntax-only
`PackageCompilationSession` prototype. That prototype used a second parse-only
loader and caused the formal loader to parse the same reachable graph again.
The formal `VJModuleLoader` is now the sole source graph owner until a
body-complete checked package can replace it atomically. The guarded build,
full Debug test suite, semantic-pack promotion check, representative HTTP
cutover, and VJ Blog GA gate pass after this correction. This changes the
architecture and removes duplicate work; it is not a Node.js performance
claim. A fresh source-cold trace remains required before quantifying the gain.
