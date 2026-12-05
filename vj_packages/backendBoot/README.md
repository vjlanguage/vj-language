# Backend boot

Backend boot is an independently consumable VJ source package for backend server applications. Version 0.1.0 is a prototype. It supplies an application, mountable routers, middleware, and typed resource scopes.

An application creates its routers in modules and mounts them at its entrypoint. Router registration methods return the updated router value, so registration can be chained. Import `Router` with the factory functions when using methods across a module boundary.

```vj
import { createApp, createRouter, Router, RouteHandler } from "backendBoot"

export func application(handler: RouteHandler) -> Router {
    let api = createRouter().get("/health", handler)
    return createApp().mount("/api", api)
}
```

The server entrypoint awaits `app.listen(3000)`. The example under `examples/serverApp` separates the application, listener, and health router into individual modules. Its manifest declares the package dependency. A consumer can install the source package payload and point that dependency to its installed location.

`get`, `post`, `put`, `patch`, `head`, and `options` register routes. `route("DELETE", path, handler)` registers DELETE. `mount(prefix, router)` mounts a child router. `useMiddleware(wrapper)` registers middleware for subsequent routes and mounts. VJ reserves `use` and `delete` as keywords, so the package uses the explicit names above. Application structure follows Express's application and router composition model.

`RouteMiddleware` receives a typed route continuation. Request and path parameters are owned by the current invocation. A continuation admits one downstream call. Repeated invocation returns a 500 JSON error before another downstream operation can start. Middleware is registered outermost first. Each route captures the middleware registered before that route. Mounted groups preserve their own middleware and inherit the mounting application's wrappers.

Import `backendBoot/plugins` for `Plugin<T>` and `withPlugin`. A plugin supplies typed acquisition and cleanup functions. Nest `withPlugin` calls in dependency order. A successful acquisition registers cleanup before invoking its consumer. Each start function owns partial acquisitions until it returns its capability. The application passes capabilities directly to route constructors.

The service task owns the listener lifetime. `listen` binds all local interfaces and allows a 1 MiB request body. The present prototype relies on runtime shutdown behavior and does not expose a programmatic readiness or stop handle. These lifecycle API and configuration details remain release design gates.

Run the package consumer and extracted-payload checks with an isolated output directory.

```sh
python3 vj_packages/backendBoot/tests/check_http.py "$vj" --evidence "$output"
python3 vj_packages/backendBoot/tests/check_payload.py "$vj" --evidence "$payload_output"
python3 vj_packages/backendBoot/tests/check_startup.py "$vj" --evidence "$failure_output"
```

The TCP consumer uses an independently declared SQLite plugin. It exercises public and protected routers, nested middleware order, path parameters, short circuits, repeated continuations, asynchronous failures, and persisted writes. The startup check requires the original failure and one cleanup. The payload check archives only the package manifest and source modules, extracts them outside the repository, and runs the consumer with declared dependencies.

The commercial design and acceptance plan is at `docs/design/vj-backend-boot-framework-proposal.md` in the repository. A production release requires the recorded lifecycle and target gates.
