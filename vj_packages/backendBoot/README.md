# Backend boot

Backend boot is an experimental VJ source package for backend server applications. It follows Express's ordered middleware and mountable router model. It requires a VJ compiler and runtime with public `std.http.Server`, nullable records, Task rejection handling, joined asynchronous cleanup, live HTTP response handles, std.compression/std.encoding, and SHA1 entity-tag primitives.

The maintained Node host adapter in `node/index.cjs` loads VJ source or a compiled VJP. After loading, call `host.createApplication(factoryFunctionName)` with an exported VJ factory returning `NodeApplicationHandlers`; it creates a callable app with stable lazy `app.router`. The adapter resolves `router` from the consuming Node application's module tree and uses its public `Router().route(path)` API to expose real `Route` and `Layer` objects through `req.route`; when app middleware composition is used, that Router owns the ordered Node middleware stack after the VJ app handler. The adapter also resolves `finalhandler` for the default Node completion path. Install the versions used by the consumer's Express application (Router 2.3.0 and finalhandler 2.1.1 for the compatibility qualification). `app.use()` accepts path, array, variadic middleware, and same-host VJ child apps; Express-only request/response prototype methods and consumer Express child-app mount inheritance are not provided. The Node package also exports a zero-argument application factory, `Router` and `Route`. Mount a loaded VJ application anywhere in the Node routing stack.

```js
const backendBoot = require('backendboot')
const app = backendBoot()
const host = backendBoot.load(addonPath, artifactPath, producerPath)
app.use('/api', host.createApplication('application'))
app.get('/health', (req, res) => res.end('ok'))
const server = app.listen(3000)
server.once('close', () => host.close())
```

Create an app without opening a listener. Compose routers in modules, then let a separate server entrypoint own listening and resources.

```vj
import { createApp, createRouter, Context, Next, Outcome, Response, Router } from "backendBoot"

async func health(_context: Context, _next: Next) -> Outcome {
    return Outcome::Respond(Response {
        status: 200, body: "ok", headers: [],
        bodyBytes: null,
        filePath: "", removeFileAfterOpen: false,
    })
}

export func application() -> Router {
    let api = createRouter().get("/health", health)
    return createApp().mount("/api", api)
}
```

A standalone VJ entrypoint can return after starting the listener. The native HTTP loop owns its lifetime. No Node process or adapter is required.

```vj
import io from "std.io"
import { application } from "./app"

func main() -> void {
    let app = application()
    let server = app.listen(3000)
    server.once("listening", () => { io.print("ready") })
    server.setKeepAliveTimeout(5000)
}
```

The port overloads return a Server immediately. Use `await server.ready()` for a bound address or to catch a bind failure. Existing `await app.listen(port)` calls use the same readiness operation. A resource-owning async scope should await `server.closed()` before releasing its resources. The configuration form `app.listen(config)` also returns a Server immediately. Use `app.listenOn(config)` when a Task is required. The example under `examples/serverApp` separates the application, server, and health router.

`on` and `once` support zero-argument notifications and typed callbacks. Connection and timeout listeners receive a `ServerSocket` with a stable listener-local `id`, endpoint addresses, byte counters and timeout state. Use `pause()` and `resume()` to control input. The socket emits `data` as `Bytes`. Its `timeout` is null until configured. An explicit `setTimeout(0)` disables the timer and reports zero. A peer reset emits `error` with `ECONNRESET` followed by `close(true)`. When `write()` returns false under backpressure, wait for `drain` before writing more. Use `end()` for a half-close, `destroySoon()` to close after flushing, `destroy()` to disconnect or `resetAndDestroy()` for a TCP reset. Request listeners receive `Request` and `ResponseHandle`. Error listeners receive `ServerError` with code, message, address, port and syscall. A final `func(ServerError?) -> void` callback on port-based listen receives null on success or the bind error.

Use `typedListeners(name)` and `rawTypedListeners(name)` to inspect callbacks with different argument types. Removing the built-in `request` listener lets a replacement handler own the response. Removing the server's `connection` listener or the socket's `data` listeners detaches HTTP parsing. A replacement socket data listener receives raw bytes. Exceeding the listener limit writes a `MaxListenersExceededWarning` to stderr. Set the limit to zero to disable this warning.

Read `server.listening` and assign millisecond values to `server.timeout`, `server.headersTimeout`, `server.requestTimeout`, `server.keepAliveTimeout`, `server.keepAliveTimeoutBuffer` and `server.connectionsCheckingInterval`. A timeout listener takes responsibility for the socket. Use `closeIdleConnections()` to retire idle keep-alive connections, or `closeAllConnections()` to terminate active connections too. Both leave the listener open. Use `server.close(callback)` for callback shutdown or `await server.close()` to wait for shutdown. Both forms return a server sharing the same state. Use `await server.closed()` for the shutdown result.

Router copies share registration identity. Registering a child route after mounting the child remains visible. `route(path)` creates a shared Route at the current stack position. Later `.get(handler)` or `.post(handler)` calls add handlers without moving it.

| API | Behavior |
| --- | --- |
| `get`, `post`, `put`, `patch`, `head`, `options`, `all` | Register endpoint middleware in order; named HTTP verbs accept variadic callbacks, recursively nested arrays, routers, and typed mixed groups |
| `on(method, path, handler)` | Register another HTTP method, including DELETE; `on` accepts variadic callbacks, recursively nested arrays, routers, and typed mixed groups |
| `route(path)` | Create a Route with its own method-handler sequence |
| `useMiddleware(handler)` | Register prefix middleware at `/` |
| `at(path, handler)` | Register middleware at a path prefix; `use` and `at` accept variadic callbacks, recursively nested arrays, child routers, and typed mixed groups |
| `useError(handler)`, `atError(path, handler)` | Register typed error middleware |
| `mount(path, child)` | Mount a Router or Application scope |
| `routePath`, `onPath`, `atPath`, `mountPath(path, child)` | Register or mount a `Path` with patterns, regular expressions, or ordered alternatives |
| `mountPath()`, `mountTarget()` | Read all mounted patterns as a `Path` or the most recent mount target |
| `onGroup`, `atGroup` | Register ordered callbacks, mounts, and nested `HandlerGroup` values; `use` and route registration accept typed middleware/router sequences and callback arrays followed by a child router |
| `param(name, handler)`, `params(names, handler)` | Register callbacks for named captures |
| `withErrorResponseMetadata(context, metadata)` | Project typed statusCode, headers, and development stack data into the final error response |
| `named(name)`, `set(name, value)`, `setting(name)` | Configure identity and string settings; setValue/settingValue support typed JSON settings |
| `response(context)` | Build buffered or live responses; live `write()` returns a writable boolean, and `await waitForDrain()` waits for the next writable event after `false`; `set`, `header`, and `append` accept typed string arrays |
| `RequestView.accepts*()` | Accept one string candidate, a candidate array, multiple positional candidates, or no arguments for the ordered accepted list; non-string dynamic positional values enter the error path |
| `handle(request)` | Dispatch without opening a socket |
| `listenOn(config)`, `listen(port)`, `listen(port, host)` | `listen` returns Server immediately. `listenOn` resolves after binding. |

VJ reserves `use` and `delete`, so the package uses the names above. `createApp` and `createRouter` return the same Router composition handle. An application factory marks an application scope. An ordinary Router does not create an application scope. Direct App-to-App mounts establish child identity and custom-setting fallback, then restore the parent on continuation. An App passed through an ordinary Router follows Express middleware behavior: it does not receive the App-to-App settings hook, and subsequent handlers retain the child application identity.

Middleware has type `func(Context, Next) -> Task<Outcome>`. Context contains the current request, base URL, original URL, parameters, application handle, and the current `errorCause`. `parameter(context.parameters, name)` reads a scalar capture. `parameterValue` returns `ParameterLookup::Found` with a `ParameterValue::Scalar`, `Segments`, or `Utf16` payload, or `Missing` for an absent capture.

`use`, `at`, `on`, `route`, and named HTTP methods flatten nested callback arrays in order. Each valid callback or mount is registered as it is visited. If a later value is invalid, earlier registrations remain in place. Empty or invalid callback lists throw the exported `TypeError { name, message }`; this catchable VJ value matches Express's error name and message, but is not a native JavaScript Error object.

Use `request(context).query()` from `backendBoot/contextRequest` to read the parsed query as a `JsonValue`. Set `"query parser"` to `"extended"` to parse nested bracket notation. Register `queryParserValueWith(func(string) -> JsonValue)` to parse the raw query text into a JSON object, array, scalar, or null. With this callback, `queryPairs()` still reads the raw text as decoded name/value pairs. Use `queryParserWith(func(string) -> [QueryParameter])` when both methods should read the callback's ordered pairs.

A handler returns `Outcome::Respond(response)` to finish. It can call Next with one of these actions:

- `Action::Continue(context)` continues from the current position.
- `Action::SkipRoute(context)` skips the remaining handlers of the current Route.
- `Action::ExitRouter(context)` exits to the mounting Router.
- `Action::Fail(error, context)` forwards a typed `FrameworkError` to later error middleware.

Each continuation admits one downstream call. A second call fails before another downstream effect. The first call's completed writes remain committed. Error middleware can respond, propagate a failure, or recover with Continue.

Throws and rejected Tasks enter the same ordered error handlers as `Action::Fail`. A rejection from an error handler replaces the pending failure and proceeds to the next eligible handler. A rejection after `await next(...)` continues from the current dispatcher position. After `SkipRoute` or `ExitRouter`, a later rejection can reach error handlers that the originating dispatcher had yet to visit, with the request context visible where the continuation last ran. `Outcome::Respond(Response)` supplies an explicit buffered response descriptor. It is sent after middleware and cleanup settle, and an uncommitted descriptor can still be replaced. The `backendBoot/response` terminal helpers commit a live response immediately; a later failure closes that connection instead of replacing its body.

Rejected string reasons `"route"` and `"router"` act as `SkipRoute` and `ExitRouter`. A rejection with `false`, zero, `NaN`, an empty string, or `null` enters error dispatch with the message `Rejected promise` and retains its original value in `Context.errorCause`.

`Context.errorCause` is `None` during normal dispatch, `Explicit` for an `Action::Fail` or path-matching failure, `Thrown(error)` for a thrown `FrameworkError`, and `Original(value)` for other rejection values, including native diagnostics. Forwarding the same `FrameworkError` keeps its cause. Recovery clears the cause. An unhandled typed error uses its status and message. An unhandled `Original` can project integer `status` or `statusCode`, headers, and a string `stack` from a JSON-serializable VJ record; headers apply only with a valid error status. Without one, finalhandler falls back to the staged response status or 500. Development responses render the stack or supported scalar rejection value, while production responses use the status phrase.

Router mounts trim and restore the path and base URL. `originalUrl` keeps the original query. `createRouterWithOptions` and `createAppWithOptions` accept `RouterOptions` with `caseSensitive`, `strict`, and `mergeParams`. Defaults are false. Child parameters override parent parameters when merging is enabled.

String paths use Express 5 patterns, including named and quoted parameters, named wildcards such as `/*parts`, optional brace groups, and escaped literals. `Path::Alternatives` tries its members in registration order. `Path::Regex` accepts expressions from `std.regexp.compile` and exposes named and positional captures. Invalid patterns raise registration errors. Method mismatch falls through to 404. HEAD falls back to GET per Route. Automatic OPTIONS advertises matching methods when no handler responds.

`backendBoot` accepts Node-style printable origin-form targets; the ordinary `std.http` listener retains strict target validation. Use `handle(request)` to dispatch a constructed request directly. The conformance comparison records router behavior and TCP target admission separately.

Import `Plugin<T>` and `withPlugin` from `backendBoot/plugins`. Nest scopes in dependency order and pass acquired capabilities to route constructors. Each start function owns partial acquisitions until it returns. Successful scopes release in reverse order after their consumer settles.

The public Server API separates listener acquisition from service lifetime. `listening()` reports whether the listener is open, and `address()` returns the actual bound IP address, address family (`IPv4` or `IPv6`), and assigned TCP port while listening. `close()` stops admission and drains accepted requests. `closeWithin(milliseconds)` adds a deadline; `closed()` observes completion without initiating shutdown. Shutdown returns `Drained` or `DeadlineExceeded` after request cleanup. Closing one listener preserves siblings and the application entrypoint.

Process-signal drain and client-disconnect cancellation are runtime scheduler outcomes. Request cleanup settles before the runtime releases the request.

The [HTTP application API guide](../../docs/design/vj-backend-boot-express-api.md)
covers request/response helpers, body parsers, files, views, application settings,
and live response commitment. The [Express API inventory](../../docs/design/vj-express-api-parity.md)
records the remaining behavior gaps and qualification boundaries.

Run these gates with the selected compiler and fresh evidence directories. Point `express_reference` at the Node package directory containing Express 5.3.0, Router 2.3.0, and path-to-regexp 8.4.2.

```sh
node vj_packages/backendBoot/tests/routingReference.cjs "$express_reference" "$output/expressRouting.json"
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --entry vj_packages/backendBoot/tests/routingService.vj --oracle "$output/expressRouting.json" --evidence "$output/ordered"
python3 vj_packages/backendBoot/tests/check_ordered.py "$vj" --entry vj_packages/backendBoot/tests/routingService.vj --oracle "$output/expressRouting.json" --program --evidence "$output/orderedProgram"
node vj_packages/backendBoot/tests/errorReference.cjs "$express_reference" "$output/expressErrors.json"
python3 vj_packages/backendBoot/tests/check_errors.py "$vj" --oracle "$output/expressErrors.json" --evidence "$output/errors"
python3 vj_packages/backendBoot/tests/check_errors.py "$vj" --oracle "$output/expressErrors.json" --program --evidence "$output/errorsProgram"
python3 vj_packages/backendBoot/tests/check_http.py "$vj" --evidence "$output/http"
python3 vj_packages/backendBoot/tests/check_startup.py "$vj" --evidence "$output/startup"
python3 vj_packages/backendBoot/tests/check_lifecycle.py "$vj" --evidence "$output/lifecycle"
python3 vj_packages/backendBoot/tests/check_payload.py "$vj" --evidence "$output/payload"
```

The payload gate archives only `vj.json` and `src`, extracts outside the repository, and runs a consumer with separately declared storage. HTTP, startup, lifecycle, ordered routing, and error dispatch gates run in source and checked-program modes on native ARM64 macOS, ReleaseFast with LLVM. Public Server lifecycle gates cover 1–4 execution workers and the default reactor in both modes. See the [application and Server contract](../../docs/design/vj-backend-boot-public-server-contract.md) and [design and acceptance plan](../../docs/design/vj-backend-boot-framework-proposal.md).
