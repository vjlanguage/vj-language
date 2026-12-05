# Include Directory

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

This directory contains public header files for the vjlanguage API.

## Purpose

Public headers that external tools and extensions can use to interact with vjlanguage.

## Organization

Headers will be organized by component:

```
include/
├── vj/
│   ├── lexer.hpp          # Lexer API
│   ├── llstar_parser.hpp # LL(*) parser API
│   ├── ast.hpp            # AST definitions
│   ├── types.hpp        # Type system
│   ├── vm.hpp           # VM API
│   └── runtime.hpp      # Runtime API
└── (no umbrella header; include the owning module)
```

## Usage

```cpp
#include <vj/llstar_parser.hpp>

// Your code here
```

## Development Status

🚧 Headers will be created as components are implemented.
