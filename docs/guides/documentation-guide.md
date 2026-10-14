# VJ Documentation Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This guide explains how to write documentation comments in VJ language
source files that can be processed by the `vjdoc` tool to generate
API documentation.

## Quick Start

1. Add doc comments to your code using `///` for single-line comments
2. Run `vjdoc` to generate documentation:
   ```bash
   vjdoc src/myproject/
   ```
3. Open the generated `docs/index.html` in a browser

## Documentation Comment Syntax

### Line Comments

Use `///` for documentation comments. These must appear directly before
the item they document:

```vj
/// This is a simple function that adds two numbers.
fn add(a: int, b: int) -> int {
    return a + b;
}
```

### Multi-line Comments

For longer documentation, you can use multiple `///` lines:

```vj
/// Calculate the factorial of a number.
///
/// This function computes n! using an iterative approach.
/// For n > 20, the result may overflow.
///
/// @param n The number to compute factorial of (must be >= 0)
/// @returns n! (n factorial)
fn factorial(n: int) -> int {
    let result = 1;
    for i in 2..=n {
        result = result * i;
    }
    return result;
}
```

## Supported Tags

### @param

Documents a function parameter:

```vj
/// @param name Description of the parameter
/// @param count The number of items to process
fn process(name: string, count: int) { ... }
```

### @returns

Documents the return value:

```vj
/// @returns The sum of a and b
fn add(a: int, b: int) -> int { ... }
```

### @throws

Documents exceptions/errors that may be raised:

```vj
/// @throws ValueError if the input is negative
/// @throws OverflowError if the result exceeds int range
fn sqrt(n: int) -> int { ... }
```

### @example

Provides usage examples (rendered with syntax highlighting):

```vj
/// @example
/// let result = add(2, 3);  // Returns 5
/// let sum = add(-1, 1);    // Returns 0
fn add(a: int, b: int) -> int { ... }
```

### @see

References related items:

```vj
/// @see subtract
/// @see multiply
fn add(a: int, b: int) -> int { ... }
```

### @since

Documents when the feature was added:

```vj
/// @since 1.0.0
fn legacyFunction() { ... }

/// @since 2.0.0
fn newFunction() { ... }
```

### @deprecated

Marks an item as deprecated:

```vj
/// @deprecated Use newFunction() instead
fn oldFunction() { ... }
```

### @note

Adds an informational note:

```vj
/// @note This function is thread-safe
fn process() { ... }
```

### @warning

Adds a warning:

```vj
/// @warning This function modifies global state
fn dangerousOperation() { ... }
```

### @todo

Marks incomplete functionality:

```vj
/// @todo Add support for negative numbers
fn sqrt(n: int) -> int { ... }
```

### @internal

Marks an item as internal (hidden by default):

```vj
/// @internal
fn _helperFunction() { ... }
```

### @author

Credits the author:

```vj
/// @author Jane Doe <jane@example.com>
fn specialAlgorithm() { ... }
```

### @version

Documents the current version:

```vj
/// @version 2.1.0
struct Config { ... }
```

### @license

Specifies the license:

```vj
/// @license Apache-2.0
fn openSourceCode() { ... }
```

### @category

Groups items into categories:

```vj
/// @category Math
fn sin(x: float) -> float { ... }

/// @category Math  
fn cos(x: float) -> float { ... }

/// @category String
fn trim(s: string) -> string { ... }
```

## File-Level Documentation

Document entire files using a header comment:

```vj
/// @file math_utils.vj
/// @brief Mathematical utility functions
/// @author VJ Team
/// @version 1.0.0
///
/// This module provides common mathematical operations
/// including trigonometry, logarithms, and statistics.
///
/// @category Math
```

## Documenting Different Elements

### Functions

```vj
/// Calculate the greatest common divisor of two integers.
///
/// Uses the Euclidean algorithm for efficient computation.
///
/// @param a The first integer
/// @param b The second integer
/// @returns The GCD of a and b
///
/// @example
/// let g = gcd(12, 8);  // Returns 4
/// let g2 = gcd(17, 5); // Returns 1 (coprime)
///
/// @since 1.0.0
fn gcd(a: int, b: int) -> int {
    while b != 0 {
        let t = b;
        b = a % b;
        a = t;
    }
    return a;
}
```

### Structs

```vj
/// A 2D vector with x and y components.
///
/// Vectors can be used for positions, directions, or velocities.
///
/// @example
/// let v = Vector2D { x: 3.0, y: 4.0 };
/// let len = v.length();  // Returns 5.0
///
/// @since 1.0.0
struct Vector2D {
    /// The x component of the vector.
    x: float,
    
    /// The y component of the vector.
    y: float
}
```

### Enums

```vj
/// Log levels for the logging system.
///
/// @since 1.0.0
enum LogLevel {
    /// Debug messages for development.
    DEBUG = 0,
    
    /// Informational messages.
    INFO = 1,
    
    /// Warning messages.
    WARN = 2,
    
    /// Error messages.
    ERROR = 3,
    
    /// Critical errors that require immediate attention.
    /// @since 1.2.0
    CRITICAL = 4
}
```

### Variables/Constants

```vj
/// Maximum number of connections allowed.
/// @since 1.0.0
let MAX_CONNECTIONS: int = 100;

/// The mathematical constant pi.
/// @since 1.0.0
let PI: float = 3.14159265358979;
```

## Best Practices

### Do's

1. **Write complete sentences** - Start with a capital letter, end with a period
2. **Document the "why"** - Explain intent, not just what the code does
3. **Include examples** - Show how to use the API
4. **Document edge cases** - What happens with null, empty, or invalid input?
5. **Keep it updated** - Update docs when code changes

### Don'ts

1. **Don't state the obvious** - "Returns the sum" is fine; "This function returns the sum of the two parameters a and b" is verbose
2. **Don't duplicate the signature** - The types are already visible
3. **Don't use @internal for truly private code** - Prefix with `_` instead
4. **Don't forget to update @since** - Add it when introducing new features

## Command Line Reference

```bash
# Basic usage
vjdoc src/

# Specify output directory
vjdoc -o api-docs/ src/

# Generate Markdown instead of HTML
vjdoc -f markdown src/

# Use dark theme
vjdoc -t dark src/

# Include internal items
vjdoc -i src/

# Generate single-page documentation
vjdoc -s src/

# Full example with all options
vjdoc --output docs/ \
      --name "My Project" \
      --ver "1.0.0" \
      --format html \
      --theme dark \
      --recursive \
      --verbose \
      src/
```

## Themes

vjdoc comes with three built-in themes:

- **default** - Light theme with blue accents
- **dark** - Dark theme for low-light environments
- **minimal** - Simple black and white theme

Use the `-t` flag to select a theme:

```bash
vjdoc -t dark src/
```

### Custom CSS

For custom styling, provide your own CSS file:

```bash
vjdoc -c my-theme.css src/
```

## Output Formats

### HTML (default)

Generates a complete website with navigation, search, and syntax highlighting.

```bash
vjdoc -f html src/
```

### Markdown

Generates Markdown files suitable for GitHub wikis or other documentation systems.

```bash
vjdoc -f markdown src/
```

### JSON

Generates structured JSON for integration with other tools.

```bash
vjdoc -f json src/
```

## Integration with CI/CD

Add documentation generation to your build pipeline:

```yaml
# GitHub Actions example
- name: Generate Documentation
  run: |
    vjdoc --output docs/ --name "${{ github.repository }}" src/
    
- name: Deploy to GitHub Pages
  uses: peaceiris/actions-gh-pages@v3
  with:
    github_token: ${{ secrets.GITHUB_TOKEN }}
    publish_dir: ./docs
```

## See Also

- [API Reference](../reference/api-reference.md) - API documentation structure and rendered examples
- [VJ Language Reference](../reference/language-reference.md) - Full language documentation
- [vjdoc source code](../../src/docgen/) - Implementation details
