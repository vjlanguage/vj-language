# Agent documentation and distribution roadmap

VJ is designed for AI agents that retrieve official documentation, write and verify programs, and deliver reviewable results. The public documentation site is the source of truth for released language and standard-library behavior.

## Documentation discovery

The documentation site publishes `llms.txt` as a complete index of its English and Chinese Markdown pages, individual Markdown endpoints, and an optional complete text. Generate these from the same source files as the website so new and changed pages are included automatically. Validate the index and every generated page in the documentation build.

The main website mirrors the index at `/llms.txt`. Refresh the mirror from the canonical documentation index before packaging a website update; the index links back to the canonical copy so agents can retrieve subsequent documentation changes.

## Required future release artifacts

MCP and skills are required agent-facing distribution artifacts for a future VJ release. They complement the language binaries and public documentation; they do not change the binary-only distribution rule.

1. **MCP documentation service.** Provide version-aware discovery, search, and retrieval of the public language guide and API reference. Responses identify the release and canonical documentation URL. Define the local transport and installation path, and verify operation with a real MCP client against the published documentation.
2. **Agent skills.** Publish installable skills that guide agents to the correct documentation, released compiler, and source/build/run/AOT workflows. Include explicit version and platform requirements. Verify installation and a complete agent task with supported clients.
3. **Release integration.** Version the MCP and skills artifacts alongside the language release, publish installation and update instructions, and test a fresh installation against the matching release. Keep implementation source, examples, and documentation outside the binary-only language archives.

Acceptance requires a clean agent environment to discover the official documentation, retrieve relevant Markdown, install the MCP and skills artifacts, and complete a representative VJ development task using a published runtime. Record supported client and platform coverage in the release notes.
