# VJ Express Examples

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Working examples demonstrating the VJ Express web framework.

Stage 9C commercial readiness defines the GA candidate API in [../../docs/express/vj-express-framework.md](../../docs/express/vj-express-framework.md). Examples in this directory stay on the product-facing Express surface unless explicitly marked as a benchmark or focused probe.

## Example Tiers

| Tier | Files | Notes |
| --- | --- | --- |
| GA onboarding examples | `hello.vj`, `restApi.vj`, `staticServer.vj`, `middleware.vj`, `routeMiddlewareTutorial.vj`, `bodyParserExample.vj`, `todoApi.vj`, `negativePathExample.vj`, `mountedRouterApp.vj`, `healthReadiness.vj` | Preferred public entrypoints. These use the canonical public `express/...` modules, with `express/mod` for app/router composition where it owns that flow; request, response, middleware, route-builder, and lifecycle helpers come from their documented owning public modules. The `examples/express/*.vj` onboarding file set is camelCase-first for handler/helper names. |
| Diagnostic examples | `lifecycleDiagnostics.vj` | Operational diagnostics for startup/routing lifecycle without legacy compatibility assumptions. |
| Perf-lab / benchmark examples | `benchRadixRouter.vj`, `benchKeepalive.vj`, `measureG2Keepalive.vj` | Used for measurement evidence. Do not treat these as default framework API examples. |
| Experimental feature probes | `testRadixRouter.vj`, `testRadixConversion.vj`, `testRadixSimple.vj`, `testHttpsSimple.vj`, `testKeepalive.vj`, `testPrintln.vj` | Useful for focused validation, but not public onboarding material. |

## Examples

### [hello.vj](hello.vj) - Hello World

Minimal Express server demonstrating basic routing.

```bash
vj run examples/express/hello.vj
```

**Routes:**
- `GET /` - Home page
- `GET /hello` - JSON greeting
- `GET /about` - About page

### [restApi.vj](restApi.vj) - REST API

Complete CRUD API example with CORS support.

```bash
vj run examples/express/restApi.vj
```

**Routes:**
- `GET    /api/users`     - List all users
- `GET    /api/users/:id` - Get user by ID
- `POST   /api/users`     - Create new user
- `PUT    /api/users/:id` - Update user
- `DELETE /api/users/:id` - Delete user

### [staticServer.vj](staticServer.vj) - Static File Server

Serves static files from a `public` directory.

```bash
mkdir -p public
echo '<html><body><h1>Hello!</h1></body></html>' > public/index.html
vj run examples/express/staticServer.vj
```

**Features:**
- MIME type detection
- Cache headers
- Index file fallback
- 404 handling

### [middleware.vj](middleware.vj) - Custom Middleware

Demonstrates middleware patterns: timing, auth, rate limiting.

```bash
vj run examples/express/middleware.vj
```

**Routes:**
- `GET /` - Public page
- `GET /api/public` - Public API
- `GET /api/protected` - Requires auth
- `GET /api/profile` - User profile (requires auth)

**Test with:**
```bash
curl http://localhost:3000/api/protected  # 401
curl -H "Authorization: Bearer secret123" http://localhost:3000/api/protected  # 200
```

### [routeMiddlewareTutorial.vj](routeMiddlewareTutorial.vj) - Route / Middleware / Request / Response Tutorial

Shows the current camelCase API names in one compact walkthrough: `createApp(...)`, `getRoute(...)`, `useMiddleware(...)`, `getHeader(...)`, `getParam(...)`, `getQuery(...)`, `sendText(...)`, `sendJson(...)`, `setStatus(...)`, and `listen(...)`.

```bash
vj run examples/express/routeMiddlewareTutorial.vj
```

**Routes:**
- `GET /` - Plain text home page
- `GET /api/users/:id` - Protected user route with request parameter and query access
- `GET /api/status` - JSON status endpoint

**Middleware:**
- `useMiddleware(app, "/api", requireDemoToken)` - Simple auth gate for the `/api` routes

### [bodyParserExample.vj](bodyParserExample.vj) - Canonical Body Parsing Middleware

Shows canonical middleware entrypoints from `express/middleware` for request body parsing, while route registration, request inspection, JSON response helpers, and server startup stay on their owning `express/appRoutes`, `express/request`, `express/response`, and `express/appServer` modules.

```bash
vj run examples/express/bodyParserExample.vj
```

**Routes:**
- `POST /api/json` - JSON body via `jsonBodyParser`
- `POST /api/form` - URL-encoded body via `urlencodedBodyParser`
- `POST /api/text` - text/plain via `textBodyParser`
- `POST /api/raw` - application/octet-stream via `rawBodyParser`

```bash
curl -X POST -H "Content-Type: application/json" -d '{"name":"Alice"}' http://localhost:3000/api/json
curl -X POST -H "Content-Type: application/x-www-form-urlencoded" --data "name=Alice&status=active" http://localhost:3000/api/form
curl -X POST -H "Content-Type: text/plain" -d 'ping=42' http://localhost:3000/api/text
curl -X POST -H "Content-Type: application/octet-stream" --data-binary 'raw payload' http://localhost:3000/api/raw
```

### [mountedRouterApp.vj](mountedRouterApp.vj) - Mounted Router Mini-App

Mounted-router candidate using `appUseRouter(...)`, router-scoped middleware, param handlers, and router-local error middleware.

```bash
vj run examples/express/mountedRouterApp.vj
```

Regression-covered by `tests/express/testMountedRouterExample.vj`.

**Routes:**
- `GET /health` - App-level health endpoint
- `GET /api/posts/:slug` - Mounted router endpoint with scoped middleware and param handling

### [healthReadiness.vj](healthReadiness.vj) - Health/Readiness Ops

Operational endpoints for service launch/rollout checks.

```bash
vj run examples/express/healthReadiness.vj
```

**Routes:**
- `GET  /health` - Liveness
- `GET  /ready` - Readiness (`200` ready / `503` draining)
- `POST /ready?state=drain` - Mark service draining
- `POST /ready?state=recover` - Mark service ready

```bash
curl -i http://localhost:3001/health
curl -i http://localhost:3001/ready
curl -i -X POST "http://localhost:3001/ready?state=drain"
curl -i -X POST "http://localhost:3001/ready?state=recover"
```

### [lifecycleDiagnostics.vj](lifecycleDiagnostics.vj) - Lifecycle Diagnostics

Non-production-oriented diagnostics for startup/runtime observability.

```bash
vj run examples/express/lifecycleDiagnostics.vj
```

This example demonstrates:

- startServer success/failure path with clear error-message visibility
- explicit port-conflict failure capture via `ServerHandle.errorMessage`
- explicit poll/stop lifecycle flow for non-blocking hosts
- a hard stop hint back to the canonical `run(...)` pattern

### [todoApi.vj](todoApi.vj) - Complete TODO API

Full-featured TODO API with in-memory storage.

```bash
vj run examples/express/todoApi.vj
```

Regression-covered by `tests/express/testTodoApiExample.vj`, which keeps the CRUD flow and route ownership aligned with the current GA example surface.

**Routes:**
- `GET    /api/todos`           - List all todos
- `GET    /api/todos?status=X`  - Filter (pending/completed)
- `GET    /api/todos/:id`       - Get todo
- `POST   /api/todos`           - Create todo
- `PUT    /api/todos/:id`       - Update todo
- `PUT    /api/todos/:id/toggle` - Toggle completion
- `DELETE /api/todos/:id`       - Delete todo

### [negativePathExample.vj](negativePathExample.vj) - Negative Path HTTP Example

Shows the product-facing failure contract on GA APIs: `404` for missing resources, `405` for method mismatch, `400` for validation errors, and `500` for unexpected server errors.

```bash
vj run examples/express/negativePathExample.vj
```

Regression-covered by `tests/express/testNegativePathHttpContract.vj`, which keeps the negative-path wire behavior aligned with the public example surface.

**Try:**

```bash
curl -i http://localhost:3004/api/users/99
curl -i -X POST http://localhost:3004/docs
curl -i -X POST -H "Content-Type: application/json" -d '{}' http://localhost:3004/api/users
curl -i http://localhost:3004/boom
```

**Example requests:**

```bash
# List todos
curl http://localhost:3000/api/todos

# Get todo by ID
curl http://localhost:3000/api/todos/1

# Create todo
curl -X POST -H "Content-Type: application/json" \
     -d '{"title":"Ship Stage 9C"}' http://localhost:3000/api/todos

# Update todo
curl -X PUT -H "Content-Type: application/json" \
     -d '{"title":"Ship Stage 9C", "completed":true}' http://localhost:3000/api/todos/1

# Delete todo
curl -X DELETE http://localhost:3000/api/todos/1
```

## Dispatch Pattern

The commercial GA target is direct function-handler registration through `express/mod`, for example `getRoute(app, "/", handleHome)` followed by `listen(app, 3000)`.

`hello.vj`, `restApi.vj`, `staticServer.vj`, `middleware.vj`, `todoApi.vj`, `negativePathExample.vj`, `mountedRouterApp.vj`, and `healthReadiness.vj` now reflect that preferred onboarding shape.

### Direct Handler Examples

Public onboarding examples should only show the direct-function shape. Keep the same route path and HTTP method shape, but register a real function value instead of a string name.

```vj
func handleUser(req: Request, res: Response) -> void {
    // ...
}

app = getRoute(app, "/users/:id", handleUser);
```

If the old example depended on a named param handler, move that logic into a real function and register it on `express/router` explicitly.

### Run and stop a service

For simple local development, examples use non-blocking `listen(app, port)` and stop with `Ctrl+C`.

For explicit lifecycle control in service process management:

```vj
import { isServerRunning, pollServer, startServer, stopServer } from "express/appServer";

let server = startServer(app, 3000);
while isServerRunning(server) {
    let _ = pollServer(server, 100);
    if shouldStopNow() {
        break;
    }
}
let _ = stopServer(server);
```

```vj
// 1. Register routes with direct handlers
app = getRoute(app, "/", handleHome);

// 2. Start the server handle
listen(app, 3000);
```

## See Also

- [stdlib/express/README.md](../../stdlib/express/README.md) - Full API documentation
- [examples/demos/expressDemo.vj](../demos/expressDemo.vj) - Original demo kept on the below-GA public demo lane, not a preferred GA onboarding entrypoint
- [docs/express/express-operations-checklist.md](../../docs/express/express-operations-checklist.md) - Stage 9C operations checklist and deployment runbook template
