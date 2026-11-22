# VJ Website Deployment

Build and package the website from this directory:

```sh
npm ci
npm run lint
npm run build
cp dist/index.html dist/404.html
tar -czf ../dist/vj-website-bundle.tar.gz -C dist .
```

The archive contains the website files at its root. Extract them into the
static document root. Configure the server to serve existing files directly
and fall back to `index.html` for site routes such as `/releases`. Hosts with
custom error pages can use the included `404.html` for deep links.

The default build serves the website at `/`. For a subdirectory, build with
`VITE_BASE_PATH=/subdirectory/ npm run build` before creating the archive.
