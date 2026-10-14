# VJ Express Operations Checklist (Stage 9C)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Use this when preparing a Stage 9C-ready Express service for launch or handover.

## 1) Runtime lifecycle readiness

- [x] App startup path is operational.
  - Use `startServer(app, port)` or `run(app, port)`.
- [x] Startup errors are diagnosable.
  - On `startServer()` failure, check `ServerHandle.running == false` and `ServerHandle.error_message`.
- [x] Explicit stop path is available.
  - Use `stopServer(server)` and ensure service exit is observable.
- [x] Blocking loop path is intentionally selected.
  - `run(app, port)` for dev scripts.

## 2) Liveness and readiness

- [x] Liveness probe available (example): `GET /health`.
- [x] Readiness probe available (example): `GET /ready`.
- [x] Readiness can be toggled for rollout drain/recover.
  - Example: `POST /ready?state=drain` and `...state=recover`.

## 3) Operations and deployment controls

- [ ] Reverse proxy selected and validated.
  - Nginx/Caddy/Envoy with health probe routes and sane timeouts.
- [ ] TLS strategy is externalized.
  - TLS termination at proxy; application behind proxy.
- [ ] Process supervision configured.
  - `systemd`/`runit`/supervisor with restart policy and probe checks.
- [ ] Graceful restart workflow documented and practiced.
  - Readiness drain -> wait -> stopServer/process stop.

## 4) Logging and diagnostics

- [x] Access logs and request-id policy are configured according to env.
  - Request IDs are resolved through `express/request::getRequestId(req)`, which prefers `X-Request-Id`, then `X-Correlation-Id`, then the transport identity fallback.
- [ ] Incident checklist recorded when requests fail at startup/routing/runtime.

## 5) Evidence to keep with release notes

- [x] Diagnostics example:
[  - examples/express/lifecycleDiagnostics.vj](../../examples/express/lifecycleDiagnostics.vj)
- [ ] Deployment runbook (proxy + systemd profile + rollout sequence) attached.

## 6) Production Checklist

Use this checklist for customer handoff, release prep, or deployment reviews.

- [ ] Environment policy is recorded.
  - `VJ_ENV` behavior is documented for development, production, and test modes.
  - App-level overrides such as `setProduction(...)`, `setDevelopment(...)`, and `setTest(...)` are the supported source of truth.
- [ ] Logs policy is recorded.
  - `enableLogger(app)` opts into access logs; a default app stays quiet.
  - Development logs the timestamped access line with method, path, status, request id, and elapsed milliseconds.
  - Production logs the same access line with `latency=` and no extra debug chatter.
  - Request IDs are sourced from `express/request::getRequestId(req)` so proxy-injected IDs show up consistently in the access log.
- [ ] Error policy is recorded.
  - Startup failures are checked through `ServerHandle.running` and `ServerHandle.error_message`.
  - Request failures use the typed Express error lane and `formatError(app, err)` for environment-aware output.
- [ ] Limits policy is recorded.
  - `VJ_MEMORY_LIMIT_MB` is the process memory cap.
  - Route and middleware rate-limiting policy is documented where needed.
  - Any deployment-layer request/body size limits are documented next to the app or proxy config that enforces them.
- [ ] Security headers are enabled where the app is browser-facing.
  - `enableSecurityHeaders(app)` and `setContentSecurityPolicy(app, policy)` are the supported app-level hooks.
- [ ] Compression policy is explicit.
  - `enableGzip(app, level)` and `sendGzipResponse(...)` remain opt-in helpers.
  - Transparent compression is not assumed by default.
- [ ] TLS strategy is documented.
  - TLS termination is defined explicitly, whether at the proxy or through the runtime TLS entrypoint.
  - The deployment record names the certificate and proxy ownership boundary.
- [ ] Process supervision is documented.
  - `startServer(app, port)` / `stopServer(server)` are paired with `systemd`, `runit`, or equivalent supervision.
  - Restart, probe, and graceful-shutdown behavior are written down.

## Notes

This checklist is deliberately scoped to the current Stage 9C boundary:
- lifecycle is explicit at Express/appServer layer
- no framework-level workaround is used for startup, stop, or request lifecycle reporting
