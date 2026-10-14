# Structured Route Index Router

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active internal contract  
**Location:** `stdlib/express/radixRouter.vj`

## Overview

This module is the specialized routing index used by the Express work when we want deterministic matching with a compact internal state. It is not a serialized JSON blob, and it is no longer documented as a tree-shaped contract.

The design is intentionally close to Node Express philosophy:

- order matters
- routing should be unsurprising
- route precedence must be readable from the source
- public behavior matters more than internal data-structure theater

## Contract

The public tree object is a native JSON value with:

- `routes`: `[route_record]`
- `route_count`: `int`

Each stored route record keeps:

- `method`
- `path`
- `handler` as a diagnostic route label derived from the canonical direct route record
- `kind` (`static`, `param`, or `wildcard`)
- `param_name` for wildcard captures

## Matching Rules

Matching is deterministic:

1. static routes win first
2. param routes win next
3. wildcard routes win last
4. earlier registrations win ties inside the same specificity class

That precedence matches the practical expectations of Express-style routing better than a fragile tree contract would.

## API

```vj
func radixTreeNew() -> any
func radixInsert(tree: any, method: string, path: string, route_label: string) -> any
func radixSearch(tree: any, method: string, path: string) -> any
func routerToRadix(router: Router) -> any
```

## Example

```vj
import { radixTreeNew, radixInsert, radixSearch } from "stdlib/express/radixRouter";

let tree = radixTreeNew();
tree = radixInsert(tree, "GET", "/users", "GET /users");
tree = radixInsert(tree, "GET", "/users/:id", "GET /users/:id");
tree = radixInsert(tree, "GET", "/files/*path", "GET /files/*path");

let result = radixSearch(tree, "GET", "/users/42");
```

## Why This Shape

The old tree-shaped contract was too easy to destabilize through import and reconstruction boundaries. A structured route index gives us:

- predictable state
- simpler inspection
- stable import behavior
- a clearer path to product-grade routing semantics

## Relationship To The Rest Of Express

- Canonical request dispatch still lives in `stdlib/express/router.vj`
- Mounting, middleware, and error flow still live in the main router/app pipeline
- This module is a specialized route index for the Express subsystem, not the public onboarding surface
- `radixInsert(...)` labels are route-index diagnostics, not a string-handler registration API
