# Registry API

The independent registry serves package metadata from `VJ_REGISTRY_DB` on the loopback address and `VJ_REGISTRY_PORT` (default `8797`). Its public catalog starts empty. Put an HTTPS reverse proxy in front of the service before exposing it beyond the host.

## Operator publication

Set a high-entropy `VJ_REGISTRY_OPERATOR_TOKEN` only in the API process and the private publisher process. Operator routes require `Authorization: Bearer <token>`. The registry uses its own OSS settings: `VJ_REGISTRY_OSS_ENDPOINT`, `BUCKET`, `PREFIX`, `REGION`, `ACCESS_KEY_ID`, `ACCESS_KEY_SECRET`, optional `STS_TOKEN`, and an absolute `SCRATCH_DIR` (each prefixed with `VJ_REGISTRY_OSS_`). Reuse the existing private OSS bucket with the dedicated `vj-packages` prefix; the website uses `vj-website`.

`POST /api/v1/operator/publications` reserves an exact SemVer package version and its complete target set. The initial archive limit is 32 MiB compressed and 64 MiB expanded. Retrying the same pending request returns fresh signed PUT URLs for the same ticket. `POST /api/v1/operator/publications/{id}/abort` releases an unfinished reservation. `POST /api/v1/operator/publications/{id}/complete` checks each uploaded object's size and type, admits its source-free archive inventory, copies it into a private permanent key, then publishes package, version and target records in one database transaction. An incomplete publication is absent from all public reads. Published versions and their metadata cannot be replaced.

`GET /api/v1/packages/{name}/versions/{version}/artifacts/{target}` returns a short-lived signed redirect for a published target. The registry URL stays stable while the OSS URL expires.

The initial private client is `scripts/product/registry/publish.py`. It accepts one native target archive per version, rejects source and unapproved archive members, checks every declared export in a clean project, and runs a supplied consumer with a matching `vj` binary before requesting upload URLs. It does not make `vjpm publish` an online command. Publication tests use a loopback TLS fake OSS service; no real OSS bucket or public package is involved.
