# VJ Skills for Codex

Extract the Skills archive outside your checkout. Copy `vj-development` and `vj-editor-debugging` with their contents into your project's `.agents/skills/` directory. Start a fresh Codex session in that project. Invoke `$vj-development` or `$vj-editor-debugging` by name. The matching VJ compiler is distributed separately. The documentation MCP is optional.

Each skill includes a `VERSION` marker. Compare it with `vj --version` before using the release-specific guidance. To update, replace each complete skill folder with the one from the new archive and start a fresh session. To uninstall, remove the installed skill folders from that project's `.agents/skills/`.
