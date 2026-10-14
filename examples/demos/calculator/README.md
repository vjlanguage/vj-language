# Calculator — Module System Demo

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

A complete example showing how VJ's `import`/`export` module system works
with `vj build`. Only the entry-point file needs to be listed on the
command line — imported modules are discovered automatically.

## Project Structure

```
calculator/
├── main.vj          # Entry point — imports from other modules
├── mathOps.vj       # Arithmetic operations (export func add, subtract, ...)
├── formatHelpers.vj # Display/formatting helpers (export func printHeader, ...)
├── vj.build.json    # Build configuration
├── web/             # WASM web frontend
│   └── index.html   # Interactive calculator UI (loads calculator.wasm)
└── README.md        # This file
```

## vj.build.json

Build configuration uses a simple, package.json-like format:

```json
{
  "name": "calculator",
  "version": "1.0.0",
  "description": "Multi-file calculator demo showing VJ build system",
  "main": "main.vj",
  "scripts": {
    "start": "vj run main.vj",
    "test": "vj test"
  },
  "targets": {
    "linux-x64": {},
    "macos-arm64": {},
    "windows-x64": {}
  }
}
```

Only `name` and `main` are required. Everything else has sensible defaults.

## Building

### Quick build & run (bytecode mode)

```bash
cd examples/demos/calculator
vj build --run main.vj
```

The build system reads `main.vj`, sees
`import { add, subtract, ... } from "./mathOps"` and
`import { printSeparator, ... } from "./formatHelpers"`, and automatically
discovers and compiles `mathOps.vj` and `formatHelpers.vj`.

### Build native executable (current platform)

```bash
vj build -o calculator main.vj
```

### Cross-compile for specific platforms

```bash
# Linux x86_64
vj build --target linux-x64 -o calculator main.vj

# macOS Apple Silicon
vj build --target macos-arm64 -o calculator main.vj

# Windows x64
vj build --target windows-x64 -o calculator.exe main.vj

# WebAssembly (auto-appends .wasm, auto-detects exports)
vj release --target wasm -o web/calculator
```

Cross-compilation uses `zig cc` as the linker automatically — no extra
toolchain setup needed.

### Build with optimization

```bash
# Debug build (no optimization, with debug info)
vj build --opt 0 --debug -o calculator main.vj

# Release build (O2 optimization)
vj build --opt 2 -o calculator main.vj

# Aggressive optimization
vj build --opt 3 -o calculator main.vj
```

### Emit other formats

```bash
# Assembly
vj build --emit asm -o calculator.s main.vj

# LLVM IR
vj build --emit llvm-ir -o calculator.ll main.vj

# Object file
vj build --emit obj -o calculator.o main.vj

# Bytecode bundle
vj build --emit bytecode -o calculator.vjbc main.vj
```

### Using vjbuild (project build tool)

```bash
# Build debug target (default)
vjbuild

# Build release target
vjbuild --release

# Build and run
vjbuild run

# Clean build artifacts
vjbuild clean
```

### Multi-file CLI (backward compatible)

You can still list all files explicitly if you prefer:

```bash
vj build --run main.vj mathOps.vj formatHelpers.vj
```

### Build for WebAssembly (WASM)

```bash
# Simple one-step build — exports are auto-detected from source
vj release --target wasm -o web/calculator

# Or use the release:wasm script (does the same thing):
#   vjbuild release:wasm
```

The compiler automatically:
- Detects exported functions from your source code
- Invokes `wasm-ld` with explicit `--export=<name>` flags
- Strips unreachable code (like `main()`) via `--gc-sections`
- Appends `.wasm` extension if not provided

The WASM module exports the pure-integer functions from `mathOps.vj`:
`add`, `subtract`, `multiply`, `divide`, `modulo`, `abs`, and `power`,
plus formatting helpers from `formatHelpers.vj`.

#### Run in a browser

After building, serve the `web/` directory with any HTTP server:

```bash
cd web
python3 -m http.server 8080          # or any static server
open http://localhost:8080            # macOS
```

The interactive calculator at `web/index.html` loads `calculator.wasm`,
calls the exported WASM functions for every operation, and supports both
mouse clicks and keyboard input.

#### Keyboard shortcuts

| Key            | Action      |
|----------------|-------------|
| `0`–`9`        | Digit input |
| `+` `-` `*` `/`| Operators  |
| `%`            | Modulo      |
| `^`            | Power       |
| `Enter` / `=`  | Evaluate   |
| `Esc` / `C`    | Clear       |

## How It Works

The `vj build` command:

1. **Parses** the entry-point `.vj` file(s).

2. **Analyzes** each file — when the semantic analyzer encounters an
   `import` declaration it calls the module loader, which:
   - Resolves the import path (relative `"./mathOps"` → `mathOps.vj`)
   - Reads, lexes, parses, and analyzes the imported module
   - Caches the loaded module for deduplication

3. **Discovers** imported modules from the module loader cache and
   compiles them through the same IR → bytecode pipeline.

4. **Links** all compiled modules together:
   - Merges constant pools (with deduplication)
   - Consolidates function tables
   - Patches cross-module bytecode references
   - Selects the entry point (`main` by default)

5. **Outputs** the final artifact:
   - Bytecode bundle (`.vjbc`) — runs on VJ VM
   - Native executable — via LLVM backend + system linker
   - Assembly / LLVM IR / Object files — for inspection

## Supported Targets

| Target          | Triple                          | Description          |
|-----------------|--------------------------------|----------------------|
| `host`          | *(auto-detect)*                | Current system       |
| `linux-x64`     | `x86_64-unknown-linux-gnu`     | Linux x86_64         |
| `linux-arm64`   | `aarch64-unknown-linux-gnu`    | Linux AArch64        |
| `macos-x64`     | `x86_64-apple-darwin`          | macOS Intel          |
| `macos-arm64`   | `aarch64-apple-darwin`         | macOS Apple Silicon  |
| `windows-x64`   | `x86_64-pc-windows-msvc`       | Windows x64          |
| `wasm`          | `wasm32-unknown-wasi`          | WebAssembly          |

## Sample Output

```
$ vj build --run main.vj
Phase 1: Parsing 1 file(s)...
Phase 2: Analyzing 1 file(s)...
Phase 3: Generating code for 3 file(s)...
  [1/3] main.vj          ✓ OK
  [2/3] mathOps.vj       ✓ OK
  [3/3] formatHelpers.vj ✓ OK
Linking 3 module(s)...

=== Running ===
====================================
VJ Multi-File Calculator Demo
====================================
====================================
Basic Arithmetic
====================================
42 + 13 = 55
42 - 13 = 29
...
====================================
Demo complete.
====================================
```
