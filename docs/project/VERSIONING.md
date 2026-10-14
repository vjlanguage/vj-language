# Versioning Scheme

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the versioning strategy for the VJ Language project.

This is a reference document for SemVer rules, prerelease labels, and version-policy examples.

The current checked-in Stage 9 release identity is not owned by this file.
Treat `docs/project/RELEASE.md#canonical-version-source-set` as the canonical owner for the live version-source set, and treat the examples below as illustrative policy examples rather than the current checked-in release value.

For the current Stage 9 release status, release identity, public maturity wording, and gate truth, treat `docs/project/RELEASE.md` as the canonical owner instead of this file.

## Table of Contents

- [Overview](#overview)
- [Version Format](#version-format)
- [Version Components](#version-components)
- [Pre-Release Versions](#pre-release-versions)
- [Compatibility](#compatibility)
- [Version Management](#version-management)
- [API Stability](#api-stability)
- [Migration Path](#migration-path)

---

## Overview

VJ Language follows [Semantic Versioning 2.0.0](https://semver.org/) (SemVer) to communicate the nature of changes in each release.

### Principles

1. **Clear Communication**: Version numbers convey meaning
2. **Predictability**: Users know what to expect from version bumps
3. **Stability Promise**: Major versions guarantee compatibility
4. **Evolution**: Allow language to grow while maintaining trust

---

## Version Format

```
MAJOR.MINOR.PATCH[-PRERELEASE][+BUILD]

┌─ MAJOR: Breaking changes
│  ┌─ MINOR: New features (backward compatible)
│  │  ┌─ PATCH: Bug fixes
│  │  │
0. 2. 1 -beta.1 +20260115
        │       │
        │       └─ BUILD: Build metadata (ignored for precedence)
        └─ PRERELEASE: Pre-release identifier
```

### Examples

| Version | Description |
|---------|-------------|
| `0.1.0` | Initial development release |
| `0.2.0` | Second minor release |
| `0.2.1` | Patch release for 0.2.0 |
| `0.3.0-alpha.1` | First alpha of 0.3.0 |
| `0.3.0-beta.1` | First beta of 0.3.0 |
| `0.3.0-rc.1` | Release candidate |
| `1.0.0` | First stable release |
| `1.0.1` | Patch to first stable |
| `1.1.0` | Minor release with new features |
| `2.0.0` | Major release with breaking changes |

---

## Version Components

### MAJOR (X.0.0)

Incremented for **breaking changes**:

- Language syntax changes that break existing code
- Removal of deprecated features
- Changes to public C API
- Changes to standard library that break existing programs
- File format changes (bytecode, packages)

**Examples of breaking changes:**
```vj
// Before 2.0.0
let x = null;  // 'null' keyword

// After 2.0.0  
let x = none;  // Changed to 'none' (breaking!)
```

```c
// Before 2.0.0
VJValue vj_value_create(int type);

// After 2.0.0
VJValue *vj_value_create(VJType type, Arena *arena);  // Breaking!
```

### MINOR (0.X.0)

Incremented for **new features** that are backward compatible:

- New language features (syntax, keywords)
- New standard library functions
- Performance improvements
- New compiler options
- Deprecation of old features (but not removal)

**Examples of minor changes:**
```vj
// 0.3.0 adds pattern matching (new feature)
match value {
    Some(x) => print(x),
    None => print("nothing"),
}
```

```c
// 0.3.0 adds new function (additive)
VJValue *vj_value_from_string(const char *str, Arena *arena);
```

### PATCH (0.0.X)

Incremented for **bug fixes** only:

- Fix compiler bugs
- Fix standard library bugs
- Fix documentation errors
- Security patches

**Examples of patch changes:**
- Fix: Parser crashed on empty function body
- Fix: Memory leak in garbage collector
- Fix: Incorrect error message for type mismatch
- Security: Fix buffer overflow in string handling

---

## Pre-Release Versions

Treat [docs/project/RELEASE.md#canonical-release-maturity-terms](RELEASE.md#canonical-release-maturity-terms) as the canonical owner for public Alpha/Beta/RC/GA wording on the current Stage 9 line.
Treat [docs/project/RELEASE.md#canonical-release-train-order](RELEASE.md#canonical-release-train-order) as the canonical owner for the ordered Stage 9 public release train: `Alpha -> Beta -> RC -> GA`.
For the current Stage 9 line, prerelease labels move forward through that same train and the public line remains `Alpha / early Beta` until the release-owner docs, gate status, and archived evidence change together.

### Alpha (X.Y.Z-alpha.N)

Early public prerelease for implementation validation:
- Major gaps can still exist
- APIs and docs may still change
- Not presented as release-ready or production-ready
- Seeking early feedback on the shape of the line

```
0.3.0-alpha.1  // First alpha
0.3.0-alpha.2  // Second alpha
```

### Beta (X.Y.Z-beta.N)

Broader prerelease for real-user testing:
- The intended product surface is mostly defined
- Launch-blocking work can still change before RC/GA
- Final support commitments can still change before RC/GA
- Not yet public GA

```
0.3.0-beta.1   // First beta
0.3.0-beta.2   // Second beta
```

### Release Candidate (X.Y.Z-rc.N)

Release-candidate prerelease for final launch validation:
- The line is close to GA
- Remaining launch-blocking checklist and evidence must still close explicitly
- Final validation is still in progress
- Not yet public GA

```
0.3.0-rc.1     // First release candidate
0.3.0-rc.2     // Second RC (if needed)
0.3.0          // Final release
```

### Precedence

Pre-release versions have lower precedence than the release:

```
0.3.0-alpha.1 < 0.3.0-alpha.2 < 0.3.0-beta.1 < 0.3.0-rc.1 < 0.3.0
```

---

## Compatibility

### Backward Compatibility

Within a major version, maintain backward compatibility:

| Component | Guarantee |
|-----------|-----------|
| Language syntax | Existing code compiles |
| Standard library | Existing calls work |
| C API | Existing bindings work |
| CLI | Existing scripts work |
| File formats | Old files readable |

### Forward Compatibility

Not guaranteed - older versions may not understand newer features.

### Compatibility Matrix

| Code Written For | Runs On | Works? |
|-----------------|---------|--------|
| 1.0.0 | 1.0.0 | ✅ Yes |
| 1.0.0 | 1.1.0 | ✅ Yes |
| 1.0.0 | 1.9.0 | ✅ Yes |
| 1.0.0 | 2.0.0 | ⚠️ Maybe (check migration) |
| 1.1.0 | 1.0.0 | ❌ No (new features) |
| 2.0.0 | 1.x.x | ❌ No |

---

## Version Management

### Version File

`include/vj/version.hpp`:

```c
#ifndef VJ_VERSION_H
#define VJ_VERSION_H

#define VJ_VERSION_MAJOR 0
#define VJ_VERSION_MINOR 3
#define VJ_VERSION_PATCH 0
#define VJ_VERSION_PRERELEASE "beta.1"

#define VJ_VERSION_STRING "0.3.0-beta.1"

// Numeric version for comparisons
// Format: MMmmPP (major, minor, patch)
#define VJ_VERSION_NUMBER 300

// Version comparison macros
#define VJ_VERSION_AT_LEAST(major, minor, patch) \
    (VJ_VERSION_NUMBER >= ((major) * 10000 + (minor) * 100 + (patch)))

#define VJ_VERSION_IS_PRERELEASE \
    (VJ_VERSION_PRERELEASE[0] != '\0')

#endif // VJ_VERSION_H
```

### Build System

`build.zig`:

```zig
const version = std.SemanticVersion{
    .major = 0,
    .minor = 3,
    .patch = 0,
    .pre = "beta.1",
    .build = null,
};
```

### CLI Output

```bash
$ vj --version
VJ Language 0.3.0-beta.1
  Compiler: zig 0.16.0
  Target: x86_64-linux
  Build: 2026-01-15
```

### Version Checking in Code

```c
#include "vj/version.hpp"

#if VJ_VERSION_AT_LEAST(0, 3, 0)
    // Use new feature from 0.3.0
    use_new_api();
#else
    // Fallback for older versions
    use_old_api();
#endif
```

---

## API Stability

### Stability Levels

| Level | Description | Guarantee |
|-------|-------------|-----------|
| Stable | Production ready | Won't break in minor/patch |
| Unstable | May change | Can break in any release |
| Deprecated | Will be removed | Removed in next major |
| Internal | Implementation detail | Can change anytime |

### Marking Stability

```c
/**
 * @brief Parse a source file.
 * @stability stable
 * @since 0.1.0
 */
ASTNode *vj_parse(const char *source);

/**
 * @brief Experimental JIT compilation.
 * @stability unstable
 * @since 0.3.0
 */
void vj_jit_compile(ASTNode *ast);

/**
 * @brief Old parsing function.
 * @stability deprecated
 * @deprecated Use vj_parse() instead.
 * @since 0.1.0
 * @until 1.0.0
 */
VJ_DEPRECATED("use vj_parse instead")
ASTNode *vj_parse_source(const char *source);
```

### Deprecation Process

1. **Announce**: Document in changelog
2. **Warn**: Emit compile-time warnings
3. **Maintain**: Keep working for at least one minor version
4. **Remove**: Only in major version

```c
// Deprecation warning macro
#define VJ_DEPRECATED(msg) __attribute__((deprecated(msg)))

// Example usage
VJ_DEPRECATED("use vj_foo_v2 instead")
void vj_foo(void);
```

---

## Migration Path

### Between Patch Versions

No changes needed - drop-in replacement.

```bash
# Safe upgrade
brew upgrade vj
```

### Between Minor Versions

Review changelog for deprecations.

```bash
# Check for deprecation warnings
vj check --warn-deprecated myproject/

# Upgrade
brew upgrade vj
```

### Between Major Versions

Follow migration guide.

```bash
# 1. Review migration guide
cat docs/MIGRATION_GUIDE.md

# 2. Run migration tool (if available)
vj migrate --from 1.0 --to 2.0 myproject/

# 3. Fix remaining issues manually
vj check myproject/

# 4. Upgrade
brew upgrade vj
```

### Migration Guide Template

```markdown
# Migrating from 1.x to 2.0

## Breaking Changes

### Changed: Keyword `null` → `none`

**Before:**
```vj
let x = null;
```

**After:**
```vj
let x = none;
```

**Automatic migration:**
```bash
sed -i 's/\bnull\b/none/g' *.vj
```

### Removed: `deprecated_function()`

Use `new_function()` instead.

### Changed: Error handling

...
```

---

## Development Versions

### Pre-1.0.0

During initial development (0.x.y):
- Minor versions may have breaking changes
- API stability not guaranteed
- Moving fast to establish the language

### Post-1.0.0

After stable release:
- Strict semantic versioning
- Breaking changes only in major versions
- Long-term support for major versions

---

## Tooling Integration

### Package Managers

`vj.toml`:
```toml
[dependencies]
# Exact version
serde = "1.0.0"

# Compatible versions (^)
json = "^1.2.0"    # >= 1.2.0 < 2.0.0

# Pessimistic (~)
http = "~1.2.3"    # >= 1.2.3 < 1.3.0

# Range
crypto = ">= 1.0, < 2.0"
```

### Lock Files

`vj.lock`:
```toml
[[package]]
name = "serde"
version = "1.0.0"
checksum = "abc123..."

[[package]]
name = "json"
version = "1.2.5"
checksum = "def456..."
```

---

## Summary

| When... | Bump... | Example |
|---------|---------|---------|
| Breaking change | MAJOR | 0.3.0 → 1.0.0 |
| New feature | MINOR | 0.3.0 → 0.4.0 |
| Bug fix | PATCH | 0.3.0 → 0.3.1 |
| Pre-release | PRERELEASE | 0.4.0-alpha.1 |

---

*Last updated: January 2026*
