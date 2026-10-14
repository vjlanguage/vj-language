# Plan: VSCode VJ Language Formatter Implementation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

The vj-language VSCode extension already has a token-based formatter in `vscode-vj/server/src/formatter.ts`, with basic configuration (`vjLanguage.format.tabSize`, `insertSpaces`). This plan upgrades it to an AST-based formatter with full configuration, tests, and benchmarks—all within the VSCode extension.

## Steps

### 1. Design formatting rules
Create `vscode-vj/docs/formatting-rules.md` documenting rules for indentation, spacing (operators, braces, commas), line breaks, max line length, and alignment based on existing conventions in `formatter.ts`.

### 2. Implement AST-based formatter
Replace token-based logic in `formatter.ts` with a TypeScript AST visitor that mirrors the C AST types from `include/vj/ast.h`, handling expressions, statements, declarations, pattern matching, and generics semantically.

### 3. Support configuration file
Add `.vjformat.json` schema support with options (tabSize, maxLineLength, braceStyle, trailingCommas); parse from workspace root in `server.ts` and merge with VSCode settings.

### 4. Add CLI interface
Create `vscode-vj/bin/vj-format.js` Node CLI tool using the same formatter module, supporting `--write`, `--check`, `--config` flags for CI integration.

### 5. Integrate with editors
Wire `DocumentFormattingProvider` and `DocumentRangeFormattingProvider` in `server.ts` to call the new AST formatter, ensuring proper `TextEdit[]` generation.

### 6. Support format-on-save
Add `editor.formatOnSave` integration via `package.json` contribution point; ensure formatter respects `editor.formatOnSaveMode` (file vs modifications).

### 7. Create formatting benchmarks
Add `vscode-vj/server/tests/bench_formatter.ts` measuring formatting time on large VJ files (1K, 10K, 100K lines); target <100ms for typical files.

### 8. Write formatter tests
Create `vscode-vj/server/tests/formatter.test.ts` with snapshot tests for each AST node type, edge cases (nested structures, comments, long lines), and configuration variations.

## Considerations

1. **AST parser in TypeScript vs FFI to C?** Recommend pure TypeScript parser (already exists in `parser.ts`) for simplicity, avoiding native module complexity.

2. **Configuration inheritance model?** Should `.vjformat.json` in subdirectories override parent configs (like ESLint) or use single root config only?

3. **Comment preservation strategy?** Need to attach comments to AST nodes during parsing or handle them separately in the formatter.
