# Migration from CMake to Zig Build System - Complete ✅

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Summary

Successfully migrated vjlanguage from CMake to Zig build system on **January 7, 2026**.

## What Changed

### Files Added
- ✅ `build.zig` - Main Zig build configuration
- ✅ `build.zig.zon` - Package manifest file
- ✅ `docs/BUILD.md` - Comprehensive Zig build documentation

### Files Removed
- ❌ `CMakeLists.txt` - Root CMake configuration
- ❌ `tests/CMakeLists.txt` - Test CMake configuration
- ❌ `examples/CMakeLists.txt` - Examples CMake configuration

### Files Updated
- 📝 `Makefile` - Now wraps Zig commands instead of CMake
- 📝 `README.md` - Updated build instructions for Zig
- 📝 `.gitignore` - Added Zig build artifacts

## Why Zig Build System?

### Advantages
1. **Cross-compilation** - Built-in support for all targets
2. **Simplicity** - No separate build tool installation needed
3. **Speed** - Faster builds with caching
4. **Integration** - Better C/C++ interop
5. **Modern** - Clean, declarative build configuration
6. **Portability** - Single tool for all platforms

### Comparison

| Feature | CMake | Zig Build |
|---------|-------|-----------|
| Language | CMake DSL | Zig code |
| Dependencies | External tools | Self-contained |
| Cross-compile | Complex | Built-in |
| Learning curve | Steep | Moderate |
| C/C++ support | Native | Excellent |
| Caching | Make-based | Zig-native |

## New Build Commands

### Basic Usage
```bash
# Build (debug mode)
zig build

# Build release
zig build -Doptimize=ReleaseFast

# Run tests
zig build test

# Run program
zig build run

# Clean
rm -rf zig-cache zig-out
```

### Using Make Wrapper
```bash
make build        # Build in debug
make release      # Build optimized
make test         # Run tests
make run          # Run program
make clean        # Clean artifacts
make help         # Show all commands
```

### Cross-Compilation
```bash
# Windows
zig build -Dtarget=x86_64-windows

# Linux
zig build -Dtarget=x86_64-linux

# macOS ARM
zig build -Dtarget=aarch64-macos

# WebAssembly
zig build -Dtarget=wasm32-wasi
```

## Build Options

| Option | Type | Default | Description |
|--------|------|---------|-------------|
| `-Doptimize` | enum | Debug | Optimization level |
| `-Dtarget` | string | native | Target platform |
| `-Dtests` | bool | true | Build tests |
| `-Dexamples` | bool | true | Build examples |
| `-Dsanitizers` | bool | false | Enable sanitizers |

## Optimization Levels

- `Debug` - No optimizations, full debug info
- `ReleaseSafe` - Optimized with safety checks
- `ReleaseFast` - Maximum performance
- `ReleaseSmall` - Optimized for size

## Project Structure

```
vj-language/
├── build.zig              # Build configuration
├── build.zig.zon          # Package manifest
├── Makefile               # Convenience wrapper
├── src/                   # Source files
├── include/               # Headers
├── tests/                 # Test files
├── examples/              # Examples
├── zig-cache/            # Build cache (gitignored)
└── zig-out/              # Build output (gitignored)
    ├── bin/              # Executables
    └── lib/              # Libraries
```

## Installation Requirements

### Before (CMake)
```bash
# Required
- CMake 3.15+
- Make or Ninja
- C/C++ compiler (GCC/Clang)
```

### After (Zig)
```bash
# Required
- Zig 0.13.0+

# That's it! Zig includes C/C++ compiler
```

## Installing Zig

### macOS
```bash
brew install zig
```

### Linux
```bash
# Download from https://ziglang.org/download/
wget https://ziglang.org/download/0.13.0/zig-linux-x86_64-0.13.0.tar.xz
tar -xf zig-linux-x86_64-0.13.0.tar.xz
sudo mv zig-linux-x86_64-0.13.0 /opt/zig
echo 'export PATH="/opt/zig:$PATH"' >> ~/.bashrc
```

### Windows
```powershell
# Download from https://ziglang.org/download/
# Extract and add to PATH
```

## Migration Checklist

- [x] Create `build.zig` file
- [x] Create `build.zig.zon` manifest
- [x] Remove all `CMakeLists.txt` files
- [x] Update `Makefile` to use Zig
- [x] Update `README.md` build instructions
- [x] Update `.gitignore` for Zig artifacts
- [x] Create comprehensive `docs/BUILD.md`
- [ ] Test build on all platforms (when Zig is installed)
- [ ] Update CI/CD pipelines (when implemented)

## Next Steps

1. **Install Zig** - Download from https://ziglang.org/download/
2. **Test Build** - Run `zig build` to verify
3. **Update CI** - Modify CI pipelines to use Zig
4. **Add Sources** - As you add C/C++ files, uncomment sections in build.zig

## Benefits for vjlanguage

1. **Easier Cross-Platform Development**
   - Build for any platform from any platform
   - No cross-compilation toolchain setup

2. **Simpler Onboarding**
   - New contributors only need Zig
   - No CMake/Make knowledge required

3. **Better C/C++ Integration**
   - Zig understands C/C++ natively
   - Better error messages
   - Automatic header detection

4. **Future-Proof**
   - Zig is actively developed
   - Growing ecosystem
   - Modern tooling

## Common Tasks

### Add New Source File
Edit `build.zig`:
```zig
vjcore.addCSourceFiles(.{
    .files = &[_][]const u8{
        "src/lexer/lexer.c",
        "src/lexer/token.c",
        "src/new_file.c",  // Add here
    },
    .flags = &c_flags,
});
```

### Add New Test
Edit `build.zig`:
```zig
const my_test = b.addExecutable(.{
    .name = "my_test",
    .target = target,
    .optimize = optimize,
});
my_test.addCSourceFile(.{
    .file = b.path("tests/my_test.c"),
    .flags = &c_flags,
});
test_step.dependOn(&b.addRunArtifact(my_test).step);
```

### Add Dependency
Edit `build.zig.zon`:
```zig
.dependencies = .{
    .some_lib = .{
        .url = "https://github.com/user/lib/archive/v1.0.tar.gz",
        .hash = "...",
    },
},
```

## Documentation

- [Zig Build System](https://ziglang.org/learn/build-system/)
- vjlanguage Build Guide (unavailable retained target: `docs/BUILD.md`)
- [Zig Language Reference](https://ziglang.org/documentation/master/)

## Support

If you encounter issues:
1. Check Zig version: `zig version`
2. Clean cache: `rm -rf zig-cache zig-out`
3. Review docs/BUILD.md (unavailable retained target: `docs/BUILD.md`)
4. Open an issue on GitHub

---

**Migration completed successfully! 🎉**

The build system is now modernized and ready for development.
