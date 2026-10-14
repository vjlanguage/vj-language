# Native Linker API Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Complete C++20 API documentation for the VJ language native linker, covering
all phases 1-6. Include the `.hpp` headers directly and compile embedding
translation units as C++20.

## Table of Contents

1. [Quick Start](#quick-start)
2. [Core API (Phases 1-2)](#core-api)
3. [LLD Integration (Phase 4)](#lld-integration)
4. [Advanced Features (Phase 5)](#advanced-features)
5. [Diagnostics (Phase 6)](#diagnostics)
6. [Error Handling](#error-handling)
7. [Platform Notes](#platform-notes)
8. [Performance Notes](#performance-notes)

---

## Quick Start

```cpp
#include "vj/native_codegen.hpp"
#include "vj/linker_diagnostics.hpp"

// Create a linker for the host platform
NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);

// Set up inputs and output
native_linker_set_output(linker, "my_program");
native_linker_add_object(linker, "main.o");
native_linker_add_object(linker, "utils.o");
native_linker_add_shared_lib(linker, "c");

// Optional: configure features
native_linker_set_pie(linker, true);
native_linker_set_lto(linker, LTO_MODE_THIN);
native_linker_set_debug_info(linker, DEBUG_INFO_FULL);

// Link
char* error = NULL;
bool success = native_linker_link(linker, &error);
if (!success) {
    fprintf(stderr, "Link failed: %s\n", error);
    free(error);
}

// Cleanup
native_linker_destroy(linker);
```

---

## Core API

### Platforms

```cpp
typedef enum {
    NATIVE_PLATFORM_LINUX_X64,   // Linux x86-64 (ELF)
    NATIVE_PLATFORM_LINUX_ARM64, // Linux ARM64 (ELF)
    NATIVE_PLATFORM_MACOS_X64,   // macOS x86-64 (Mach-O)
    NATIVE_PLATFORM_MACOS_ARM64, // macOS ARM64 / Apple Silicon (Mach-O)
    NATIVE_PLATFORM_WINDOWS_X64, // Windows x86-64 (PE/COFF)
    NATIVE_PLATFORM_HOST,        // Current host platform (auto-detect)
} NativePlatform;
```

### Lifecycle

#### `native_linker_create`
```cpp
NativeLinker* native_linker_create(NativePlatform platform);
```
Creates a new linker instance for the specified platform.

- **Parameters**: `platform` — target platform
- **Returns**: New `NativeLinker*`, or `NULL` on allocation failure
- **Thread safety**: Each instance is independent; not thread-safe
- **Notes**: Use `NATIVE_PLATFORM_HOST` for the current machine

#### `native_linker_destroy`
```cpp
void native_linker_destroy(NativeLinker* linker);
```
Destroys a linker instance and frees all associated resources.

- **Parameters**: `linker` — may be `NULL` (safe no-op)
- **Thread safety**: Must not be called concurrently with other operations on the same linker

---

### Input Files

#### `native_linker_add_object`
```cpp
void native_linker_add_object(NativeLinker* linker, const char* path);
```
Adds an object file (`.o`) to the link.

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `path` — path to the object file (copied internally)
- **Notes**: File existence is validated at link time, not here

#### `native_linker_add_archive`
```cpp
void native_linker_add_archive(NativeLinker* linker, const char* path);
```
Adds a static archive (`.a` / `.lib`) to the link.

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `path` — path to the archive file

#### `native_linker_add_shared_lib`
```cpp
void native_linker_add_shared_lib(NativeLinker* linker, const char* name);
```
Adds a shared library by name (without `lib` prefix or extension).

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `name` — library name, e.g., `"c"` for `libc.so`
- **Example**: `native_linker_add_shared_lib(linker, "pthread");`

#### `native_linker_add_library_path`
```cpp
void native_linker_add_library_path(NativeLinker* linker, const char* path);
```
Adds a directory to the library search path.

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `path` — directory path to search for libraries

#### `native_linker_add_rpath`
```cpp
void native_linker_add_rpath(NativeLinker* linker, const char* path);
```
Adds a runtime library search path (embedded in the output).

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `path` — runtime path, supports `$ORIGIN` on Linux
- **Platform**: Linux and macOS only

---

### Output Configuration

#### `native_linker_set_output`
```cpp
void native_linker_set_output(NativeLinker* linker, const char* path);
```
Sets the output file path.

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `path` — output file path (e.g., `"a.out"`, `"libfoo.so"`)

#### `native_linker_set_entry`
```cpp
void native_linker_set_entry(NativeLinker* linker, const char* symbol);
```
Sets the program entry point symbol.

- **Parameters**:
  - `linker` — linker instance (NULL-safe)
  - `symbol` — entry symbol name (default: `"main"` or `"_main"` on macOS)

---

### Linking Modes

#### `native_linker_set_shared`
```cpp
void native_linker_set_shared(NativeLinker* linker, bool shared);
```
Enables shared library output (`.so` / `.dylib` / `.dll`).

#### `native_linker_set_pie`
```cpp
void native_linker_set_pie(NativeLinker* linker, bool pie);
```
Enables Position Independent Executable output.

#### `native_linker_set_static`
```cpp
void native_linker_set_static(NativeLinker* linker, bool static_link);
```
Enables fully static linking (no shared library dependencies).

#### `native_linker_set_verbose`
```cpp
void native_linker_set_verbose(NativeLinker* linker, bool verbose);
```
Enables verbose output during linking.

#### `native_linker_set_strip`
```cpp
void native_linker_set_strip(NativeLinker* linker, bool strip);
```
Strips symbols from the output binary.

---

### Execute Linking

#### `native_linker_link`
```cpp
bool native_linker_link(NativeLinker* linker, char** error_out);
```
Executes the link operation using LLD.

- **Parameters**:
  - `linker` — configured linker instance
  - `error_out` — if not NULL, receives an error message on failure (caller must `free()`)
- **Returns**: `true` on success, `false` on failure
- **Notes**: Requires at least one object file and output path set

---

## LLD Integration

The linker uses [LLVM's LLD](https://lld.llvm.org/) as the underlying linker backend. LLD is selected automatically based on the target platform:

| Platform | LLD Backend |
|----------|-------------|
| Linux | `ld.lld` (ELF linker) |
| macOS | `ld64.lld` (Mach-O linker) |
| Windows | `lld-link` (COFF/PE linker) |
| WASM | `wasm-ld` (WebAssembly linker) |

LLD integration is transparent — all configuration happens through the `NativeLinker` API.

---

## Advanced Features

### 5.1 Link-Time Optimization (LTO)

LTO performs whole-program optimization by deferring optimization to link time.

```cpp
typedef enum {
    LTO_MODE_OFF,   // Disable LTO (default)
    LTO_MODE_FULL,  // Full LTO: slower compile, best optimization
    LTO_MODE_THIN,  // ThinLTO: fast, parallelizable, good optimization  
} LTOMode;

void native_linker_set_lto(NativeLinker* linker, LTOMode mode);
LTOMode native_linker_get_lto_mode(NativeLinker* linker);
```

**Guidelines**:
- Use `LTO_MODE_THIN` for development builds (fast, good optimization)
- Use `LTO_MODE_FULL` for release builds where compile time is acceptable
- Requires all object files compiled with `-flto` or equivalent

**Example**:
```cpp
native_linker_set_lto(linker, LTO_MODE_THIN);
```

---

### 5.2 Incremental Linking

Re-uses previous link results to speed up incremental builds.

```cpp
void native_linker_set_incremental(NativeLinker* linker, bool incremental);
void native_linker_set_cache_dir(NativeLinker* linker, const char* dir);
bool native_linker_is_incremental(NativeLinker* linker);
const char* native_linker_get_cache_dir(NativeLinker* linker);
```

**Example**:
```cpp
native_linker_set_incremental(linker, true);
native_linker_set_cache_dir(linker, ".link-cache");
```

---

### 5.3 Custom Linker Scripts

Allows fine-grained control over section placement and memory layout.

```cpp
void native_linker_set_linker_script(NativeLinker* linker, const char* script_path);
const char* native_linker_get_linker_script(NativeLinker* linker);
```

**Example** (`layout.ld`):
```
SECTIONS {
    .text 0x10000 : { *(.text) }
    .data 0x20000 : { *(.data) }
}
```

```cpp
native_linker_set_linker_script(linker, "layout.ld");
```

---

### 5.4 Dead Code Elimination

Removes unreachable functions and data to reduce output size.

```cpp
void native_linker_set_gc_sections(NativeLinker* linker, bool enable);
void native_linker_set_print_gc_stats(NativeLinker* linker, bool enable);
bool native_linker_is_gc_sections(NativeLinker* linker);
bool native_linker_is_print_gc_stats(NativeLinker* linker);
```

**Notes**:
- Requires code compiled with `-ffunction-sections -fdata-sections`
- Can significantly reduce binary size

**Example**:
```cpp
native_linker_set_gc_sections(linker, true);
native_linker_set_print_gc_stats(linker, true);  // Print eliminated sections
```

---

### 5.5 Debug Information

Controls debug symbol generation.

```cpp
typedef enum {
    DEBUG_INFO_NONE,  // Strip all debug info
    DEBUG_INFO_LINE,  // Line number info only (smaller)
    DEBUG_INFO_FULL,  // Full debug info (DWARF)
} DebugInfoLevel;

void native_linker_set_debug_info(NativeLinker* linker, DebugInfoLevel level);
void native_linker_set_split_debug(NativeLinker* linker, bool enable);
void native_linker_set_dwarf_version(NativeLinker* linker, int version);

DebugInfoLevel native_linker_get_debug_info(NativeLinker* linker);
bool native_linker_is_split_debug(NativeLinker* linker);
int native_linker_get_dwarf_version(NativeLinker* linker);
```

**DWARF versions**: 2, 3, 4, 5 (recommend 4 or 5)

**Split debug** (`.dSYM` on macOS, `.pdb` on Windows) separates debug info into external files for smaller deployment binaries.

**Example**:
```cpp
native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
native_linker_set_dwarf_version(linker, 5);
native_linker_set_split_debug(linker, true);
```

---

### 5.6 Security Features

Enables hardening features in the output binary.

```cpp
void native_linker_set_stack_protector(NativeLinker* linker, bool enable);
void native_linker_set_relro(NativeLinker* linker, bool full);
void native_linker_set_nx(NativeLinker* linker, bool enable);
void native_linker_set_fortify(NativeLinker* linker, bool enable);
```

| Feature | Description | Platform |
|---------|-------------|----------|
| Stack Protector | Detects stack smashing attacks | All |
| RELRO | Read-only relocations after startup | Linux |
| NX/DEP | Non-executable stack/heap | All |
| FORTIFY | Buffer overflow detection | Linux |

**Recommended security profile**:
```cpp
native_linker_set_stack_protector(linker, true);
native_linker_set_relro(linker, true);   // true = full RELRO
native_linker_set_nx(linker, true);
native_linker_set_fortify(linker, true);
native_linker_set_pie(linker, true);
```

---

### 5.7 Library Versioning

Controls shared library version information.

```cpp
void native_linker_set_soname(NativeLinker* linker, const char* soname);           // Linux
void native_linker_set_compatibility_version(NativeLinker* linker, const char* v); // macOS
void native_linker_set_current_version(NativeLinker* linker, const char* v);       // macOS

const char* native_linker_get_soname(NativeLinker* linker);
const char* native_linker_get_compat_version(NativeLinker* linker);
const char* native_linker_get_current_version(NativeLinker* linker);
```

**Linux example** (for `libfoo.so.1.2.3`):
```cpp
native_linker_set_shared(linker, true);
native_linker_set_output(linker, "libfoo.so.1.2.3");
native_linker_set_soname(linker, "libfoo.so.1");  // Embedded soname
```

**macOS example** (for `libfoo.1.2.3.dylib`):
```cpp
native_linker_set_shared(linker, true);
native_linker_set_output(linker, "libfoo.dylib");
native_linker_set_current_version(linker, "1.2.3");
native_linker_set_compatibility_version(linker, "1.0.0");
```

---

### 5.8 macOS Frameworks

Links against macOS frameworks.

```cpp
void native_linker_add_framework(NativeLinker* linker, const char* name);
void native_linker_add_framework_path(NativeLinker* linker, const char* path);

const char** native_linker_get_frameworks(NativeLinker* linker, size_t* count);
const char** native_linker_get_framework_paths(NativeLinker* linker, size_t* count);
```

**Example**:
```cpp
#ifdef __APPLE__
native_linker_add_framework(linker, "Foundation");
native_linker_add_framework(linker, "Cocoa");
native_linker_add_framework_path(linker, "/Library/Frameworks");
#endif
```

---

### 5.9 Universal Binaries (macOS)

Creates fat binaries containing multiple architectures.

```cpp
void native_linker_add_architecture(NativeLinker* linker, const char* arch);  // "x86_64", "arm64"
void native_linker_set_create_universal(NativeLinker* linker, bool enable);

const char** native_linker_get_architectures(NativeLinker* linker, size_t* count);
bool native_linker_is_create_universal(NativeLinker* linker);
```

**Example**:
```cpp
#ifdef __APPLE__
native_linker_add_architecture(linker, "x86_64");
native_linker_add_architecture(linker, "arm64");
native_linker_set_create_universal(linker, true);
#endif
```

---

## Diagnostics

The diagnostics subsystem provides rich error reporting, symbol resolution tracking, link maps, and statistics.

### 6.1 Enhanced Error Messages

```cpp
#include "vj/linker_diagnostics.hpp"

typedef enum {
    LINKER_ERROR_UNDEFINED_SYMBOL,
    LINKER_ERROR_DUPLICATE_SYMBOL,
    LINKER_ERROR_FILE_NOT_FOUND,
    LINKER_ERROR_FORMAT_MISMATCH,
    LINKER_ERROR_ARCH_MISMATCH,
    LINKER_ERROR_RELOCATION_ERROR,
    LINKER_ERROR_CIRCULAR_DEPENDENCY,
    LINKER_ERROR_LIBRARY_NOT_FOUND,
    LINKER_ERROR_UNKNOWN,
} LinkerErrorType;
```

#### `linker_error_create`
```cpp
LinkerError* linker_error_create(LinkerErrorType type, const char* message);
```
Creates a new error with optional context, suggestions, and related symbols.

#### `linker_error_add_context`
```cpp
void linker_error_add_context(LinkerError* error, const char* symbol,
                               const char* file, int line);
```
Adds source location context to the error.

#### `linker_error_add_suggestion`
```cpp
void linker_error_add_suggestion(LinkerError* error, const char* suggestion);
```
Adds a fix suggestion (e.g., "Did you mean `foo_func`?").

#### `linker_error_add_related`
```cpp
void linker_error_add_related(LinkerError* error, const char* related_symbol);
```
Adds a related symbol for context (e.g., similar symbols for typo detection).

#### `linker_error_format`
```cpp
char* linker_error_format(const LinkerError* error);
```
Formats the error into a human-readable string (caller must `free()`).

#### `linker_error_free`
```cpp
void linker_error_free(LinkerError* error);
```
Frees a `LinkerError` and all its associated memory.

---

### 6.2 Symbol Resolution Reports

Tracks which symbols were resolved, from where, and what referenced them.

```cpp
SymbolResolutionReport* symbol_report_create(void);
void symbol_report_add(SymbolResolutionReport* report, const char* symbol,
                        SymbolSourceType source, const char* file);
void symbol_report_add_reference(SymbolResolutionReport* report,
                                  const char* symbol, const char* referenced_by);
void symbol_report_print(const SymbolResolutionReport* report);
void symbol_report_free(SymbolResolutionReport* report);
```

**Symbol source types**:
```cpp
typedef enum {
    SYMBOL_SOURCE_OBJECT,      // From an object file (.o)
    SYMBOL_SOURCE_ARCHIVE,     // From a static archive (.a)
    SYMBOL_SOURCE_SHARED_LIB,  // From a shared library (.so/.dylib)
    SYMBOL_SOURCE_WEAK_DEFAULT, // Weak symbol with default value
} SymbolSourceType;
```

**Example**:
```cpp
SymbolResolutionReport* report = symbol_report_create();
symbol_report_add(report, "malloc", SYMBOL_SOURCE_SHARED_LIB, "libc.so.6");
symbol_report_print(report);
symbol_report_free(report);
```

---

### 6.3 Link Maps

Generates a link map showing memory layout of the output.

```cpp
LinkMap* link_map_create(const char* output_file);

void link_map_add_section(LinkMap* map, const char* name, uint64_t addr,
                           uint64_t size, const char* source);
void link_map_add_symbol(LinkMap* map, const char* name, uint64_t addr,
                          uint64_t size, const char* section, const char* source);

void link_map_write(const LinkMap* map, const char* filename);
void link_map_print_summary(const LinkMap* map);
void link_map_free(LinkMap* map);
```

**Example**:
```cpp
LinkMap* map = link_map_create("program");
link_map_add_section(map, ".text", 0x1000, 0x5000, "main.o");
link_map_add_symbol(map, "main", 0x1000, 0x200, ".text", "main.o");
link_map_write(map, "program.map");
link_map_free(map);
```

---

### 6.4 Verbose Output Control

```cpp
typedef enum {
    VERBOSE_LEVEL_SILENT  = 0,  // No output
    VERBOSE_LEVEL_NORMAL  = 1,  // Errors and warnings only
    VERBOSE_LEVEL_VERBOSE = 2,  // Progress messages
    VERBOSE_LEVEL_DEBUG   = 3,  // Full debug output
} VerboseLevel;

void linker_verbose_set_level(VerboseLevel level);
VerboseLevel linker_verbose_get_level(void);
void linker_verbose_log(VerboseLevel level, const char* format, ...);
```

**Integration with NativeLinker**:
```cpp
void linker_set_verbose_level(NativeLinker* linker, VerboseLevel level);
```

---

### 6.5 Linker Statistics

Collects timing, symbol, and size data during the link process.

```cpp
LinkerStatistics* linker_stats_create(void);
void linker_stats_start_timer(LinkerStatistics* stats);
void linker_stats_mark_phase(LinkerStatistics* stats, const char* phase);
void linker_stats_add_object(LinkerStatistics* stats, uint64_t size);
void linker_stats_add_symbols(LinkerStatistics* stats, size_t defined,
                               size_t undefined, size_t weak);
void linker_stats_set_output(LinkerStatistics* stats, uint64_t size);
void linker_stats_set_eliminated(LinkerStatistics* stats, uint64_t size);
void linker_stats_print(const LinkerStatistics* stats);
void linker_stats_free(LinkerStatistics* stats);
```

The `LinkerStatistics` struct contains:
- `total_time`, `read_time`, `resolve_time`, `link_time`, `write_time` — timing phases
- `object_count`, `archive_count` — input counts
- `total_symbols`, `defined_symbols`, `undefined_symbols`, `weak_symbols` — symbol stats
- `input_size`, `output_size`, `eliminated_size` — size metrics
- `peak_memory` — peak memory usage

---

### 6.7 Warning System

```cpp
typedef enum {
    LINKER_WARNING_DUPLICATE_SYMBOL,
    LINKER_WARNING_MISSING_LIBRARY_PATH,
    LINKER_WARNING_ARCH_MISMATCH,
    LINKER_WARNING_EXCESSIVE_SIZE,
    LINKER_WARNING_UNUSED_SYMBOL,
    LINKER_WARNING_WEAK_OVERRIDE,
    LINKER_WARNING_DEPRECATED_FLAG,
} LinkerWarningType;

LinkerWarningSystem* linker_warnings_create(void);
void linker_warnings_enable(LinkerWarningSystem* system, LinkerWarningType type, bool enable);
void linker_warnings_add(LinkerWarningSystem* system, LinkerWarningType type,
                          const char* message, const char* file, const char* symbol);
void linker_warnings_print(const LinkerWarningSystem* system);
bool linker_warnings_has_errors(const LinkerWarningSystem* system);
void linker_warnings_free(LinkerWarningSystem* system);
```

**Integration with NativeLinker**:
```cpp
void linker_enable_warnings(NativeLinker* linker, bool enable);
void linker_set_warnings_as_errors(NativeLinker* linker, bool enable);
LinkerWarningSystem* linker_get_warnings(NativeLinker* linker);
```

**Example (treat warnings as errors)**:
```cpp
linker_set_warnings_as_errors(linker, true);
```

---

### Getting Diagnostics After Linking

After calling `native_linker_link()`, retrieve diagnostics results:

```cpp
// Symbol resolution report
SymbolResolutionReport* report = linker_get_symbol_report(linker);

// Link map
LinkMap* map = linker_get_link_map(linker);

// Statistics
LinkerStatistics* stats = linker_get_statistics(linker);

// Warnings
LinkerWarningSystem* warnings = linker_get_warnings(linker);
```

---

## Error Handling

All API functions that accept a `NativeLinker*` handle NULL safely (no-op or safe default return).

Accessor functions return:
- `NULL` for pointer types
- `false` for boolean types  
- `LTO_MODE_OFF` / `DEBUG_INFO_NONE` for enum types
- `0` for integer/size types

**Pattern for robust error handling**:
```cpp
NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
if (!linker) {
    fprintf(stderr, "Failed to create linker (out of memory?)\n");
    return -1;
}

// ... configure ...

char* error = NULL;
bool ok = native_linker_link(linker, &error);
if (!ok) {
    fprintf(stderr, "Link error: %s\n", error ? error : "(unknown)");
    free(error);
    native_linker_destroy(linker);
    return -1;
}

native_linker_destroy(linker);
```

---

## Platform Notes

### Linux

- Uses the ELF linker (`ld.lld`)
- RELRO, FORTIFY, stack protector all supported
- `$ORIGIN` in rpaths for relative shared library paths
- soname for `.so.major.minor.patch` versioning

### macOS

- Uses the Mach-O linker (`ld64.lld`)
- Frameworks: `-framework FrameworkName`
- Universal binaries: `x86_64` + `arm64`
- Current/compatibility version for dylib versioning
- `.dSYM` bundles for split debug info

### Windows

- Uses the PE/COFF linker (`lld-link`)
- No RELRO (uses Guard CF, DEP)
- Import libraries (`.lib`) for DLL linking
- PDB files for debug info

---

## Performance Notes

From benchmarks on macOS ARM64 (ReleaseFast mode):

| Operation | Throughput |
|-----------|-----------|
| Create/destroy linker | ~824K ops/sec |
| Add object files | ~13.7M ops/sec |
| Add shared libraries | ~13.6M ops/sec |
| Set boolean flags | ~317M ops/sec |
| Create LinkerError | ~4.9M ops/sec |
| Add error context | ~7.2M ops/sec |
| Add symbol to report | ~5.9M ops/sec |

**Scaling** (object files):

| Count | Time (ms) | Per-object (ms) |
|-------|-----------|-----------------|
| 10 | 0.01 | 0.0008 |
| 100 | 0.03 | 0.0003 |
| 500 | 0.14 | 0.0003 |
| 1000 | 0.26 | 0.0003 |
| 5000 | 1.34 | 0.0003 |

**Memory**: ~37.7 KB for 500-object project (negligible).

Configuration overhead is negligible — total linker setup for a 500-object project with full features (LTO, debug, security, GC sections) takes **~0.20ms**.

---

## Complete Example

```cpp
#include "vj/native_codegen.hpp"
#include "vj/linker_diagnostics.hpp"
#include <stdio.h>
#include <stdlib.h>

int link_project(const char** objects, size_t obj_count, const char* output) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    if (!linker) return -1;
    
    // --- Output ---
    native_linker_set_output(linker, output);
    
    // --- Inputs ---
    for (size_t i = 0; i < obj_count; i++) {
        native_linker_add_object(linker, objects[i]);
    }
    native_linker_add_shared_lib(linker, "c");
    native_linker_add_shared_lib(linker, "m");
    native_linker_add_library_path(linker, "/usr/lib");
    native_linker_add_rpath(linker, "$ORIGIN/../lib");
    
    // --- Optimization ---
    native_linker_set_pie(linker, true);
    native_linker_set_lto(linker, LTO_MODE_THIN);
    native_linker_set_gc_sections(linker, true);
    
    // --- Debug ---
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_dwarf_version(linker, 5);
    
    // --- Security ---
    native_linker_set_stack_protector(linker, true);
    native_linker_set_relro(linker, true);
    native_linker_set_nx(linker, true);
    native_linker_set_fortify(linker, true);
    
    // --- Diagnostics ---
    linker_enable_diagnostics(linker, true);
    linker_set_warnings_as_errors(linker, false);
    linker_enable_warnings(linker, true);
    
    // --- Link ---
    char* error = NULL;
    bool ok = native_linker_link(linker, &error);
    
    if (!ok) {
        fprintf(stderr, "Linking failed: %s\n", error ? error : "unknown");
        free(error);
    } else {
        // Print stats
        LinkerStatistics* stats = linker_get_statistics(linker);
        if (stats) {
            linker_stats_print(stats);
        }
        
        // Print warnings  
        LinkerWarningSystem* warnings = linker_get_warnings(linker);
        if (warnings) {
            linker_warnings_print(warnings);
        }
    }
    
    native_linker_destroy(linker);
    return ok ? 0 : -1;
}
```
