# VJ Blog

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

VJ Blog is the reference React/Vite starter backed by the component-native
`std.httpRouter` JSON API.
The maintained product has one runtime entrypoint, `api.vj`, and one frontend
entrypoint, `client/`. It does not ship a server-rendered page or admin
surface.

## Product boundary

```text
React/Vite client  -- JSON/HTTP + Bearer JWT -->  VJ HTTP API  --> SQLite/files
```

The client owns navigation, loading/error states, public presentation, and
admin editing screens. The API owns authorization, content visibility,
Markdown-to-HTML storage, and media policy. The separate migration entrypoint
owns database schema changes and first-admin provisioning.

The API provides public reads under `/api`, authentication under `/api/auth`,
and authenticated administration under `/api/v1/admin`. The React client
covers public posts/pages/search/archive views and admin login, post/page
editing, publishing, taxonomy, media, settings, and logout flows.

## Runtime layout

`VJBLOG_ROOT` is the mutable runtime root. If it is unset, the package root is
used. The migration entrypoint creates:

- `data/vjblog.db`
- `content/`
- `media/uploads/`
- `media/derived/`

Keep this state outside the source checkout in production. Runtime databases,
uploads, derived media, environment files, `node_modules`, and client build
output are excluded from release artifacts.

The target-specific application release package also contains `runtime/`, a
relocatable VJ release bundle with `bin/vj`, compiler tools, `lib/`,
`libexec/vj-linker/`, `stdlib/`, and `vendor/<target>/`. When no external
`VJ_BIN` or `VJ_ARTIFACT_ROOT` is supplied, `npm run build:api` uses only this
package-local runtime. A source checkout without a staged `runtime/` is not a
clean-machine application release package.

## Local development

Install the frontend dependencies, then build the API and start both development processes:

```bash
npm --prefix vjblog/client ci
make vjblog-dev
```

This starts the API on `http://127.0.0.1:3101`, a scheduled publish worker, and the Vite client on
`http://127.0.0.1:5173`. Open `/admin/login` on the Vite origin. Vite reloads
frontend changes and serves uploads from the development data root, which
defaults to `.tmp/vjblog-dev`. The launcher provisions a new development
database on first run. A fresh local database uses the development login
`admin` / `admin`. Restart `make vjblog-dev` after changing VJ API source.
Override `VJBLOG_PORT`, `VJBLOG_CLIENT_PORT`,
`VJBLOG_ROOT`, or `VJBLOG_API_URL` when needed.

Open `/admin/plugins` to manage the local and Alibaba Cloud OSS storage
providers. With [OSS configured](OPERATIONS.md#media-storage-plugins),
the development launcher starts the storage adapter alongside the VJ API.

`vjblog-native-full` starts the checked `.vjbuild/api` package through the
runtime's ordinary `vj run` product path and starts the React Vite client beside
it. Missing artifacts are an explicit error. No persistent compiler service or
separate prepared startup image is part of the supported launcher.

`make clean-vjblog-local` removes generated client caches while preserving the
runtime database, posts, and uploads.

To start them manually:

```bash
artifact_root="$(scripts/lib/artifacts/resolve_root.sh)"
VJ_ARTIFACT_ROOT="$artifact_root" VJBLOG_PORT=3101 \
  "$artifact_root/bin/vj" run vjblog/migrate.vj

VJ_ARTIFACT_ROOT="$artifact_root" VJBLOG_PORT=3101 \
  "$artifact_root/bin/vj" run vjblog/api.vj

cd vjblog/client
npm install
npm run dev
```

To build the API and migration artifacts once, provision the runtime, then
start the resulting native API artifact through npm:

```bash
export VJ_ARTIFACT_ROOT=/path/to/vj-artifact
npm run build:api
npm run migrate
npm start
```

For local configuration, copy `.env.example` to `.env` and set the artifact/data
paths there. The build, migrate and start scripts load that file automatically;
existing process variables override its defaults. Direct `vj run api.vj` reads
the same package file. The production template is `config/env.example`.

`npm run build:api` is the explicit correctness-first build step. It produces
checked program packages at `.vjbuild/api` and `.vjbuild/migrate`. `npm run
migrate` is the explicit control-plane step; it is safe to run before each
deployment. `npm start` runs `.vjbuild/api` through the same ordinary `vj run`
product owner and supplies `VJBLOG_PACKAGE_ROOT` so the API can resolve its
package-local VJ modules even when started from another working directory. Set
`VJBLOG_API_BINARY` to use a different durable artifact location. Keep
`.vjbuild/` and all mutable runtime state outside the published source package.

The React client sends access JWTs in an `Authorization: Bearer` header. In
the same-origin deployment, a Secure, HttpOnly refresh cookie restores the
session after reload. The reverse proxy must preserve the public Host. A
separate-origin frontend uses the bearer JSON contract with page-lifetime
tokens in its Worker. See the [authentication contract](API_CONTRACT.md#authentication-contract-apiauth).

## Production configuration

Production requires explicit EdDSA JWT keys and a bcrypt administrator password hash.
Generate the hash before migration, for example with Apache `htpasswd`:

```bash
htpasswd -nbBC 12 release-admin 'replace-with-a-long-secret' | cut -d: -f2
```

Use the resulting hash in the migration environment:

```bash
VJ_ENV=production \
VJBLOG_ROOT=/srv/vjblog \
VJBLOG_JWT_ALGORITHM=EdDSA \
VJBLOG_JWT_ACTIVE_KID=release-2026-01 \
VJBLOG_JWT_ISSUER=https://blog.example.com \
VJBLOG_JWT_AUDIENCE=vjblog-api \
VJBLOG_JWT_PRIVATE_KEY_HEX='<128-hex-character-private-key>' \
VJBLOG_JWT_PUBLIC_KEY_HEX='<64-hex-character-public-key>' \
VJBLOG_JWT_ALLOW_EPHEMERAL=false \
VJBLOG_ADMIN_USERNAME=release-admin \
VJBLOG_ADMIN_PASSWORD_HASH='<bcrypt-hash-from-htpasswd>' \
npm run migrate

VJ_ENV=production \
VJBLOG_ROOT=/srv/vjblog \
npm start
```

For a separate frontend origin, set `VITE_API_BASE_URL` at client build time
and configure the exact frontend origin in `VJBLOG_CORS_ORIGIN`. Production
state-changing admin requests require the matching HTTPS `Origin` header.

## Verification

Run each required API acceptance module before publishing:

```bash
make check-vjblog-ga MODULE=<id>
```

Focused checks include:

- `make check-vjblog-api-dependency-boundary`
- `make check-vjblog-jwt-http`
- `make check-vjblog-jwt-security`
- `make check-vjblog-jwt-migration-rehearsal`
- `make check-vjblog-npm-package`
- `make clean-vjblog-local`

The release gate must end with `vjblog GA gate: PASS`. macOS is tested on the
host; the Linux container substitute covers the Linux acceptance path.

## Documentation

- [API contract](API_CONTRACT.md)
- [Operations runbook](OPERATIONS.md)
- [Frontend architecture](FRONTEND_ARCHITECTURE.md)
- [Environment template](config/env.example)
- [SSR removal Matrix](../docs/plan/vjblog-ssr-removal-matrix-2026-08-25.md)
