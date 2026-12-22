# VJ Agent artifacts

Build the documentation MCP package and the Skills archive independently from the repository release identity in `VERSION`. Use a fresh output directory for each candidate.

```sh
python3 integrations/agent/mcp/package.py /absolute/path/to/output
python3 integrations/agent/skills/package.py /absolute/path/to/output
```

The [documentation MCP](mcp/README.md) build requires npm and access to the official Markdown site. It checks the version stated by the official standard-library index, then includes the indexed Markdown in the npm tarball. The [Skills archive](skills/README.md) includes one release marker per skill.

For acceptance, use a temporary Codex home and an external workspace. Register the installed MCP executable with `codex mcp add vj-docs` and copy the extracted skill directories into the workspace's `.agents/skills/`. Run `python3 integrations/agent/check_codex_install.py CODEX_HOME HOME WORKSPACE RELEASE` with the isolated paths. The check uses the app-server to discover both Skills and call the MCP tools. Complete a small VJ task in the same workspace with the matching released compiler to verify skill use.

## Formal release assets

The [Native LLVM Release workflow](../../.github/workflows/native-llvm-release-manual.yml) assembles both archives beside the five compiler archives and includes them in the same `SHA256SUMS`. Its package job verifies the downloaded-format assets with a fresh Codex client and the matching extracted Linux x86-64 compiler before uploading the candidate or production artifact.

For public distribution, attach `vjlanguage-docs-mcp-<version-without-v>.tgz` and `vj-skills-<release>.tar.gz` from the verified production artifact to the same VJ Language GitHub Release as the compiler archives. Follow the [release upload and checksum procedure](../../docs/project/RELEASE.md#checksums). Install or update the two archives using their individual instructions above.

To rerun the install gate on an extracted CI artifact directory, install Node.js and Codex CLI 0.167.0, then run `bash scripts/checks/release/check_agent_release_install.sh RELEASE_DIRECTORY NATIVE_TARGET` from the matching source revision on the selected target host.
