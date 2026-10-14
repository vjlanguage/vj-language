# VJ Website Deployment

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

The website is a static React/Vite product surface. Its deployment lane is
manual and is deliberately separate from release-package CI.

## Supported deployment path

Use `.github/workflows/website-deploy-manual.yml` with `workflow_dispatch`.
The workflow installs from `website/package-lock.json`, runs the website lint
and production build, copies `index.html` to `404.html` for BrowserRouter
deep-link recovery, uploads the static artifact, and deploys it through the
GitHub Pages deployment environment.

The `base_path` input must match the public host:

- `/vj/` for the repository project site `https://<org>.github.io/vj/`
- `/` for a custom domain or organization site

The Vite asset base and React Router basename are derived from the same input.
Local development and local preview continue to use `/` by default.

## One-time repository configuration

1. In repository Settings, configure Pages to use **GitHub Actions**.
2. Keep the `github-pages` environment protected according to the release
   approval policy.
3. If a custom domain is selected, configure the domain and use `base_path=/`.
4. Trigger the workflow only from the release commit that has passed the
   website and release audits.

## Manual trigger

```bash
gh workflow run website-deploy-manual.yml \
  --ref main \
  -f ref=main \
  -f base_path=/vj/
```

Then inspect the workflow run and its `github-pages` deployment URL. A local
build is not publication evidence. The first GA audit must record the deployed
URL, deployed commit, workflow run, and a direct HTTPS smoke result.

## Current status

The repository now contains the manual deployment contract, but the website is
not considered published. An authenticated attempt to enable GitHub Pages for
the current private repository returned HTTP 422 because its current plan does
not support Pages. The first GA release must either enable Pages on an eligible
repository/plan or select an external static host and record its owner, domain,
deployment run, deployed URL, and same-commit HTTPS smoke result.
