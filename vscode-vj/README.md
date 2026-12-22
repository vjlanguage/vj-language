# VJ Language for Visual Studio Code

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

Rich language support for VJ — a gradual, general-purpose language for servers,
games, tools, and native products (Node-aligned `async`/`await` via `std.promise`).

[Official website](https://vjlang.com/) · [VS Code setup](https://vjlang.com/vscode-vj) · [VJ documentation](https://vjlanguage.github.io/vj-docs/) · [简体中文文档](https://vjlanguage.github.io/vj-docs/zh/)

[Language and API reference](https://vjlang.com/api) · [Compiler releases](https://github.com/vjlanguage/vj-language/releases) · [Report an issue](https://github.com/vjlanguage/vj-language/issues)

## ✨ Features

### 🎨 Syntax Highlighting
- Full syntax support for VJ source files (`.vj`)
- **Markdown code blocks**: Syntax highlighting in Markdown files for ` ```vj ` code blocks
- Semantic highlighting for keywords, declarations, and builtins

### 💡 IntelliSense
- **Code Completion**: Keyword/symbol completions for supported surface area
- **Hover Information**: Signature and symbol docs where available
- **Signature Help**: Parameter hints where call signatures are known

### 🔍 Code Navigation
- Same-file jump to definition (F12) where symbol locations are available
- Find all references for supported symbol declarations (Shift+F12)
- Symbol search for open workspace documents (Ctrl+T / Cmd+T)

### 🐛 Real-time Diagnostics
- Undefined variable detection
- Basic semantic diagnostics (undefined variables, unused variables, const/let checks)
- Type mismatch checking remains partial and is tracked in known limitations

### 🎯 Code Formatting
The platform VSIX includes the canonical `vjfmt` formatter. Use
`Cmd+Shift+F` (Mac) or `Ctrl+Shift+F` (Windows/Linux).

### Language-server backends

The maintained TypeScript language server is the default compatibility backend.
The native C++20 `vjls` backend is opt-in through `vj.languageServer.backend`
and is not yet the default until capability parity is proven. Backend selection
is explicit; the extension does not silently switch implementations.

The normal `npm run package` and `npm run cursor:local` commands produce a
target-specific VSIX containing the TypeScript server and standalone formatter.
To use the optional native backend, build a standalone executable with
`npm run build:vjls:standalone`, then set `vj.vjlsPath` to the resulting
`$VJ_ARTIFACT_ROOT/bin/vjls` path. The TypeScript backend uses the bundled formatter by default. Set
`vj.format.vjfmtPath` to select a different formatter.

### Rust release

Install the VSIX for your platform and set `vj.compiler.path` to the extracted
Rust release's `bin/vj`. Open a `.vj` file in a project with a `vj.json` manifest.
The language server reads the installed binary standard library for import and
member completions. Go to Definition opens a declaration view.

Use **VJ: Run VJ File** from the Command Palette to run the current file in an
integrated terminal. The **VJ: Launch Program** debug configuration supports
entry stops, source and conditional breakpoints, stack frames, local variables,
stepping, and pausing while the Rust interpreter executes checked instructions.
Launch `args` are passed after the CLI's `--` separator and available through
`std.processArgs.args()`. Element zero identifies the entry file.

For attachment, start the released Rust compiler in listener mode:

```sh
vj debug main.vj --listen 9229 -- "argument with spaces" --flag
```

Choose **VJ: Attach to Process** with host `127.0.0.1` and port `9229`. The
listener accepts a single local connection, and the program waits at entry for
the debugger. Disconnect resumes the program and closes that debug session.
The separate Terminate action ends the debuggee.

### 📌 Shipped Surface Scope
- This extension intentionally documents only the currently shipped language feature set:
  - syntax + markdown injection
  - diagnostics, completion, hover, symbol/definition/type-definition/references/implementation lookup, document highlight, folding, import links, selection ranges, linked editing, inlay type hints, organize imports, semantic tokens, call/type hierarchy, extract variable/function, workspace symbol index, closed-file export rename/refs, reference code lenses through the TypeScript compatibility backend; native `vjls` currently exposes the subset recorded in the GA capability matrix
  - basic formatter integration
- See `docs/KNOWN_LIMITATIONS.md` for current gaps and known behaviors.
- `async`/`await` are shipped product keywords (Promise model via `std.promise`).
  The extension does **not** treat language `Result<T,E>` or `{K:V}` map
  annotations as shipped VJ product syntax.

### Standard I/O

Import `std.io` for `print`, `write`, and `writeError`. The language server
offers completions for the imported names and their signatures.

---

## 📝 Quick Examples

### Basic Program
```vj
import { print } from "std.io"

func main() {
    let name = "World"
    print("Hello, " + name + "!")
}
```

### Structs and Methods
```vj
struct Point {
    x: float;
    y: float;
}

impl Point {
    func distanceSquared(self: Point, other: Point) -> float {
        let dx = self.x - other.x
        let dy = self.y - other.y
        return dx * dx + dy * dy
    }
}
```

### Pattern Matching
```vj
enum Status {
    Active,
    Paused,
    Stopped
}

func describe(status: Status) -> string {
    return match status {
        Status::Active => "Running",
        Status::Paused => "Paused",
        Status::Stopped => "Done",
    }
}
```

### Interfaces
```vj
interface Drawable {
    func area() -> float;
}

struct Circle {
    radius: float;
}

impl Drawable for Circle {
    func area() -> float {
        return 3.141592653589793 * self.radius * self.radius
    }
}
```

### Generics

```vj
struct Box<T> {
    value: T;
}

func unwrap<T>(box: Box<T>) -> T {
    return box.value
}
```

---

## 🚀 Getting Started

### Installation
Install from VS Code Marketplace: Search for **"VJ Language"** in Extensions (Ctrl+Shift+X / Cmd+Shift+X)

### Quick Setup
1. Install the extension
2. [Install the VJ toolchain](https://vjlanguage.github.io/vj-docs/start/install/).
3. Open or create a `.vj` file.

### Optional: vjfmt Formatter
```bash
# If you have the VJ toolchain installed
which vjfmt  # Should show path to formatter
```

Configure formatter path if needed:
```json
{
  "vj.format.vjfmtPath": "vjfmt"
}
```

---

## 📚 Language Features

<details>
<summary><b>Variables & Constants</b></summary>

```vj
const initialCount = 10

func nextCount() -> int {
    mut counter = initialCount
    counter = counter + 1
    return counter
}
```
</details>

<details>
<summary><b>Functions</b></summary>

```vj
func add(a: int, b: int) -> int {
    return a + b
}

func multiply(x: int, y: int) -> int {
    return x * y
}

export func greeting(name: string) -> string {
    return "Hello, " + name
}
```
</details>

<details>
<summary><b>Enums with Variants</b></summary>

```vj
// Module-local enums (not language Option/Result builtins)
enum LoadState {
    Ready(int),
    Failed(string)
}

func describe(state: LoadState) -> string {
    return match state {
        LoadState::Ready(value) => `Success: ${value}`,
        LoadState::Failed(message) => "Error: " + message,
    }
}
```
</details>

<details>
<summary><b>Async / Promise</b></summary>

```vj
async func load() -> int {
    return 42
}

async func main() -> int {
    let result = await load()
    return result - 42
}
```
</details>

<details>
<summary><b>Control Flow</b></summary>

```vj
func sign(value: int) -> string {
    if value > 0 {
        return "positive"
    }
    if value < 0 {
        return "negative"
    }
    return "zero"
}

func sum() -> int {
    mut total = 0
    for index in 0..10 {
        total = total + index
    }
    return total
}
```
</details>

<details>
<summary><b>Module System</b></summary>

```vj
import io from "std.io"
import { byteLen } from "std.string"

func main() -> int {
    io.print("VJ")
    return byteLen("VJ") - 2
}
```
</details>

---

## 🐞 Debugger Surface

Debugging support is intentionally minimal and truthful to shipped behavior:

- Launch configuration for `.vj` files is available and validated through the documented happy path.
- **Supported**: stop on entry, continue, pause, cancel (interrupt running
  continue/step), line breakpoints with `condition` / numeric `hitCondition`,
  step over / step in / step out, exception breakpoints (`all` / `uncaught` /
  `caught`, optional filter conditions) with `exceptionInfo`, logpoints,
  breakpoint locations, modules / loaded sources, Debug Console completions,
  richer evaluate / conditions (paths, indexing, arithmetic, path assignments),
  Variables-panel `setVariable` (structs, arrays, typed Map/Set entries), and
  data breakpoints
  (including nested fields/indexes).
- **Function breakpoints**: stop at named function entry (rebuild `vj` for the
  relative-PC entry match).
- **Instruction breakpoints**: `setInstructionBreakpoints` on
  `instructionPointerReference` from the stack (`m{module}:{offset}`).
- **Disassemble / readMemory**: bytecode at `m{module}:{offset}` (not process
  heap).
- **Goto / stepInTargets**: jump within the current function; choose among
  CALL sites on a line when stepping in.
- Condition / evaluate subset includes `&&` / `||`, parentheses, string
  compares, path assignments (`p.x = 5`), and callable calls (`helper(41)`);
  see `docs/KNOWN_LIMITATIONS.md`.

## ⚙️ Configuration

### Useful Settings

```json
{
  // Number of problems to show
  "vj.maxNumberOfProblems": 100,

  // Optional compiler-emitted metadata artifact used for canonical IDs
  "vj.metadata.path": "/path/to/module.metadata.bin",
  
  // Path to vjfmt formatter
  "vj.format.vjfmtPath": "vjfmt",
  
  // Debug language server communication
  "vj.trace.server": "off"
}
```

### Commands

| Command | Description | Shortcut |
|---------|-------------|----------|
| VJ: Format Document | Format current file | `Cmd/Ctrl+Shift+F` |
| VJ: Restart Language Server | Restart the server | - |

---

<details>
<summary><b>🔧 Advanced Installation & Development</b></summary>

### From VSIX File
1. Download the `.vsix` file
2. In VS Code: Extensions → "..." menu → Install from VSIX
3. Select the downloaded file

### Development Setup
```bash
cd vscode-vj
npm install
npm run compile
```

Press F5 to launch Extension Development Host

### Building
```bash
npm run package  # Creates .vsix file
npm run vs:local # Rebuilds, packages, and force-installs into VS Code
```

### Local Install / Upgrade Workflow

Use the packaged VSIX path for both a first local install and a later local upgrade:

```bash
cd vscode-vj
npm run vs:local
```

For Cursor, use:

```bash
cd vscode-vj
npm run cursor:local
```

These commands rebuild the extension, create `vj-language-<version>.vsix`, and run `code --install-extension ... --force` (or `cursor --install-extension ... --force`). `--force` is the real upgrade path for replacing an already-installed local copy with the newly packaged VSIX.

If you want to inspect the exact packaged artifact before installing it:

```bash
cd vscode-vj
npm run package
code --install-extension vj-language-$(node -p "require('./package.json').version").vsix --force
```

After installing into both editor targets, run `npm run test:editor-artifact` to
verify the VSIX contains `server/dist/parser.js` and that the Cursor and VS Code
installation copies load the same parser hash and pass the editor-facing smoke
corpus.

</details>

---

## 🐛 Troubleshooting

**Extension not working?**
- Make sure you're editing a `.vj` file
- Check Output panel: View → Output → "VJ Language Server"
- Try: Command Palette → "VJ: Restart VJ Language Server"
- If debug launch fails, set `"vj.compiler.path"` to a real `vj` binary or keep a workspace build at `$VJ_ARTIFACT_ROOT/bin/vj`, `build/vj`, or `bin/vj`
- For packaged-extension checks, rebuild with `npm run package` and inspect the generated `vj-language-<version>.vsix`

**Performance issues?**
- Reduce max problems: `"vj.maxNumberOfProblems": 50`

---

## 📄 License

MIT. The extension package includes the license text.
