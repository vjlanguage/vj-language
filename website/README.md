# VJ Website

The VJ website covers the language, toolchain, release status, and VJ Blog.
Its content follows the [product direction](../README.md#direction-and-status)
and the [toolchain and deployment overview](../docs/design/vj-executable-ownership-2026-11-21.md).

Run `npm ci` and `npm run dev` from this directory. See
[Deployment](DEPLOYMENT.md) to build the web assets and connect the VJ API.

The [React admin](admin/README.md) manages editorial posts, release notes, and
site settings through the [dedicated VJ API](api/README.md). The API is a
`backendBoot` application with SQLite persistence and cookie sessions.
`npm run build:all` combines the public site and admin into `dist/` after both
projects' dependencies have been installed.
