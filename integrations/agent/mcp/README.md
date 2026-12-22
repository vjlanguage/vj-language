# VJ documentation MCP

The published npm tarball contains a fixed snapshot of the official VJ Markdown index and its linked pages. The server uses stdio and retrieves documents from its own package. It does not require a VJ source checkout, compiler, website access at runtime, or a documentation account.

With Node.js 20 or newer and npm, install the tarball into a directory that will stay in place, then register the absolute executable path in Codex.

```sh
npm install --prefix "$HOME/.local/share/vj-docs-mcp" /absolute/path/to/vjlanguage-docs-mcp-VERSION.tgz
codex mcp add vj-docs -- "$HOME/.local/share/vj-docs-mcp/node_modules/.bin/vj-docs-mcp"
```

Use `vj_release` to confirm the installed release, `vj_docs_find` to find canonical Markdown URLs, and `vj_docs_read` to read a page by its canonical URL. Every response identifies the snapshot release. The canonical links point to the live site and may move forward as that site is updated.

To update, install the new tarball into the same prefix and start a new Codex session. Check `vj_release` before relying on its documentation. To uninstall, run `codex mcp remove vj-docs` and uninstall `@vjlanguage/docs-mcp` from the installation prefix.

The Markdown snapshot comes from the [official VJ documentation site](https://vjlanguage.github.io/vj-docs/llms.txt) and is distributed under Apache-2.0.
