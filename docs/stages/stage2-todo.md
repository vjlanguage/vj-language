# Stage 2: Parser & Abstract Syntax Tree (AST)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview
Build the parser to perform syntax analysis and generate an Abstract Syntax Tree (AST) from tokens produced by the lexer.

## Duration
Estimated: 6-8 weeks

## Implementation Goals

### Primary Goals
- [x] Implement complete recursive descent parser
- [x] Generate well-structured AST
- [x] Support all basic language constructs
- [x] Implement comprehensive error recovery
- [x] Create AST visualization tools
- [x] Write parser documentation

### Secondary Goals
- [x] Optimize parser performance
- [x] Create parser debugging tools
- [x] Implement syntax error suggestions
- [x] Add parser benchmarks

## Jobs & Tasks

### 1. Parser Architecture
**Priority: Critical**
- [x] Design parser structure (recursive descent vs. table-driven)
- [x] Create parser context/state management
- [x] Implement token stream management
- [x] Design error recovery strategy
- [x] Create parser configuration system
- [x] Document parser architecture

### 2. AST Node Definitions
**Priority: Critical**
- [x] Define base AST node structure
- [x] Create expression nodes (binary, unary, literal, identifier)
- [x] Create statement nodes (declaration, assignment, return, etc.)
- [x] Create control flow nodes (if, while, for)
- [x] Create function nodes (declaration, call)
- [x] Implement AST node visitor pattern
- [x] Add position/location tracking for all nodes
- [x] Write AST node tests

### 3. Expression Parsing
**Priority: Critical**
- [x] Implement operator precedence climbing or Pratt parsing
- [x] Parse literal expressions (numbers, strings, booleans)
- [x] Parse identifier expressions
- [x] Parse binary operations (+, -, *, /, ==, !=, etc.)
- [x] Parse unary operations (-, !, etc.)
- [x] Parse parenthesized expressions
- [x] Parse function call expressions
- [x] Parse array/index expressions
- [x] Parse member access expressions
- [x] Handle operator associativity correctly
- [x] Write expression parser tests

### 4. Statement Parsing
**Priority: Critical**
- [x] Parse variable declarations
- [x] Parse assignment statements
- [x] Parse expression statements
- [x] Parse return statements
- [x] Parse block statements
- [x] Parse empty statements
- [x] Handle statement terminators (semicolons, newlines)
- [x] Write statement parser tests

### 5. Control Flow Parsing
**Priority: High**
- [x] Parse if statements
- [x] Parse if-else statements
- [x] Parse while loops
- [x] Parse for loops
- [x] Parse break statements
- [x] Parse continue statements
- [x] Handle nested control structures
- [x] Write control flow tests

### 6. Function Parsing
**Priority: High**
- [x] Parse function declarations
- [x] Parse function parameters
- [x] Parse function body
- [x] Parse return type annotations
- [x] Parse function calls
- [x] Handle variadic functions
- [x] Support anonymous functions/lambdas
- [x] Write function parsing tests

### 7. Error Handling & Recovery
**Priority: High**
- [x] Implement panic mode error recovery
- [x] Create helpful error messages
- [x] Add error location tracking
- [x] Implement error suggestions
- [x] Handle multiple errors gracefully
- [x] Create error recovery tests
- [x] Document error messages

### 8. AST Utilities
**Priority: Medium**
- [x] Implement AST printer (pretty-print)
- [x] Create AST visualization tool
- [x] Implement AST traversal utilities
- [x] Create AST comparison utilities
- [x] Add AST cloning functionality
- [x] Implement AST mutation utilities
- [x] Write AST utility tests

### 9. Type System Foundation
**Priority: Medium**
- [x] Define basic type representations
- [x] Implement type checking for literals
- [x] Create type annotation parsing
- [x] Design type inference framework
- [x] Implement basic type compatibility checks
- [x] Document type system design

### 10. Advanced Features
**Priority: Low**
- [x] Parse array literals
- [x] Parse struct/object literals
- [x] Parse string interpolation
- [x] Support operator overloading syntax
- [x] Parse destructuring assignments
- [x] Add macro/compile-time code support

## Success Criteria

✅ **Parser Completion**
- Correctly parses valid vjlanguage programs
- Generates proper AST for all language constructs
- Provides clear, actionable error messages
- Handles error recovery gracefully
- Passes all unit tests with 85%+ code coverage

✅ **AST Quality**
- AST accurately represents source code structure
- All nodes have proper position information
- AST can be traversed efficiently
- AST visualization works correctly

✅ **Error Handling**
- Detects syntax errors accurately
- Provides helpful error messages
- Suggests fixes when possible
- Continues parsing after errors to find multiple issues

## Deliverables

1. **Parser Implementation**
   - Complete recursive descent parser
   - AST node definitions
   - Error recovery system

2. **AST Tools**
   - AST printer
   - AST visualizer
   - Traversal utilities

3. **Documentation**
   - Parser design document
   - Grammar specification updates
   - Error message catalog
   - API documentation

4. **Tests**
   - Parser unit tests (100+ test cases)
   - AST generation tests
   - Error handling tests
   - Integration tests

## Dependencies & Prerequisites

### Completed in Previous Stage
- Lexer implementation
- Core data structures
- Testing framework

### Required Knowledge
- Parsing techniques (recursive descent, LL, LR)
- Grammar design
- AST design patterns
- Error recovery strategies

## Risks & Mitigations

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| Grammar ambiguities | Medium | High | Careful grammar design, peer review |
| Complex error recovery | High | Medium | Start simple, iterate based on testing |
| AST memory overhead | Low | Medium | Profile memory usage early |
| Parser performance | Medium | Medium | Benchmark and optimize hot paths |

## Notes

- Keep parser code clean and maintainable
- Write tests for each parsing function
- Document all grammar rules
- Consider future language extensions
- Validate AST after generation in debug mode

## Next Stage Preview

Stage 3 will focus on:
- Semantic analysis
- Symbol table implementation
- Type checking and inference
- Name resolution
- Scope management
