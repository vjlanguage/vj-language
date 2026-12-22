# VJ Agent artifacts

Build the documentation MCP package and the Skills archive independently from the repository release identity in `VERSION`. Use a fresh output directory for each candidate.

```sh
python3 integrations/agent/mcp/package.py /absolute/path/to/output
python3 integrations/agent/skills/package.py /absolute/path/to/output
```

The [documentation MCP](mcp/README.md) build requires npm and access to the official Markdown site. It checks the version stated by the official standard-library index, then includes the indexed Markdown in the npm tarball. The [Skills archive](skills/README.md) includes one release marker per skill.

For acceptance, use a temporary Codex home and an external workspace. Register the installed MCP executable with `codex mcp add vj-docs` and copy the extracted skill directories into the workspace's `.agents/skills/`. Run `python3 integrations/agent/check_codex_install.py CODEX_HOME HOME WORKSPACE RELEASE` with the isolated paths. The check uses the app-server to discover both Skills and call the MCP tools. Complete a small VJ task in the same workspace with the matching released compiler to verify skill use.
