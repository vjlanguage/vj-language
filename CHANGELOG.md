# Changelog

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.

All notable changes to the VJ Language project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [v1.0.0-rc.4] - 2026-12-23

### Added

- `vjpm` installs exact-version packages from an HTTPS registry and resolves declared local workspace dependencies, including transitive packages and frozen installs.
- Release bundles include `vjpm` alongside `vj` and the private `vj-run` runtime.
- The compiled standard library includes raw byte concatenation and process APIs used by agent integrations.
- Checked units retain authenticated cross-package type references, enabling source-free packages such as `backendBoot` to compile in an independent consumer project.

### Release Identity

- Canonical release tag: `v1.0.0-rc.4`
- Canonical CLI first line: `vjlanguage v1.0.0-rc.4`
- Canonical artifact stem: `vj-v1.0.0-rc.4-<target>`
- This is a release candidate, not public GA. Target availability follows the verified archive matrix.

## [v1.0.0-rc.1] - 2026-11-03

### Release Identity

- Canonical release tag: `v1.0.0-rc.1`
- Canonical CLI first line: `vjlanguage v1.0.0-rc.1`
- Canonical published artifact stem: `vj-v1.0.0-rc.1-<target>`
- Frozen on branch `release/v1.0.0-rc` as the subject of the GA readiness gates.
- Current release maturity: `v1.0.0-rc.1` is a release candidate, not public GA.

## [v1.0.0-beta.1] - 2026-08-23

### Release Identity

- Canonical C++20 migration release tag: `v1.0.0-beta.1`
- Canonical CLI first line: `vjlanguage v1.0.0-beta.1`
- Canonical published artifact stem: `vj-v1.0.0-beta.1-<target>`
- This is the first major-version prerelease after the C++20-only public API migration.
- Current release maturity: `v1.0.0-beta.1` is a prerelease on the Stage 9 Alpha / early Beta line, not public GA.
- Treat `docs/project/RELEASE.md#release-identity-consistency` as the canonical owner for release status, supported platforms, artifact layout, and prerelease/GA wording.

## [v0.2.0-beta.3] - 2026-07-02

### Release Identity

- Canonical Stage 9 release tag: `v0.2.0-beta.3`
- Canonical CLI first line: `vjlanguage v0.2.0-beta.3`
- Canonical published artifact stem: `vj-v0.2.0-beta.3-<target>`
- Current release maturity: `v0.2.0-beta.3` is a prerelease on the Stage 9 Alpha / early Beta line, not public GA.
- This checked-in release identity now advances beyond the prior-prerelease upgrade baseline `v0.2.0-beta.1`, so a real older-to-newer prerelease pair now exists for the first focused upgrade-proof lane.
- Treat `docs/project/RELEASE.md#release-identity-consistency` as the canonical owner for release status, supported platforms, artifact layout, and prerelease/GA wording.

## [v0.2.0-beta.1] - 2026-07-01

### Release Identity

- Canonical Stage 9 release tag: `v0.2.0-beta.1`
- Canonical CLI first line: `vjlanguage v0.2.0-beta.1`
- Canonical published artifact stem: `vj-v0.2.0-beta.1-<target>`
- Current release maturity: `v0.2.0-beta.1` is a prerelease on the Stage 9 Alpha / early Beta line, not public GA.
- Treat `docs/project/RELEASE.md#release-identity-consistency` as the canonical owner for release status, supported platforms, artifact layout, and prerelease/GA wording.

## [Unreleased]

### Current Stage 9 Working Line

- Keep this section limited to the next unreleased follow-up line after `v1.0.0-beta.1`.
- Do not backfill older implementation history, archived milestones, or retrospective note dumps into `Unreleased`.
- Move historical imports and recovered pre-changelog notes into the dedicated historical backfill section below instead of mixing them with active release-line changes.

### Changed

- The maintained project implementation and public embedding surface are now
  C++20-only. Downstream embedders must compile against the `.hpp` API and use
  the documented C++20 views, ownership guards, and typed adapters. See the
  [C++20 embedding guide](docs/api/cpp20-embedding.md) and the
  [migration matrix](docs/plan/cpp20-native-source-purge-matrix.md) for the
  breaking-change boundary and remaining release gates.

## [Historical Backfill Before v0.2.0-beta.1]

This section is archived backfill for older recovered project history. It is not the active unreleased Stage 9 change line.

### Added - 2026-02-06

#### Defer Statement Implementation
- **Function-level defer**: Execute deferred statements when function returns
- **Block-level defer scoping**: Defer statements now work within any block scope `{ }`
- **LIFO execution**: Deferred statements execute in reverse order (last-in, first-out)
- **Early return support**: All active defers execute before early returns
- **Comprehensive test coverage**: Added `examples/tests/testDefer.vj` and `examples/tests/testBlockDefer.vj`

**Technical Details:**
- Added defer stack with block depth tracking in IR builder
- Implemented `execute_and_pop_block_defers()` for scope-aware cleanup
- Modified block statement translation to execute defers on scope exit
- Modified return statement translation to execute all defers before returning
- Added `VjDeferFrame` structure for runtime defer management

**Files Modified:**
- `include/vj/ast.hpp` - Added STMT_DEFER and DeferStatement
- `include/vj/vm.hpp` - Added VjDeferFrame structure
- `src/parser/ast.c` - Added ast_defer_stmt() constructor
- `src/parser/statement.c` - Implemented defer statement parsing
- `src/ir/ir_builder.c` - Complete defer implementation with block scoping
- `examples/tests/testDefer.vj` - Function-level defer examples
- `examples/tests/testBlockDefer.vj` - Block-level defer examples

#### Print Function Escape Sequences
- **Fixed print() function** to properly interpret escape sequences
- **Supported sequences**: `\n` (newline), `\t` (tab), `\r` (carriage return), `\\` (backslash), `\"` (quote), `\'` (apostrophe), `\0` (null), `\b` (backspace), `\f` (form feed), `\v` (vertical tab)
- Print output now displays actual newlines instead of literal `\n` characters

**Technical Details:**
- Added `print_string_with_escapes()` helper function
- Modified `vj_value_print()` in `src/vm/value.c` to process escape sequences
- Properly handles escape sequences in all string contexts

**Files Modified:**
- `src/vm/value.c` - Added escape sequence interpretation to vj_value_print()

#### VSCode Extension - Block-Level Defer Formatter Fix
- **Fixed formatter bug** that corrupted block-level defer statements
- Parser now correctly recognizes standalone `{ }` blocks as block statements (not object literals)
- Formatter no longer converts `defer print("text")` into invalid `defer: "text"` syntax
- All block-scoped statements now format correctly

**Technical Details:**
- Root cause: Parser treated `{` as object literal start when not following control flow keywords
- Solution: Added standalone block parsing in `parseStatement()` before expression parsing
- Added newline after standalone blocks in formatter

**Files Modified:**
- `vscode-vj/server/src/parser.ts` - Added standalone block statement parsing
- `vscode-vj/server/src/formatter.ts` - Fixed block formatting with proper newlines
- `vscode-vj/docs/BLOCK_DEFER_FIX.md` - Documentation of the fix

### Changed
- Stage 8 completion increased from 0% to 70%
- Control Flow Features completion increased from 90% to 100%

### Documentation
- Updated `docs/stages/stage8-todo.md` with complete defer implementation details
- Updated `README.md` with defer feature and Stage 8 progress
- Added `vscode-vj/docs/BLOCK_DEFER_FIX.md` documenting formatter bug fix

## [Previous Versions]

See commit history for changes prior to this changelog.
