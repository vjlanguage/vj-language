# Documentation Generation Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This guide explains how to generate and maintain API documentation for vjlanguage using Doxygen.

## Prerequisites

### Installing Doxygen

**macOS:**
```bash
brew install doxygen graphviz
```

**Ubuntu/Debian:**
```bash
sudo apt-get install doxygen graphviz
```

**Fedora:**
```bash
sudo dnf install doxygen graphviz
```

**Windows:**
```bash
choco install doxygen.install graphviz
```

### Verify Installation

```bash
make docs-check
```

## Generating Documentation

### Quick Start

```bash
# Generate documentation
make docs

# Generate and open in browser
make docs-open

# Clean generated documentation
make docs-clean
```

### Using the Script Directly

```bash
# Show help
./tools/generate_docs.sh --help

# Generate quietly
./tools/generate_docs.sh --quiet

# Check installation
./tools/generate_docs.sh --check
```

## Output Location

Generated documentation is placed in `docs/generated/`:

```
docs/generated/
├── html/           # HTML documentation (browse index.html)
├── man/            # Man pages
└── doxygen_warnings.log
```

The `docs/generated/` directory is git-ignored.

## Writing Documentation

### File Headers

Every header file should have a documentation block:

```c
/**
 * @file filename.h
 * @brief Short description of the file
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * Longer description of what this file provides.
 * 
 * @see related_file.h for related functionality
 */
```

### Function Documentation

```c
/**
 * @brief Short description of function
 * 
 * Longer description explaining what the function does,
 * any side effects, and usage notes.
 * 
 * @param param1 Description of first parameter
 * @param param2 Description of second parameter
 * @return Description of return value
 * 
 * @note Any important notes
 * @warning Any warnings
 * 
 * @code
 * // Example usage
 * result = my_function(arg1, arg2);
 * @endcode
 */
int my_function(int param1, char* param2);
```

### Structure Documentation

```c
/**
 * @brief Short description of structure
 * 
 * Longer description of the structure's purpose.
 */
typedef struct {
    int field1;      /**< Description of field1 */
    char* field2;    /**< Description of field2 */
} MyStruct;
```

### Enum Documentation

```c
/**
 * @brief Enum description
 */
typedef enum {
    VALUE_ONE,   /**< Description of VALUE_ONE */
    VALUE_TWO,   /**< Description of VALUE_TWO */
} MyEnum;
```

### Grouping Related Functions

```c
/**
 * @defgroup GroupName Group Title
 * @brief Brief description of the group
 * @{
 */

/** Function 1 in the group */
void func1(void);

/** Function 2 in the group */
void func2(void);

/** @} */ // end of GroupName group
```

## Common Tags

| Tag | Description |
|-----|-------------|
| `@brief` | Short description |
| `@param` | Function parameter |
| `@return` | Return value |
| `@see` | Cross-reference |
| `@note` | Important note |
| `@warning` | Warning message |
| `@code/@endcode` | Code example |
| `@todo` | TODO item |
| `@bug` | Known bug |
| `@deprecated` | Deprecated item |

## Doxygen Configuration

The main configuration file is `Doxyfile` in the project root.

Key settings:
- `OUTPUT_DIRECTORY`: `docs/generated`
- `INPUT`: `src`, `include`, `README.md`, `docs/design`, `docs/guides`
- `EXAMPLE_PATH`: `examples/tutorial`, `examples/express`, `examples/demos`, `examples/advanced`, `examples/tests`
- `GENERATE_HTML`: Yes
- `GENERATE_MAN`: Yes
- `CALL_GRAPH`: Yes (requires Graphviz)

## Troubleshooting

### "Doxygen is not installed"

Install Doxygen using the commands in the Prerequisites section.

### "Graphviz (dot) is not installed"

Graphviz is optional but recommended for diagrams. Install it with:
```bash
brew install graphviz  # macOS
apt-get install graphviz  # Ubuntu
```

### Warnings in documentation

Check `docs/generated/doxygen_warnings.log` for any documentation issues.

### Missing documentation

Run Doxygen with `WARN_IF_UNDOCUMENTED = YES` (default) to see which items lack documentation.

## Best Practices

1. **Document all public APIs** - Every public function, struct, and enum should be documented
2. **Keep documentation updated** - Update docs when code changes
3. **Use examples** - Include `@code` blocks to show usage
4. **Cross-reference** - Use `@see` to link related items
5. **Group related items** - Use `@defgroup` for logical grouping
6. **Check warnings** - Review doxygen_warnings.log regularly

## CI Integration

The CI pipeline should:
1. Generate documentation on each merge to main
2. Check for documentation warnings
3. Optionally deploy to a documentation hosting service
