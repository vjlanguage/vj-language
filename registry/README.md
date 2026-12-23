# VJ package registry

The registry is a separate application and deployment from the VJ website. `api/` owns package metadata and serves the versioned read API. `web/` is a separate React, Vite and shadcn/ui catalog that reads the API from the same origin. The production database starts empty; publishing and OSS delivery are separate implementation steps.

## Local API

Set `VJ_REGISTRY_DB` to a persistent SQLite file and optionally set `VJ_REGISTRY_PORT` (default `8797`). Run `vj run registry/api/server.vj` from a VJ source checkout with the local `backendBoot` dependency available. The API binds to `127.0.0.1` for a reverse proxy.

| Endpoint | Response |
| --- | --- |
| `GET /api/health` | Service health. |
| `GET /api/v1/packages?query=&cursor=` | Up to 50 published packages in name order, plus `nextCursor`. |
| `GET /api/v1/packages/{name}` | Package summary and published versions. |
| `GET /api/v1/packages/{name}/versions/{version}` | Exact version metadata and admitted targets. |

Only published packages and versions with an admitted target appear in public reads. This slice does not expose an artifact URL or accept publication. No repository package is seeded into the database.

Run `npm ci` and `npm run build` in `web/` to produce `web/dist/`. In development, Vite proxies `/api` to the VJ process on port `8797` by default. A future reverse proxy serves `web/dist/` and forwards `/api/` to the VJ process.
