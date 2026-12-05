# Backend boot

Backend boot is an experimental VJ source package for backend server applications. It follows Express's ordered middleware and mountable router model. Version 0.1.0 is not a commercial release. It requires compiler/runtime capabilities from VJ commit `77acbb6c`, including public `std.http.Server`, nullable records and joined asynchronous cleanup.

Create an app without opening a listener. Compose routers in modules, then let a separate server entrypoint own listening and resources.

```vj
import { createApp, createRouter, Context, Next, Outcome, Response, Router } from "backendBoot"

async func health(_context: Context, _next: Next) -> Outcome {
    return Outcome::Respond(Response {
        status: 200, body: "ok", headers: [],
        filePath: "", removeFileAfterOpen: false,
    })
}

export func application() -> Router {
    let api = createRouter().get("/health", health)
    return createApp().mount("/api", api)
}
```

The server entrypoint acquires a Server with `let server = await app.listen(3000)` and keeps application resources alive with `let _ = await server.closed()`. Use `listenOn(ServerConfig)` to select the bind address and body limit. The example under `examples/serverApp` separates the application, server, and health router.

Router copies share registration identity. Registering a child route after mounting the child remains visible. `route(path)` creates a shared Route at the current stack position. Later `.get(handler)` or `.post(handler)` calls add handlers without moving it.

| API | Behavior |
| --- | --- |
| `get`, `post`, `put`, `patch`, `head`, `options`, `all` | Register endpoint middleware in order |
| `on(method, path, handler)` | Register another HTTP method, including DELETE |
| `route(path)` | Create a Route with its own method-handler sequence |
| `useMiddleware(handler)` | Register prefix middleware at `/` |
| `at(path, handler)` | Register middleware at a path prefix |
| `useError(handler)`, `atError(path, handler)` | Register typed error middleware |
| `mount(path, child)` | Mount a Router or Application scope |
| `named(name)`, `set(name, value)`, `setting(name)` | Configure application identity and custom string settings |
| `handle(request)` | Dispatch without opening a socket |
| `listenOn(config)`, `listen(port)` | Acquire a bound Server |

VJ reserves `use` and `delete`, so the package uses the names above. `createApp` and `createRouter` return the same Router composition handle. An application factory marks an application scope. An ordinary Router does not create an application scope. Direct App-to-App mounts establish child identity and custom-setting fallback, then restore the parent on continuation. An App passed through an ordinary Router follows Express middleware behavior: it does not receive the App-to-App settings hook, and subsequent handlers retain the child application identity.

Middleware has type `func(Context, Next) -> Task<Outcome>`. Context contains the current request, base URL, original URL, parameters, and application handle. Parameters are available through `parameter(context.parameters, name)`.

A handler returns `Outcome::Respond(response)` to finish. It can call Next with one of these actions:

- `Action::Continue(context)` continues from the current position.
- `Action::SkipRoute(context)` skips the remaining handlers of the current Route.
- `Action::ExitRouter(context)` exits to the mounting Router.
- `Action::Fail(error, context)` forwards a typed `FrameworkError` to later error middleware.

Each continuation admits one downstream call. A second call fails before another downstream effect. The first call's completed writes remain committed. Error middleware can respond, propagate a failure, or recover with Continue.

Router mounts trim and restore the path and base URL. `originalUrl` keeps the original query. `createRouterWithOptions` and `createAppWithOptions` accept `RouterOptions` with `caseSensitive`, `strict`, and `mergeParams`. Defaults are false. Child parameters override parent parameters when merging is enabled.

The candidate matcher supports literal paths and whole-segment `:name` parameters with decoding. It rejects unsupported path syntax during registration. Complete Express 5 wildcard, optional-brace, alternative-path, and regular-expression support remains a conformance gate. Method mismatch falls through to 404. HEAD falls back to GET per Route. Automatic OPTIONS advertises matching methods when no handler responds.

Import `Plugin<T>` and `withPlugin` from `backendBoot/plugins`. Nest scopes in dependency order and pass acquired capabilities to route constructors. Each start function owns partial acquisitions until it returns. Successful scopes release in reverse order after their consumer settles.

The public Server API separates listener acquisition from service lifetime. `address()` exposes the bound endpoint while listening. `close()` stops admission and drains accepted requests. `closeWithin(milliseconds)` adds a deadline; `closed()` observes completion without initiating shutdown. Shutdown returns `Drained` or `DeadlineExceeded` after request cleanup. Closing one listener preserves siblings and the application entrypoint.

Process-signal drain and client-disconnect cancellation belong to the runtime. Unexpected failed Tasks produce transport-level 500 responses; automatic forwarding into package error middleware requires runtime support. Explicit typed failures use the package's error pipeline.

Run these gates with the selected compiler and fresh evidence directories:

```sh
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --evidence "$output/ordered"
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --program --evidence "$output/orderedProgram"
python3 vj_packages/backendBoot/tests/check_http.py "$vj" --evidence "$output/http"
python3 vj_packages/backendBoot/tests/check_startup.py "$vj" --evidence "$output/startup"
python3 vj_packages/backendBoot/tests/check_lifecycle.py "$vj" --evidence "$output/lifecycle"
python3 vj_packages/backendBoot/tests/check_payload.py "$vj" --evidence "$output/payload"
```

The payload gate archives only `vj.json` and `src`, extracts outside the repository, and runs a consumer with separately declared storage. HTTP, startup, lifecycle and ordered routing gates pass in source and checked-program modes on native ARM64 macOS, ReleaseFast with LLVM. Public Server lifecycle gates pass with 1–4 execution workers and the default reactor in both modes. Extracted source payload consumption also passes. Full Express conformance, other targets and public registry publication remain release gates. See the [application and Server contract](../../docs/design/vj-backend-boot-public-server-contract.md) and [design and acceptance plan](../../docs/design/vj-backend-boot-framework-proposal.md).
