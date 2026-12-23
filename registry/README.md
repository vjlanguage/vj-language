# VJ package registry

The registry is a separate application and deployment from the VJ website. `api/` owns package metadata, operator publication, and signed OSS artifact delivery. `web/` is a React, Vite, and shadcn/ui catalog that reads the API from the same origin. The production database starts empty. Registry artifacts use the `vj-packages` prefix in the existing private OSS bucket.

## Local API

Set `VJ_REGISTRY_DB` to a persistent SQLite file and optionally set `VJ_REGISTRY_PORT` (default `8797`). Run `vj run registry/api/server.vj` from a VJ source checkout with the local `backendBoot` dependency available. The API binds to `127.0.0.1` for a reverse proxy.

| Endpoint | Response |
| --- | --- |
| `GET /api/health` | Service health. |
| `GET /api/v1/packages?query=&cursor=` | Up to 50 published packages in name order, plus `nextCursor`. |
| `GET /api/v1/packages/{name}` | Package summary and published versions. |
| `GET /api/v1/packages/{name}/versions/{version}` | Exact version metadata and admitted targets. |
| `GET /api/v1/packages/{name}/versions/{version}/artifacts/{target}` | Short-lived redirect to a private OSS artifact. |

Only published packages and versions with an admitted target appear in public reads. No repository package is seeded into the database. See [operator publication](api/README.md) for the reservation, upload, completion, and retry contract. The private publisher is `scripts/product/registry/publish.py`; it requires a matching `vj` binary and a clean consumer program for each candidate archive. Publication is limited to qualified first-party packages in this phase.

Run `npm ci` and `npm run build` in `web/` to produce `web/dist/`. In development, Vite proxies `/api` to the VJ process on port `8797` by default. The independent deployment serves `web/dist/` and forwards `/api/` to the loopback VJ process.

Coding agents can read `/llms.txt` and `/agent-install.txt` from the same origin. Those static resources point to the versioned API and describe the current exact-version HTTPS install contract; the catalog may remain empty until a qualified package is published.
