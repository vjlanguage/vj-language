# Semantic Analysis

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Validates program correctness beyond syntax, including type checking and name resolution.

## Components

| File | Description |
|------|-------------|
| `scope.c/h` | Scope resolution and management |
| `symbol_table.c/h` | Symbol table for tracking declarations |
| `type.c/h` | Type system core definitions |
| `type_checker.c/h` | Type checking and validation |
| `type_compat.c/h` | Type compatibility rules |
| `type_infer.c/h` | Type inference engine |
| `resolver.c/h` | Name resolution |

## Responsibilities
- Build and manage symbol tables
- Resolve variable and function references
- Check type compatibility
- Infer types where possible
- Validate semantic rules (break in loops, return in functions, etc.)
- Detect unused variables and unreachable code

## Analysis Phases
1. Declaration collection
2. Name resolution (resolver.c)
3. Type checking (type_checker.c)
4. Semantic validation

## Status
✅ Core implementation complete (Stage 3)

- [x] Symbol table implementation
- [x] Scope management
- [x] Type system core
- [x] Type checker
- [x] Type inference
- [x] Name resolution
- [x] Type compatibility

## Dependencies
- Parser (AST)
- Type system definitions (type.h)
- Arena allocator

## Architecture

```
                ┌─────────────────┐
                │    resolver.c   │  Name Resolution
                └────────┬────────┘
                         │
          ┌──────────────┼──────────────┐
          │              │              │
          ▼              ▼              ▼
    ┌──────────┐  ┌──────────────┐ ┌──────────┐
    │ scope.c  │  │symbol_table.c│ │  type.c  │
    └──────────┘  └──────────────┘ └──────────┘
                         │
                         ▼
                ┌─────────────────┐
                │ type_checker.c  │  Type Checking
                └────────┬────────┘
                         │
          ┌──────────────┼──────────────┐
          │              │              │
          ▼              ▼              ▼
    ┌──────────┐  ┌──────────────┐ ┌──────────┐
    │type_infer│  │ type_compat  │ │  errors  │
    └──────────┘  └──────────────┘ └──────────┘
```
