# Module Tests

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory contains tests for the VJ language module system.

## Test Files

### test_module.c
Basic module system tests covering module creation, import/export specifiers, and module resolution.

**Status**: ✅ Complete and passing

### test_nested_modules.c
Comprehensive tests for nested module declarations and resolution.

**Status**: ⚠️ **Partially Complete** - Test structure created but requires full parser integration.

**Tests Covered**:
- Simple nested module parsing
- Deeply nested modules (up to 4 levels)
- Multiple sibling modules
- Nested modules with structs and enums
- Module scoping and access patterns
- Path resolution for nested modules
- Real-world patterns (stdlib structure, project organization)

**Pending**:
- Parser integration to properly handle `mod` blocks
- Semantic analysis integration for scope checking
- Symbol resolution across nested module boundaries

### test_visibility.c
Comprehensive tests for module visibility rules (pub, pub(crate), pub(super), private).

**Status**: ⚠️ **Partially Complete** - Test structure created but requires full parser integration.

**Tests Covered**:
- Basic `pub` and private visibility
- `pub(crate)` crate-wide visibility
- `pub(super)` parent module visibility
- `pub(in path)` specific path visibility
- Struct field visibility (mixed public/private)
- Module visibility (pub mod, private mod, pub(crate) mod)
- Complex visibility scenarios
- Real-world visibility patterns (API boundaries, layered architecture, plugin systems)

**Pending**:
- Parser integration for visibility modifiers
- Semantic analysis to enforce visibility rules
- Cross-module visibility checking

## Running Tests

```bash
# Run all module tests
zig build test-module

# Run nested module tests (when complete)
zig build test-nested-modules

# Run visibility tests (when complete)
zig build test-visibility-rules
```

## Integration Requirements

To complete the nested modules and visibility tests, the following components need to be fully integrated:

1. **Parser Integration**
   - `mod name { ... }` block parsing
   - Visibility modifiers (`pub`, `pub(crate)`, `pub(super)`, `pub(in path)`)
   - Namespace resolution operator (`::`  )

2. **Semantic Analysis**
   - Nested module scope management
   - Visibility rule enforcement
   - Cross-module symbol resolution
   - Visibility access checking

3. **Symbol Table**
   - Module-scoped symbol tables
   - Hierarchical module lookup
   - Visibility metadata storage

## Test Structure

All tests follow this pattern:

```c
TEST(test_name) {
    Arena* arena = arena_create(1024 * 1024);
    
    const char* source = "...VJ code...";
    
    ASTProgram* program = parse_source(arena, source);
    ASSERT_NOT_NULL(program);
    
    // Additional assertions...
    
    arena_destroy(arena);
}
```

## Contributing

When adding new module tests:

1. Add test function with `TEST(name)` macro
2. Use the provided assertion macros (`ASSERT`, `ASSERT_NOT_NULL`, etc.)
3. Clean up arena memory at the end of each test
4. Register test in `main()` with `RUN_TEST(name)`
5. Update build.zig if adding new test files

## Notes

- Test files include comprehensive examples of VJ module syntax
- Tests are designed to catch both parser and semantic analysis issues
- Real-world patterns are included to ensure practical usability
- Tests document expected behavior for module system features
