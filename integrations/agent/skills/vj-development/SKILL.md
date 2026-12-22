---
name: vj-development
description: Write, fix, or verify VJ source with the released compiler. Use for .vj programs, std-library imports, relative modules, vj.json packages, and checked program execution.
---

# VJ development

Read the `VERSION` file beside this skill. Run `vj --version` before choosing APIs. For work targeting the skill release, use the matching extracted compiler and its bundled standard library. If the project pins a different release, honor the project pin and use documentation for that release.

If `vj-docs` MCP is available, call `vj_release` and confirm the release before calling `vj_docs_find` and `vj_docs_read`. The [official Markdown index](https://vjlanguage.github.io/vj-docs/llms.txt) also works without MCP. The live index can advance to newer releases, so check version notices before using examples. Start with [modules and imports](https://vjlanguage.github.io/vj-docs/guide/modules.md) or the [standard library reference](https://vjlanguage.github.io/vj-docs/api/index.md).

Use module aliases for standard library imports, such as `import io from "std.io"`. For sibling files, export the declaration and use a relative import such as `import { greeting } from "./greetings"`. Use lowerCamelCase names for values, functions and files, and PascalCase for types.

Keep the existing `vj.json` for a project. For a new standalone Rust multi-file probe, add a manifest at the workspace root and declare the entry and its export. For example, with `main.vj` beside `names.vj`:

```json
{
  "manifestVersion": 1,
  "name": "vj-probe",
  "version": "0.1.0",
  "entry": "main.vj",
  "exports": { ".": "main.vj" }
}
```

From the project workspace, run the focused entry point. When the task needs a portable checked program, build one and run it with the matching paired runner.

```sh
vj run --no-env main.vj
vj build main.vj --emit program -o main.vjp
vj-run main.vjp
```

Use `--no-env` only when the task does not require loading the project's environment file. Check the expected output or behavior on the compiler actually selected. Report which commands ran and what they observed.

For a standalone AOT executable, select a C++ release build for the host platform. Check its `vj build-info` and confirm the artifact supports executable emission. Build and run on the matching target.

```sh
vj build main.vj --emit executable --aot -o main
./main
```

Use the checked-program workflow above for the Rust compiler. A checked `.vjp` is run by the matching runner and a standalone AOT executable is run directly. Record the engine and platform used for either lane.
