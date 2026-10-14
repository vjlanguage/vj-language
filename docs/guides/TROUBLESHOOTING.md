# VJ Language Troubleshooting Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Solutions to common problems and errors in VJ Language

> **Scope: source checkout diagnostics.** Zig, LLVM, compiler, and build-cache
> remedies below apply when building VJ from this repository. A promoted
> portable archive must not require these developer prerequisites. Windows may
> be buildable implementation coverage, but it is not in the current published
> native-release scope.

## Table of Contents

1. [Installation Issues](#installation-issues)
2. [Build Errors](#build-errors)
3. [Runtime Errors](#runtime-errors)
4. [Type Errors](#type-errors)
5. [Memory Issues](#memory-issues)
6. [Performance Problems](#performance-problems)
7. [IDE and Tooling Issues](#ide-and-tooling-issues)
8. [Module and Import Errors](#module-and-import-errors)
9. [Concurrency Issues](#concurrency-issues)
10. [Platform-Specific Issues](#platform-specific-issues)
11. [Getting Help](#getting-help)

---

## Installation Issues

### Zig Not Found

**Problem:** `error: 'zig' command not found`

**Solutions:**

1. **Install Zig:**
   ```bash
   # macOS
   brew install zig
   
   # Linux
   wget https://ziglang.org/download/0.16.0/zig-linux-x86_64-0.16.0.tar.xz
   tar xf zig-linux-x86_64-0.16.0.tar.xz
   export PATH=$PATH:$PWD/zig-linux-x86_64-0.16.0
   
   # Windows
   # Download from https://ziglang.org/download/
   ```

2. **Verify installation:**
   ```bash
   zig version
   # Must print a supported 0.16.x version
   ```

3. **Add to PATH permanently:**
   ```bash
   # Add to ~/.bashrc or ~/.zshrc
   export PATH=$PATH:/path/to/zig
   ```

---

### Version Mismatch

**Problem:** `error: minimum required Zig version is 0.16.0`

**Solution:**
```bash
# Check current version
zig version

# Update Zig to latest
# macOS
brew upgrade zig

# Linux - download new version
wget https://ziglang.org/download/0.16.0/zig-linux-x86_64-0.16.0.tar.xz
```

---

### Build Cache Issues

**Problem:** Strange build errors after updating

**Solution:**
```bash
# Clear build cache
zig build clean

# Remove zig-cache directory
rm -rf zig-cache zig-out

# Rebuild
zig build
```

---

## Build Errors

### Compilation Error: Missing Header

**Problem:** `error: 'vj/xxx.h' file not found`

**Solution:**
1. Ensure you're in the project root directory
2. Check include paths in `build.zig`
3. Verify the header file exists:
   ```bash
   ls include/vj/xxx.h
   ```

---

### Linking Error: Undefined Reference

**Problem:** `error: undefined reference to 'function_name'`

**Solutions:**

1. **Check if source file is in build:**
   ```bash
   # Verify file is listed in build.zig
   rg "function_name" src/**/*.cpp
   ```

2. **Ensure library is linked:**
   ```zig
   // In build.zig, register the C++ source through the owning shared
   // addCompilerCore* source list; project-owned implementation files use .cpp.
   exe.linkLibC();
   // ... add src/module/file.cpp to that owner list
   ```

---

### Error: Too Many Compiler Warnings

**Problem:** Build fails due to `-Werror`

**Solutions:**

1. **Fix the warnings** (recommended)

2. **Temporarily disable for debugging:**
   ```bash
   zig build -Dwarnings=false
   ```

---

### Error: Out of Memory During Build

**Problem:** `error: OutOfMemory`

**Solutions:**

1. **Reduce parallelism:**
   ```bash
   zig build -j1  # Single-threaded
   ```

2. **Increase swap space** (Linux):
   ```bash
   sudo fallocate -l 4G /swapfile
   sudo chmod 600 /swapfile
   sudo mkswap /swapfile
   sudo swapon /swapfile
   ```

---

## Runtime Errors

### Null Pointer Error

**Problem:** `runtime error: null pointer dereference`

**Common Causes:**
- Accessing uninitialized variables
- Using returned null without checking

**Solution:**
```vj
// ❌ Causes error
let user = findUser(id)
println(user.name)  // user might be null

// ✅ Check for null
let user = findUser(id)
if user != null {
    println(user.name)
} else {
    println("User not found")
}
```

---

### Index Out of Bounds

**Problem:** `runtime error: index out of bounds: 5 >= 3`

**Solution:**
```vj
// ❌ Causes error
let arr = [1, 2, 3]
println(arr[5])  // Only indices 0, 1, 2 are valid

// ✅ Check bounds
if index < arr.length {
    println(arr[index])
}

// ✅ Use safe access
let value = arr.at(5)  // Returns null instead of crashing
```

---

### Stack Overflow

**Problem:** `runtime error: stack overflow`

**Common Causes:**
- Infinite recursion
- Very deep recursion

**Solutions:**

1. **Check for base case:**
   ```vj
   // ❌ Missing base case
   func factorial(n: int) -> int {
       return n * factorial(n - 1)  // Never stops!
   }
   
   // ✅ Has base case
   func factorial(n: int) -> int {
       if n <= 1 { return 1 }
       return n * factorial(n - 1)
   }
   ```

2. **Convert to iteration:**
   ```vj
   func factorial(n: int) -> int {
       mut result = 1
       for i = 2; i <= n; i++ {
           result *= i
       }
       return result
   }
   ```

3. **Use tail recursion:**
   ```vj
   func factorial(n: int, acc: int = 1) -> int {
       if n <= 1 { return acc }
       return factorial(n - 1, n * acc)  // Tail call
   }
   ```

---

### Division by Zero

**Problem:** `runtime error: division by zero`

**Solution:**
```vj
// ❌ Might divide by zero
let result = a / b

// ✅ Check first
if b != 0 {
    let result = a / b
} else {
    println("Cannot divide by zero")
}

// ✅ Use default value
let result = b != 0 ? a / b : 0
```

---

## Type Errors

### Type Mismatch

**Problem:** `error: expected 'int' but got 'string'`

**Solution:**
```vj
// ❌ Type mismatch
let x: int = "42"

// ✅ Convert types
let x: int = int("42")

// ✅ Use correct type
let x: string = "42"
```

---

### Cannot Infer Type

**Problem:** `error: cannot infer type of empty array`

**Solution:**
```vj
// ❌ Cannot infer type
let arr = []

// ✅ Provide type annotation
let arr: [int] = []

// ✅ Initialize with values
let arr = [1, 2, 3]  // Type inferred as [int]
```

---

### Generic Type Not Specified

**Problem:** `error: generic type 'T' not specified`

**Solution:**
```vj
// ❌ Missing type argument
let box = Box { value: 42 }

// ✅ Specify type
let box = Box<int> { value: 42 }
```

---

### Incompatible Return Type

**Problem:** `error: function returns 'void' but expected 'int'`

**Solution:**
```vj
// ❌ Missing return
func add(a: int, b: int) -> int {
    let sum = a + b
    // Forgot to return!
}

// ✅ Return value
func add(a: int, b: int) -> int {
    return a + b
}
```

---

## Memory Issues

### Memory Leak

**Problem:** Program uses increasing memory over time

**Diagnosis:**
```bash
# No released memory-profiler CLI exists yet.
# Use platform memory tools or an embedding application that calls the public
# VJ memory-profiler C API.
```

**Common Causes & Solutions:**

1. **Unbounded collections:**
   ```vj,pseudocode
   // ❌ Cache grows forever
   mut cache: Map<string, Data> = Map()
   
   func processRequest(key: string) {
       let data = fetchData(key)
       cache.set(key, data)  // Never removed
   }
   
   // ✅ Limit cache size
   func processRequest(key: string) {
       if cache.size() > MAX_CACHE_SIZE {
           cache.clear()  // Or use LRU eviction
       }
       let data = fetchData(key)
       cache.set(key, data)
   }
   ```

2. **Event listeners not removed:**
   ```vj
   // ❌ Listener never removed
   func setupHandler() {
       emitter.on("event", handler)
   }
   
   // ✅ Remove when done
   func setupHandler() -> () -> void {
       emitter.on("event", handler)
       return () => emitter.off("event", handler)
   }
   ```

---

### Out of Memory

**Problem:** `runtime error: out of memory`

**Solutions:**

1. **Process data in chunks:**
   ```vj
   // ❌ Load all at once
   let data = readFile("huge_file.txt")
   
   // ✅ Stream processing
   let reader = FileReader.open("huge_file.txt")
   while let line = reader.readLine() {
       processLine(line)
   }
   reader.close()
   ```

2. **Use memory-efficient data structures:**
   ```vj
   // ❌ High memory overhead
   let flags: [bool] = Array(1000000).fill(false)
   
   // ✅ Bitset uses 8x less memory
   let flags = BitSet(1000000)
   ```

---

## Performance Problems

### Slow Startup

**Solutions:**

1. **Use release build:**
   ```bash
   zig build -Doptimize=ReleaseFast
   ```

2. **Enable lazy loading:**
   ```vj
   // ❌ Load everything at startup
   import { all } from "huge_module"
   
   // ✅ Import only what's needed
   import { specificFunction } from "huge_module"
   ```

---

### Slow Runtime

**Diagnosis:**
```bash
# No released profiler CLI exists yet.
# Use platform profiling tools or an embedding application that calls the
# public VJ profiler C API.
```

**Common Solutions:**
- See [Performance Guide](../performance/performance-guide.md) for detailed optimization tips
- Check for O(n²) algorithms
- Reduce allocation in hot paths
- Use appropriate data structures

---

### High Memory Usage

**Diagnosis:**
```bash
# No released memory-profiler CLI exists yet. Use platform memory tools or the
# public VJ memory-profiler C API from an embedding application.
```

**Solutions:**
- Clear unused references
- Use streaming for large data
- Process in batches
- Use object pooling

---

## IDE and Tooling Issues

### VS Code Extension Not Working

**Problem:** Syntax highlighting or IntelliSense not working

**Solutions:**

1. **Reinstall extension:**
   - Open Extensions view (Ctrl+Shift+X)
   - Find "VJ Language"
   - Click Uninstall, then Install

2. **Reload window:**
   - Press Ctrl+Shift+P
   - Type "Reload Window"
   - Press Enter

3. **Check extension output:**
   - View → Output
   - Select "VJ Language" from dropdown
   - Look for error messages

---

### Formatter Not Working

**Problem:** Code not formatting on save

**Solutions:**

1. **Check settings:**
   ```json
   {
       "editor.formatOnSave": true,
       "[vj]": {
           "editor.defaultFormatter": "vjlang.vscode-vj"
       }
   }
   ```

2. **Check formatter installation:**
   ```bash
   vj format --version
   ```

---

## Module and Import Errors

### Module Not Found

**Problem:** `error: module 'mymodule' not found`

**Solutions:**

1. **Check file path:**
   ```vj
   // For local modules, use relative path
   import { func } from "./mymodule"       // Same directory
   import { func } from "../other/module"  // Parent directory
   ```

2. **Check vj.toml for dependencies:**
   ```toml
   [dependencies]
   mymodule = "1.0.0"
   ```

3. **Install missing dependencies:**
   ```bash
   vj install
   ```

---

### Circular Import

**Problem:** `error: circular import detected`

**Solutions:**

1. **Restructure modules:**
   ```
   // ❌ Circular dependency
   // a.vj imports from b.vj
   // b.vj imports from a.vj
   
   // ✅ Extract shared code to third module
   // common.vj (shared types/functions)
   // a.vj imports from common.vj
   // b.vj imports from common.vj
   ```

2. **Use interfaces:**
   ```vj
   // ✅ Depend on interfaces, not implementations
   import { Interface } from "./interfaces"
   ```

---

### Export Not Found

**Problem:** `error: 'funcName' is not exported from 'module'`

**Solutions:**

1. **Add export keyword:**
   ```vj
   // ❌ Not exported
   func helper() { }
   
   // ✅ Exported
   export func helper() { }
   ```

2. **Check re-exports in mod.vj:**
   ```vj
   // mod.vj
   export { helper } from "./helpers"
   ```

---

## Concurrency Issues

### Deadlock

**Problem:** Program hangs and doesn't respond

**Diagnosis:**
```bash
# Run with deadlock detection
vj run --detect-deadlock program.vj
```

**Common Causes:**

1. **Lock ordering:**
   ```vj
   // ❌ Potential deadlock
   // Thread 1: lock(a), then lock(b)
   // Thread 2: lock(b), then lock(a)
   
   // ✅ Consistent lock ordering
   // Both threads: lock(a), then lock(b)
   ```

2. **Channel not closed:**
   ```vj
   // ❌ Receiver waits forever
   let ch = Channel<int>()
   async {
       ch.send(1)
       // Forgot to close!
   }
   for value in ch { }  // Waits forever
   
   // ✅ Close channel
   async {
       ch.send(1)
       ch.close()
   }
   ```

---

### Race Condition

**Problem:** Inconsistent results, data corruption

**Diagnosis:**
```bash
# Run with race detector
vj run --race-detect program.vj
```

**Solutions:**

1. **Use synchronization:**
   ```vj
   // ❌ Race condition
   mut counter = 0
   parallel {
       counter++  // Not atomic!
   }
   
   // ✅ Use atomic
   mut counter = Atomic<int>(0)
   parallel {
       counter.increment()
   }
   ```

2. **Use channels for communication:**
   ```vj
   // ✅ Communicate via channels
   let resultCh = Channel<int>()
   async {
       resultCh.send(computeResult())
   }
   let result = resultCh.receive()
   ```

---

## Platform-Specific Issues

### Windows: Line Ending Issues

**Problem:** Files have wrong line endings

**Solution:**
```bash
# Configure Git
git config --global core.autocrlf input

# Fix existing files
git add --renormalize .
```

---

### macOS: Permission Denied

**Problem:** `error: permission denied: /usr/local/bin/vj`

**Solution:**
```bash
# Fix permissions
chmod +x /usr/local/bin/vj

# Or install to user directory
vj install --user
```

---

### Linux: Missing Libraries

**Problem:** `error: libXXX.so not found`

**Solution:**
```bash
# Ubuntu/Debian
sudo apt-get install build-essential

# Fedora/RHEL
sudo dnf groupinstall "Development Tools"

# Arch
sudo pacman -S base-devel
```

---

## Getting Help

### Self-Help Resources

1. **Documentation:**
   - [Language Reference](../reference/language-reference.md)
   - [API Reference](../reference/api-reference.md)
   - [FAQ](FAQ.md)

2. **Error Messages:**
   - VJ provides detailed error messages
   - Read the full message including suggestions

3. **Search Issues:**
   - [GitHub Issues](https://github.com/vjlang/vjlanguage/issues)
   - Search for your error message

### Community Support

1. **Discord Server:** [discord.gg/vjlang](https://discord.gg/vjlang)
2. **GitHub Discussions:** [github.com/vjlang/vjlanguage/discussions](https://github.com/vjlang/vjlanguage/discussions)
3. **Stack Overflow:** Tag questions with `vjlang`

### Filing Bug Reports

Include the following in bug reports:

```markdown
**VJ Version:** `vj --version`
**Zig Version:** `zig version`
**OS:** macOS/Linux/Windows
**Description:** What happened
**Steps to Reproduce:**
1. Step one
2. Step two
**Expected Behavior:** What should happen
**Actual Behavior:** What actually happened
**Error Message:** Full error output
**Minimal Example:** Smallest code that reproduces the issue
```

---

*Last updated: January 2026*
*VJ Language Version: 1.0.0*
