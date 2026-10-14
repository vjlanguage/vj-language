# VJ Language C++ Migration - Build System and CI/CD

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 🛠️ Build-System Updates

### Current Status
- **Build tool**: Zig build system (`build.zig`)
- **Compiler**: C/C++ with GCC/Clang
- **C standard**: C11 (`.c` / `.h`)
- **C++ standard**: C++20 (`.cpp` / `.hpp`, `-std=c++20`)

### Dual-Track C / C++ Sources

During migration, some modules under `src/` retain both a C rollback path and a C++ implementation. `build.zig` selects which side to compile through `-Dcpp20_*` switches, for example:

| Switch | Default | Description |
|------|------|------|
| `cpp20_ir` | `true` | `ir_builder.cpp` vs `ir_builder.c` |
| `cpp20_repl` / `use_cpp_repl` | `true` | `repl/*.cpp` vs `repl/*.c` |
| `cpp20_parser` | `true` | C++ parser path |

When a C++ switch is disabled, the corresponding `.c` file is still compiled for rollback. The C rollback path may be removed after W20 release sign-off.

**Note**: Edit only source files on the active build track; files on the other track do not enter the binary (see `src/repl/README.md`).

### Migration Goals
- **C standard**: Keep C11 for backward compatibility.
- **C++ standard**: C++20 for new features.
- **Standard library**: C++20 standard library.
- **Build consistency**: Support Zig, CMake, and make.

---

## 📦 Complete Build.zig Configuration

```zig
// build.zig - complete C/C++ mixed build

const std = @import("std");
const builtin = @import("builtin");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});

    // ============ compiler flags ============
    
    var c_flags = std.ArrayList([]const u8).init(b.allocator);
    defer c_flags.deinit();
    
    c_flags.append("-std=c11") catch unreachable;
    c_flags.append("-fPIC") catch unreachable;
    c_flags.append("-Wall") catch unreachable;
    c_flags.append("-Wextra") catch unreachable;
    c_flags.append("-Wpedantic") catch unreachable;
    c_flags.append("-D_GNU_SOURCE") catch unreachable;  // POSIX extensions
    
    if (optimize == .Debug) {
        c_flags.append("-g") catch unreachable;
        c_flags.append("-O0") catch unreachable;
        c_flags.append("-fsanitize=address") catch unreachable;  // AddressSanitizer
    } else {
        c_flags.append("-O3") catch unreachable;
        c_flags.append("-DNDEBUG") catch unreachable;
    }
    
    var cpp_flags = std.ArrayList([]const u8).init(b.allocator);
    defer cpp_flags.deinit();
    
    cpp_flags.append("-std=c++20") catch unreachable;
    cpp_flags.append("-fPIC") catch unreachable;
    cpp_flags.append("-Wall") catch unreachable;
    cpp_flags.append("-Wextra") catch unreachable;
    cpp_flags.append("-Wpedantic") catch unreachable;
    cpp_flags.append("-fno-rtti") catch unreachable;     // disable RTTI (optional)
    cpp_flags.append("-fno-exceptions") catch unreachable;  // when using error codes
    // OR cpp_flags.append("-fexceptions") catch unreachable;  // when using exceptions
    
    if (optimize == .Debug) {
        cpp_flags.append("-g") catch unreachable;
        cpp_flags.append("-O0") catch unreachable;
        cpp_flags.append("-fsanitize=address") catch unreachable;
    } else {
        cpp_flags.append("-O3") catch unreachable;
        cpp_flags.append("-DNDEBUG") catch unreachable;
    }

    // ============ main executable ============
    
    var exe = b.addExecutable(.{
        .name = "vj",
        .root_source_file = b.path("src/main.zig"),
        .target = target,
        .optimize = optimize,
    });

    // C source files (migrated incrementally)
    const c_sources = &.{
        // Runtime (retain C temporarily)
        "runtime/memory.c",
        "runtime/gc.c",
        "runtime/allocator.c",
    };
    
    exe.addCSourceFiles(.{
        .root = b.path("src"),
        .files = c_sources,
        .flags = c_flags.items,
    });

    // C++ source files (new)
    const cpp_sources = &.{
        // Utils (week 2)
        "utils/string.cpp",
        "utils/arena.cpp",
        
        // Parser and Lexer (weeks 3-4)
        "lexer/lexer.cpp",
        "parser/parser.cpp",
        "parser/ast.cpp",
        
        // Per-module interop (gated by -Dcpp20_* flags)
        "utils/arena_interop.cpp",
        "lexer/lexer_interop.cpp",
    };
    
    exe.addCSourceFiles(.{
        .root = b.path("src"),
        .files = cpp_sources,
        .flags = cpp_flags.items,
    });

    // include directories
    exe.addIncludePath(b.path("include"));
    
    // linked libraries
    exe.linkLibC();
    exe.linkLibCpp();
    
    // platform-specific settings
    switch (target.result.os.tag) {
        .linux => {
            exe.linkSystemLibrary("pthread");
            exe.linkSystemLibrary("m");
        },
        .macos => {
            exe.linkFramework("CoreFoundation");
            exe.linkSystemLibrary("pthread");
        },
        .windows => {
            exe.linkSystemLibrary("kernel32");
            exe.linkSystemLibrary("msvcrt");
        },
        else => {},
    }

    b.installArtifact(exe);

    // ============ tests ============
    
    var tests = b.addTest(.{
        .root_source_file = b.path("tests/test_main.zig"),
        .target = target,
        .optimize = optimize,
    });
    
    // Tests also need to link C/C++.
    tests.addCSourceFiles(.{
        .root = b.path("src"),
        .files = c_sources,
        .flags = c_flags.items,
    });
    
    tests.addCSourceFiles(.{
        .root = b.path("src"),
        .files = cpp_sources,
        .flags = cpp_flags.items,
    });
    
    tests.addIncludePath(b.path("include"));
    tests.linkLibC();
    tests.linkLibCpp();

    const test_step = b.step("test", "Run all tests");
    test_step.dependOn(&b.addRunArtifact(tests).step);

    // ============ benchmarks ============
    
    var bench = b.addExecutable(.{
        .name = "vj-bench",
        .root_source_file = b.path("benchmarks/main.zig"),
        .target = target,
        .optimize = .ReleaseFast,  // use ReleaseFast for benchmarks
    });
    
    bench.addCSourceFiles(.{
        .root = b.path("src"),
        .files = c_sources,
        .flags = c_flags.items,
    });
    
    bench.addCSourceFiles(.{
        .root = b.path("src"),
        .files = cpp_sources,
        .flags = cpp_flags.items,
    });
    
    bench.addIncludePath(b.path("include"));
    bench.linkLibC();
    bench.linkLibCpp();

    b.installArtifact(bench);

    // ============ code checks ============
    
    // clang-format check
    const fmt_check = b.addSystemCommand(&.{
        "clang-format",
        "--dry-run",
        "--Werror",
    });
    
    for (c_sources) |src| {
        var path = std.ArrayList(u8).init(b.allocator);
        defer path.deinit();
        std.fmt.format(path.writer(), "src/{s}", .{src}) catch unreachable;
        fmt_check.addArg(path.items);
    }
    
    for (cpp_sources) |src| {
        var path = std.ArrayList(u8).init(b.allocator);
        defer path.deinit();
        std.fmt.format(path.writer(), "src/{s}", .{src}) catch unreachable;
        fmt_check.addArg(path.items);
    }
    
    const fmt_check_step = b.step("fmt-check", "Check code format");
    fmt_check_step.dependOn(&fmt_check.step);

    // ============ command-line options ============
    
    const run_exe = b.addRunArtifact(exe);
    if (b.args) |args| {
        run_exe.addArgs(args);
    }
    
    const run_step = b.step("run", "Run vj");
    run_step.dependOn(&run_exe.step);
}
```

---

## 🏗️ Makefile Quick Reference

```makefile
# Makefile - quick commands

.PHONY: build test clean benchmark format lint release debug

# Debug build
debug:
	zig build

# Release build
release:
	zig build -Doptimize=ReleaseFast

# Tests
test:
	zig build test

# Benchmarks
benchmark:
	zig build -Doptimize=ReleaseFast -p zig-out/bench
	./zig-out/bench/vj-bench

# Code formatting
format:
	find src include -name "*.c" -o -name "*.h" -o -name "*.cpp" -o -name "*.hpp" | \
		xargs clang-format -i

# Code checks
format-check:
	zig build fmt-check

# Linting
lint: format-check
	clang-tidy src/**/*.cpp -checks=readability-*,performance-* -fix
	cppcheck src/ --enable=all

# Clean
clean:
	rm -rf zig-cache zig-out/ build/

# Full checks
check: test lint benchmark

# Install (copy the binary to a system path)
install: release
	cp $VJ_ARTIFACT_ROOT/bin/vj /usr/local/bin/

.DEFAULT_GOAL := debug
```

---

## 🔄 CI/CD Configuration

### GitHub Actions Workflow

```yaml
# .github/workflows/build.yml

name: Build and Test

on: [push, pull_request]

jobs:
  build:
    runs-on: ${{ matrix.os }}
    strategy:
      matrix:
        os: [ubuntu-latest, macos-latest, windows-latest]
        zig-version: [0.11.0, 0.12.0]
    
    steps:
      - uses: actions/checkout@v3
      
      - name: Setup Zig
        uses: korandoru/setup-zig@v1
        with:
          zig-version: ${{ matrix.zig-version }}
      
      - name: Install dependencies (Linux)
        if: runner.os == 'Linux'
        run: |
          sudo apt-get update
          sudo apt-get install -y clang-format clang-tidy cppcheck
      
      - name: Install dependencies (macOS)
        if: runner.os == 'macOS'
        run: |
          brew install clang-format
      
      - name: Build
        run: zig build
      
      - name: Test
        run: zig build test
      
      - name: Format check
        run: zig build fmt-check
      
      - name: Lint
        run: clang-tidy src/**/*.cpp -checks=readability-*
      
      - name: Benchmark
        run: make benchmark
      
      - name: Upload artifacts
        if: always()
        uses: actions/upload-artifact@v3
        with:
          name: binaries-${{ matrix.os }}
          path: $VJ_ARTIFACT_ROOT/bin/

  coverage:
    runs-on: ubuntu-latest
    
    steps:
      - uses: actions/checkout@v3
      
      - name: Setup Zig
        uses: korandoru/setup-zig@v1
      
      - name: Install coverage tools
        run: |
          sudo apt-get install -y llvm lcov
      
      - name: Build with coverage
        run: |
          CFLAGS="--coverage" CXXFLAGS="--coverage" zig build
      
      - name: Run tests with coverage
        run: zig build test
      
      - name: Generate coverage report
        run: |
          lcov --capture --directory . --output-file coverage.info
          lcov --remove coverage.info '/usr/*' --output-file coverage.info
      
      - name: Upload to Codecov
        uses: codecov/codecov-action@v3
        with:
          files: ./coverage.info
```

---

## 📋 Compilation Checklist

### Pre-Compilation Checks

- [ ] Zig version >= 0.11.0
- [ ] C compiler (GCC or Clang) is available
- [ ] C++20 compiler is available
- [ ] All header paths are correct
- [ ] Dependency libraries are installed

### Compilation Commands

```bash
# Clean old builds
make clean

# Debug build (with AddressSanitizer)
make debug

# Release build (optimized)
make release

# Full verification
make check
```

### Common Compilation Errors

| Error | Cause | Solution |
|------|------|--------|
| `undefined reference to 'std::...'` | C++ standard library is not linked | Add `linkLibCpp()` |
| `conflicting types` | C/C++ mixed incorrectly | Use `extern "C"` |
| `-std=c++20 not recognized` | Compiler version is too old | Upgrade GCC/Clang |
| `memory leak detected` | AddressSanitizer | Run `zig build` and inspect the output |

---

## 🧪 Test Configuration

### Unit-Test Framework

After migration, prefer **Google Test** or **Catch2**:

```cpp
// tests/utils_test.cpp

#include <gtest/gtest.h>
#include "vj/utils/string.hpp"

using namespace vj::utils;

TEST(StringTest, Concatenation) {
    String s1 = "Hello";
    String s2 = " World";
    String result = s1 + s2;
    EXPECT_EQ(result, "Hello World");
}

TEST(StringTest, Length) {
    String s = "test";
    EXPECT_EQ(s.length(), 4);
}

TEST(StringTest, Substring) {
    String s = "hello";
    String sub = s.substr(1, 3);
    EXPECT_EQ(sub, "ell");
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
```

### Sanitizer Checks

```bash
# Enable AddressSanitizer during compilation
export CFLAGS="-fsanitize=address -g"
export CXXFLAGS="-fsanitize=address -g"
zig build

# Detect memory errors automatically while running
$VJ_ARTIFACT_ROOT/bin/vj run test.vj
# Output: AddressSanitizer report, if any
```

---

## 🚀 Release Builds

### Release Checklist

- [ ] All tests pass (`make test`).
- [ ] Code review is complete.
- [ ] Benchmarks pass (no performance regression).
- [ ] Sanitizer checks pass (no leaks).
- [ ] Lint checks pass.
- [ ] Documentation is updated.
- [ ] CHANGELOG is updated.
- [ ] Git tag is created.

### Release Commands

```bash
# Build the final binary
make release

# Verify size and symbols
file $VJ_ARTIFACT_ROOT/bin/vj
strip -s $VJ_ARTIFACT_ROOT/bin/vj  # strip symbols (optional)

# Create the release tag
git tag -a v0.13.0 -m "Release 0.13.0: C++ Migration Complete"

# Push
git push origin v0.13.0
```

---

## 📊 Build-Performance Tracking

### Compile-Time Monitoring

```bash
# Record compile time
time zig build > /dev/null

# Compare C and C++ versions
# Expected: C++ compile time is slightly longer (~5-10%).
```

### Binary-Size Comparison

```bash
# Current C version
ls -lh $VJ_ARTIFACT_ROOT/bin/vj

# Expected: C++ version may be slightly larger (~10-15%).
# Depends on STL usage.
```

### Runtime Performance Benchmarks

```bash
# Run benchmarks
make benchmark

# Compare with the baseline
./compare_benchmarks.py baseline.json current.json

# Acceptable range: ±3%
```

---

## 🔗 Environment Setup

### Development-Environment Recommendations

**Ubuntu/Debian**
```bash
sudo apt-get install -y \
  build-essential \
  git \
  cmake \
  clang \
  clang-format \
  clang-tidy \
  cppcheck \
  gdb \
  valgrind
```

**macOS**
```bash
brew install \
  llvm \
  cmake \
  clang-format \
  cppcheck
```

**VS Code configuration** (`.vscode/c_cpp_properties.json`)
```json
{
  "configurations": [
    {
      "name": "VJ Lang",
      "includePath": ["${workspaceFolder}/include"],
      "defines": [],
      "compilerPath": "/usr/bin/clang++",
      "cStandard": "c11",
      "cppStandard": "c++20",
      "intelliSenseMode": "linux-clang-x64"
    }
  ]
}
```
