# vjbuild - VJ Language Build Tool

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Scope: source/developer tool.** `vjbuild` can be built and evaluated from a
> VJ checkout, but it is not currently eligible for the formal public portable
> bundle. Its documented commands describe the source-build surface, not a
> download-and-run support promise. Tool promotion is governed by
> [`../plan/vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md).

## Overview

`vjbuild` is a VJ source-tree build tool under active promotion review. It aims
to provide a cargo-like experience for building, running, and managing VJ
projects with incremental compilation, build caching, and parallel execution.

## Installation

`vjbuild` is built with the VJ language toolchain:

```bash
# Build all tools (including vjbuild)
zig build

# Build vjbuild specifically
zig build vjbuild

# Binary location after build
$VJ_ARTIFACT_ROOT/bin/vjbuild
```

## Quick Start

```bash
# In your project directory, create vj.build.json
cat > vj.build.json << 'EOF'
{
  "name": "my-project",
  "version": "1.0.0",
  "main": "main.vj"
}
EOF

# Build debug target (default)
vjbuild

# Build release target
vjbuild --release

# Build and run
vjbuild run

# Clean build artifacts
vjbuild clean
```

## Commands

### `vjbuild` (or `vjbuild build`)
Build the project using default or specified target.

```bash
vjbuild                          # Build debug target
vjbuild --release                # Build release target
vjbuild --target custom          # Build specific target
vjbuild -j 8                     # Build with 8 parallel jobs
vjbuild --verbose                # Verbose output
vjbuild --force                  # Force full rebuild
vjbuild --stats                  # Show build statistics
```

### `vjbuild run`
Build and run the executable.

```bash
vjbuild run                      # Build and run debug
vjbuild run --release            # Build and run release
```

**Note**: Run command is partially implemented (builds successfully, execution TODO).

### `vjbuild check`
Type check the project without building.

```bash
vjbuild check                    # Type check only
vjbuild check --verbose          # Verbose type checking
```

**Note**: Check command not yet fully implemented.

### `vjbuild clean`
Remove build artifacts.

```bash
vjbuild clean                    # Clean default target
vjbuild clean --target release   # Clean specific target
```

### `vjbuild help`
Show help information.

```bash
vjbuild help
vjbuild --help
vjbuild -h
```

### `vjbuild version`
Show version information.

```bash
vjbuild version
vjbuild --version
vjbuild -V
```

## Configuration

### Configuration File Locations

`vjbuild` looks for configuration in these files (in order):

1. `vj.build.json` (recommended)
2. `.vj/build.json`
3. `build.json`

You can also specify a custom config file:

```bash
vjbuild --config path/to/config.json
```

### Configuration Format

The `vj.build.json` format is inspired by Node.js `package.json` — simple, flat, and
convention-over-configuration. Most fields are optional with sensible defaults.

#### Minimal Configuration

```json
{
  "name": "my-project",
  "version": "1.0.0",
  "main": "main.vj"
}
```

That's it. `debug` and `release` targets are created automatically.

#### Full Configuration Example

```json
{
  "name": "my-app",
  "version": "1.0.0",
  "description": "My VJ application",
  "main": "main.vj",
  "scripts": {
    "start": "vj run main.vj",
    "test": "vj test",
    "bench": "vj bench"
  },
  "targets": {
    "linux-x64": {},
    "macos-arm64": {},
    "windows-x64": { "output": "my-app.exe" }
  },
  "build": {
    "outDir": "dist",
    "optimize": 2,
    "debug": false,
    "strip": true
  }
}
```

### Configuration Fields

#### Top-Level Fields

| Field | Type | Required | Default | Description |
|-------|------|----------|---------|-------------|
| `name` | string | Yes | — | Project name |
| `version` | string | No | `"0.1.0"` | Project version (semver) |
| `description` | string | No | — | Project description |
| `main` | string | No | — | Entry point file (e.g. `"main.vj"`) |
| `scripts` | object | No | — | Named commands (like npm scripts) |
| `targets` | object | No | — | Cross-compilation targets |
| `build` | object | No | — | Build options (override defaults) |

#### Scripts

Scripts are named commands, similar to npm's `scripts` field:

```json
{
  "scripts": {
    "start": "vj run main.vj",
    "test": "vj test",
    "bench": "vj run benchmarks/bench.vj",
    "lint": "vjfmt --check src/"
  }
}
```

#### Cross-Compilation Targets

Targets is an object where each key is a platform name. Values are optional
per-target overrides:

```json
{
  "targets": {
    "linux-x64": {},
    "linux-arm64": { "optimize": 3 },
    "macos-arm64": {},
    "windows-x64": { "output": "app.exe" }
  }
}
```

Supported platforms: `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`,
`windows-x64`, `wasm`.

Cross-compilation uses `zig cc` as the linker automatically — no extra
toolchain needed.

Per-target override fields:

| Field | Type | Description |
|-------|------|-------------|
| `optimize` | integer | Optimization level (0-3) |
| `debug` | boolean | Include debug info |
| `strip` | boolean | Strip symbols |
| `output` | string | Output file name |

#### Build Options

The `build` object overrides defaults for all targets:

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `outDir` | string | `"build"` | Output directory |
| `optimize` | integer | 0 (debug) / 2 (release) | Optimization level (0-3) |
| `debug` | boolean | target-dependent | Include debug information |
| `strip` | boolean | target-dependent | Strip debug symbols |

### Legacy Format (Backward Compatible)

The old verbose format with `sourceDir`, `buildDir`, and `targets` as an array
is still fully supported. See earlier versions of this document for details.

## Build Targets

### Target Types

- **debug**: Debug build with debug info, assertions, no optimization
- **release**: Release build with optimization, no debug info
- **profile**: Profile build with optimization + debug info
- **test**: Test build with assertions and test runner
- **custom**: Custom build configuration

### Using Targets

```bash
# Build debug target (default)
vjbuild

# Build release target
vjbuild --release
# OR
vjbuild --target release

# Build custom target
vjbuild --target my-custom-target

# List available targets (shows in error if target not found)
vjbuild --target nonexistent
```

## Features

### Incremental Compilation

`vjbuild` automatically detects which files have changed and only recompiles what's necessary.

```bash
# First build (compiles everything)
vjbuild

# Modify one file and rebuild (only recompiles changed file)
echo "// new code" >> src/main.vj
vjbuild
```

### Build Cache

Build cache is stored in `.vj-cache/` by default. You can configure this:

```json
{
  "cacheDir": ".build-cache"
}
```

To force a clean rebuild:

```bash
vjbuild --force
```

Or clean and rebuild:

```bash
vjbuild clean
vjbuild
```

### Parallel Compilation

By default, `vjbuild` uses all available CPU cores for parallel compilation.

```bash
# Use specific number of jobs
vjbuild -j 4

# Use 1 job (sequential)
vjbuild -j 1
```

Configure default in `vj.build.json`:

```json
{
  "parallelJobs": 8
}
```

### Verbose Output

Show detailed build information:

```bash
vjbuild --verbose
```

Output includes:
- Config file location
- Project details
- Source file discovery
- Compilation progress
- Build statistics

### Build Statistics

Show detailed build statistics:

```bash
vjbuild --stats
```

Statistics include:
- Files compiled
- Files skipped (from cache)
- Files failed
- Compile time
- Link time
- Total time
- Output size

## Project Structure

### Recommended Layout

```
my-project/
├── vj.build.json      # Build configuration (package.json-like)
├── main.vj            # Entry point
├── lib.vj             # Library module
├── build/             # Build output (generated)
│   ├── debug/
│   ├── release/
│   └── linux-x64/     # Cross-compilation output
└── .vj-cache/         # Build cache (generated)
```

## Examples

### Example 1: Simple Project

```json
{
  "name": "hello-world",
  "version": "1.0.0",
  "main": "main.vj"
}
```

```bash
vjbuild               # Build debug
vjbuild --release     # Build release
```

### Example 2: Project with Scripts

```json
{
  "name": "webapp",
  "version": "1.0.0",
  "main": "src/app.vj",
  "scripts": {
    "start": "vj run src/app.vj",
    "test": "vj test",
    "lint": "vjfmt --check src/"
  }
}
```

```bash
vjbuild               # Build debug
vjbuild run           # Build and run
```

### Example 3: Cross-Compilation

```json
{
  "name": "calculator",
  "version": "1.0.0",
  "description": "Multi-file calculator demo",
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

```bash
# Build for current platform
vj build -o calculator main.vj

# Cross-compile to Linux
vj build --target linux-x64 -o calculator main.vj
```

### Example 4: Custom Build Options

```json
{
  "name": "perf-app",
  "version": "2.0.0",
  "main": "main.vj",
  "build": {
    "outDir": "dist",
    "optimize": 3,
    "strip": true
  },
  "targets": {
    "linux-x64": { "optimize": 2 },
    "linux-arm64": {}
  }
}
```

```bash
vjbuild --release       # Build with O3 optimization
vjbuild --target linux-x64  # Cross-compile with O2 override
```

## Troubleshooting

### No Configuration Found

```
Error: No build configuration found.
Expected one of: vj.build.json, .vj/build.json, build.json
```

**Solution**: Create a `vj.build.json` file in your project directory.

### Target Not Found

```
Error: Target 'xyz' not found in configuration
Available targets:
  - debug
  - release
```

**Solution**: Use one of the available targets or add the target to your config.

### Build Failed

```
Build failed!
Errors:
  src/main.vj:10:5: Type error: ...
```

**Solution**: Fix the errors in your source code. Use `vjbuild --verbose` for more details.

### Cache Issues

If you suspect cache corruption:

```bash
vjbuild clean
vjbuild --force
```

Or manually delete the cache:

```bash
rm -rf .vj-cache
vjbuild
```

## Integration with Other Tools

### With vjc

Use `vjc` for single-file compilation, `vjbuild` for projects:

```bash
# Single file
vjc hello.vj

# Project
cd myproject
vjbuild
```

### With vjpm

After installing packages with `vjpm`, they're available for `vjbuild`:

```bash
vjpm install some-package
vjbuild  # Package dependencies are automatically included
```

## Future Features (TODO)

- [ ] Watch mode (`vjbuild watch`)
- [x] Cross-compilation targets (`--cross`, `--target`) ✅ Uses `zig cc` for cross-linking
- [x] Package.json-like config format ✅ Simple, flat `vj.build.json`
- [x] Named scripts (`scripts` field) ✅ npm-like scripts support
- [ ] Script runner (`vjbuild run-script <name>`)
- [ ] Pre-build and post-build hooks
- [ ] Build plugins
- [ ] Workspace support (monorepos)
- [x] Full `vjbuild run` implementation ✅ Implemented (execute_run with fork/exec)
- [x] Full `vjbuild check` implementation ✅ Implemented (execute_check with vjc)
- [ ] Dependencies field and resolution
- [ ] `vjbuild init` scaffolding command

## See Also

- [vjc](../../README.md) (retained section unavailable: `run-standalone-compiler-vjc`) - Standalone compiler
- [vj](../../README.md) (retained section unavailable: `cli-tools`) - Main runtime and REPL
- [vjpm](../features/package-manager.md) - Package manager
- [Build System API](../reference/api-reference.md) - VJBuildSystem C API

## Support

For issues and questions:
- GitHub Issues: https://github.com/yourusername/vj-language/issues
- Documentation: https://vj-lang.org/docs
- Examples: See `examples/vj.build.json` in the repository
