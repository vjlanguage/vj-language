# Lexer (Lexical Analysis)

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Converts source code text into a stream of tokens for the parser.

## Implementation
- **Language**: C (C11 standard)
- **Files**:
  - `lexer.c` - Main lexer implementation (~300 lines)
  - `token.c` - Token utilities (keyword lookup, string conversion)
  - `../../include/vj/lexer.hpp` - Public API
  - `../../include/vj/token.hpp` - Token type definitions

## Components
The lexer is a hand-written state machine that processes source code character by character.

## Responsibilities
- Read source code character by character
- Identify and create tokens (keywords, identifiers, literals, operators, etc.)
- Handle string escaping and number parsing
- Track line and column numbers for error reporting
- Skip comments and whitespace
- Report lexical errors

## Token Types
- Keywords: `if`, `else`, `while`, `for`, `func`, `return`, etc.
- Identifiers: Variable and function names
- Literals: Numbers, strings, booleans
- Operators: `+`, `-`, `*`, `/`, `==`, `!=`, etc.
- Delimiters: `(`, `)`, `{`, `}`, `[`, `]`, `;`, `,`
- Comments: Single-line `//` and multi-line `/* */`

## Status
✅ Implementation in progress - Stage 1

## Implementation Language
C/C++ (compiled with Zig build system)

## Dependencies
- None (first component to be built)

## Next Steps
1. Define token structure
2. Implement character reading
3. Add token recognition
4. Write comprehensive tests
