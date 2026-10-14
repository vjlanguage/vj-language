# Completed Work

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This directory contains documentation for completed implementations, bug fixes, and features.

## Structure

### bugs/
Bug fixes and resolutions, including:
- LL(*) parser bug fixes
- Control flow fixes
- Comment position preservation
- Phase 6 session summaries

### module-system/
Module system implementation documentation:
- Implementation summaries
- Fix sessions
- Status reports
- Complete module system README

### testing/
Test-related summaries:
- Test fixes and improvements
- Coverage reports

### Root Files
Completion reports for various features:
- **SSA** (Static Single Assignment): Optimization, completion summaries, edge cases
- **Generics**: Status and summary reports
- **Lambda**: Completion analysis
- **Pattern Matching**: Variable binding, exhaustiveness checking
- **Cross Compilation**: Implementation details
- **Bytecode Linker**: Implementation status
- **Error Handling**: Progress tracking
- **Build System**: Migration from CMake to Zig (MIGRATION.md)
- **VS Code / VEJS Tooling**: `.vjes` Explorer icon regression is closed. The durable owner is `vscode-vejs/package.json`, where `.vejs` and `.vjes` share one `vejs` language contribution and one shared `icon` contract. The recorded resolution also captures the key diagnostic split: if `.vjes` still opens in `VEJS`, the problem is icon metadata or stale editor state first, not parser, grammar, or SSR layers. Final live workspace acceptance was recorded on 2026-07-09 with explicit user confirmation that the environment is now normal and no follow-up engineering work is required for this incident (`vscode-vejs-vjes-icon-association-fix.md`)
- **VS Code / VEJS Tooling Detailed Closure**: See [`vscode-vejs-vjes-icon-association-fix.md`](vscode-vejs-vjes-icon-association-fix.md) for the final symptom summary, root-cause boundary, accepted manifest contract, and live acceptance record for the `.vjes` icon recovery.
- **VS Code / VEJS Tooling Closure Rule**: for `.vejs` and legacy `.vjes`, file recognition and file icon ownership are tracked separately. If `.vjes` already opens in `VEJS` but still shows a plain text icon, the investigation starts from `vscode-vejs/package.json` icon ownership and installed VSIX freshness, not from parser/runtime/template code.
- **Closure Standard**: for editor/plugin incidents, the repo-level close condition is explicit live-user acceptance after reinstall/reload verification, plus a written owner boundary that prevents parser/runtime/template teams from inheriting an extension-metadata defect.
- **Tooling Incident Closure Rule**: when a local extension issue is confirmed healthy in the real editor, record the final user-side acceptance in both the detailed completed note and the closest troubleshooting doc so the repo preserves both the root-cause summary and the operational recovery path.

## Purpose

These documents serve as:
1. **Historical Record**: Track what was implemented and how
2. **Reference**: Understand implementation decisions
3. **Learning Resource**: See how features were developed
4. **Completion Criteria**: Verify feature completeness

## Status

All documents in this directory represent **completed** work. For active development, see:
- `/planning/` - Active TODOs and plans
- `/plan/` - Roadmaps and future plans
- `/status/` - Current status reports
