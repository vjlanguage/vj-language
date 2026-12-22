---
name: vj-editor-debugging
description: Set up or troubleshoot VJ in VS Code using a platform VSIX and the released Rust compiler. Use for launch, attach, breakpoints, debugger arguments, pause, or VJ language-server selection.
---

# VJ editor and debugging

Read the `VERSION` file beside this skill. Confirm the Rust compiler reports that release with `vj --version`. Install the matching platform VJ VSIX and set `vj.compiler.path` to the extracted Rust compiler's absolute `bin/vj` path. Open the VJ project at its `vj.json` root. Keep the default TypeScript language server unless the task calls for the native backend.

Use debug type `vj`. Launch requires `program`; set `cwd` to the project directory and put each argument in the `args` array. Read arguments through `std.processArgs.args()`, with the entry file at index zero. A breakpoint condition is a side-effect-free expression, for example `count == 3`. Verify the actual stopped frame and local value.

To attach, start the matching Rust runtime and select the VJ Attach configuration with host `127.0.0.1` and the same port.

```sh
vj debug main.vj --listen 9229 -- "two words"
```

The debuggee waits at entry for the local connection. Disconnect resumes it and closes the session. Use Terminate when the debuggee should exit. Verify program completion separately from the editor disconnect notification.
