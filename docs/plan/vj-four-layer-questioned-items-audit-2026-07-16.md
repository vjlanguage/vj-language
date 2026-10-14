# VJ Special Audit Checklist for Questionable Items Before Layer 4 Release

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-07-16
>
> This article is used to register matters that have doubts, insufficient evidence, unstable results or need to be re-confirmed before publication.
> It is not a substitute document for publishing conclusions. The conclusion is still published
> `docs/plan/vj-four-layer-release-audit-checklist-2026-07-15.md` shall prevail.

## Usage rules

1. Only register matters with clear doubts or evidence gaps, and do not mix ordinary to-do items into this list.
2. Check items one by one in the order of numbers in this article, do not skip items according to ease.
3. Each item must be traced to the root cause; it must not be closed using a compatibility layer, bypass logic or temporary bypass.
4. "Verified" must have both: reproduction or inspection orders, actual results, and involved documents/submitted evidence.
5. After closing an item in this table, the audit list must be released at the fourth level simultaneously; if the two documents conflict, the general list shall prevail.
6. Projects that are incomplete, have unstable results, have insufficient evidence, or present significant risks shall not be marked as passed.
7. Submit a separate commit after each independent small task is completed, and record the submission number in this table.

## State definition

| Status | Meaning |
| --- | --- |
| `Question` | The question has been found, but the investigation has not been completed |
| `Troubleshooting` | There is a clear reproduction path or inspection scope and it is being processed |
| `Blocking` | There is a publishing blocking problem, or it is blocked by external conditions |
| `Fixed pending verification` | The root cause has been modified, but the verification evidence has not been completed |
| `Verified` | Root cause, verification and evidence confirmed, master list can be synchronized |
| `Not established` | The challenge is not established if confirmed by the evidence, but the evidence must be retained |

## Overview

| Number | Level | Challenge | Severity | Status | Evidence/Submission |
| --- | --- | --- | --- | --- | --- |
| Q-CPP-001 | C++ Core | Week15 backend batch test still fails, and the selector has an assertion to prove blocking | P0 | Question | To be investigated |
| Q-CPP-002 | C++ core | 120 isolated runs of `testApp.vj` still have historical flaky, need to confirm whether it is a real runtime problem | P0 | Question | To be investigated |
| Q-CPP-003 | C++ core | The cross-layer stability evidence of parser, semantic, IR, VM, and module-loader has not yet formed a closed loop | P0 | Question | To be investigated |
| Q-VJ-001 | VJ language/tool ​​chain | Whether the grammar contract audit is completely consistent with the real parser/semantic/IR/codegen/runtime path | P0 | Question | Use the grammar general audit as the evidence source |
| Q-VJ-002 | VJ language/tool ​​chain | Are the reserved words, implementation status and documentation of `typeof`, `instanceof`, `new`, `delete` consistent | P1 | Question | To be investigated |
| Q-VJ-003 | VJ language/tool ​​chain | Whether canonical import syntax has been unified in parser, module parsing, documentation, testing and VS Code plug-in | P1 | Question | To be investigated |
| Q-VJ-004 | VJ language/tool ​​chain | Are the semantic boundaries of arrays, objects, struct literals, and JSON-style literals clear and covered by cross matrices | P1 | Questions | To be investigated |
| Q-VJ-005 | VJ language/tool ​​chain | Does `vscode-vj` cover the latest grammar audit requirements and multi-dimensional cross matrix | P1 | Question | To be investigated |
| Q-EXPRESS-001 | Express | Is there an unverified path for Express's dependence on VJ runtime/native/module contract | P0 | Question | To be investigated |
| Q-EXPRESS-002 | Express | Express public API, error handling, asynchronous/request life cycle and Node control behavior are consistent | P1 | Question | To be troubleshooting |
| Q-VJBLOG-001 | vjblog | vjblog Is there a cross-layer crash, data corruption or service availability problem in the key user path | P0 | Question | To be investigated |
| Q-VJBLOG-002 | vjblog | `vj run --watch` Whether to restart the service instead of incremental hot update without stopping the service | P1 | Question | To be investigated |
| Q-VJBLOG-003 | vjblog | If `app.vj` is not modified, will the application still be triggered to restart or terminate abnormally? | P1 | Question | To be investigated |

## Item-by-item audit records

### Q-CPP-001: Week15 backend batch test failure and proof blocking

- Question: There are currently failed items in batch testing, and the test selector may require assert-backed proof; it is necessary to distinguish between test infrastructure defects, fixture classification defects and real language/runtime defects.
- Impact: C++ core release gate cannot be closed.
- Scope of investigation: `tests/integration/test_w15_backend_run_batch.cpp`, current next blocker fixture, Week15 selection/execution/summary path.
- Must answer: whether the failure can be stably reproduced; which layer the failure belongs to; whether the classification of negative and positive cases is still correct after repair; whether the batch statistics truly reflect the execution results.
- Verification evidence: focused fixture run, `zig build test-w15-backend`, necessary selector regression tests.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-CPP-002: `testApp.vj` runs in isolation flaky

- Question: Repeated isolation runs of `testApp.vj` may still cause non-deterministic failures. It needs to be confirmed whether it is a runtime race condition, resource life cycle, test environment pollution or a problem with the test itself.
- Impact: Core stability and repeatability cannot be confirmed.
- Scope of investigation: `tests/misc/testApp.vj`, corresponding runtime/VM/module-loader path, isolation running script and failure log.
- Must answer: whether the failure is related to concurrency, GC, module cache, file system or process exit timing; whether a minimum stable reproduction can be obtained.
- Validation evidence: minimal reproduction, repeated isolation runs after root cause fix, relevant sanitizer or regression tests.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-CPP-003: Compiler cross-layer stability closed loop

- Question: There are partial tests and sanitizer evidence, but the cross-layer behavior of parser, semantic, IR, VM, module-loader still needs to be confirmed in a closed loop based on the real product entry.
- Impact: Partial green does not prove that the product path is releasable.
- Scope of investigation: real `vj build`, `vj run`, cross-module, generics, exceptions, closures, native/VM parity paths.
- Must answer: Whether each type of language feature is from the source code all the way to runtime; whether the unique owning layer can be located when it fails.
- Verification evidence: product entry smoke tests, cross-module regression, sanitizer, necessary Week15 evidence.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJ-001: grammar contract end-to-end consistency

- Question: Grammar rule/token/AST can be enumerated, which does not mean that parser, semantic, IR, codegen, runtime and documents have been closed.
- Impact: The language contract may be split into "documentation available, implementation unavailable" or "implementation exists, user invisible".
- Scope of investigation: `docs/plan/vj-language-grammar-contract-audit.md` and its referenced owning implementation, tests and documents.
- Must answer: Whether there is implementation, testing and practical evidence for each `VJLANG-GRAMMAR-*` item in the general audit; whether there is support for the documentation status to override the general audit status.
- Verification of evidence: Strictly scan from line 1 according to the general audit, focused verification item by item, and record the evidence in the general audit.
- Current status: `Question`
- Final conclusion: Subject to the General Audit of Grammar, subject to item-by-item investigation.

### Q-VJ-002: Reserved keywords and public capability boundaries

- Question: Whether the implementation status, lexical/grammatical status, document description and test samples of `typeof`, `instanceof`, `new` and `delete` are consistent.
- Impact: Users will write unexecutable code based on incorrect documentation, or mistakenly believe that reserved words are public builtins.
- Scope of troubleshooting: grammar, parser actions, expression/type checker, language reference, API reference and negative example testing.
- Must answer: What is the final contract for each word; whether unrealized capabilities are removed from public documents; whether there are hidden entrances.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJ-003：canonical import syntax

- Question: Whether multiple import writing methods are still used by documents, parser, module parser, stdlib, Express, vjblog and plug-ins at the same time, leading to contract drift.
- Impact: Module parsing, tooltips, formatting and real project migrations may be inconsistent.
- Scope of investigation: import grammar, module resolver, stdlib/Express/vjblog example, language reference, VS Code plug-in grammar/diagnostics.
- Must answer: What is the canonical form; whether the old form is deleted, reported an error, or a historical fixture; whether all active examples are migrated.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJ-004: Literal bounds and intersection matrices

- Question: Whether the syntax and semantic boundaries between arrays, objects, struct literals, and JSON-style literals are clear, especially in generic, nullable, union, cross-module, and native/VM scenarios.
- Impact: Parsing ambiguities, type inference differences, runtime boxing/field access errors.
- Troubleshooting scope: lexer/parser, AST, semantic/type checker, IR/codegen, VM/native parity, documentation and canonical tests.
- Must answer: What are the allowed positions, type rules, field rules, error rules, and runtime representation for each literal.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJ-005: VS Code VJ plugin’s coverage of grammar auditing

- Question: Whether the plug-in has been refactored according to the latest grammar contract and covers token, rule, diagnostic, completion, hover, formatting and various cross matrices, instead of only covering the happy path.
- Impact: Editor behavior may be inconsistent with the compiler contract, blocking the online experience and misleading users.
- Scope of troubleshooting: grammar, syntax highlighting, diagnosis, completion, hover, formatting, testing and release packages of `vscode-vj`.
- Must answer: whether the plug-in support matrix is ​​generated by the master grammar contract or traceable; whether unsupported items clearly report errors; whether there is a difference test between the parser and the plug-in.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-EXPRESS-001: Express cross-layer dependencies

- Question: Whether Express relies on VJ runtime, native binding, module-loader or asynchronous lifecycle behavior that has not yet been verified.
- Impact: Low-level defects will be amplified at the framework layer into request failures, resource leaks, or service unavailability.
- Scope of investigation: `stdlib/express`, native bindings, runtime/module-loader, Express tests and minimum service entry.
- Required answer: Are the owning layer, error propagation and resource release responsibilities of each exposed Express API clear.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-EXPRESS-002: Express public behavior contract

- Question: Express routing, request/response, error handling, asynchronous processing and middleware behavior are consistent with the documentation and Node comparison goals.
- Impact: The application can run but the behavior is incompatible, which is a high-risk regression after going online.
- Troubleshooting scope: Stage 9 Express execution list, Node Express tiny-entrypoint comparison, canonical tests and real entry.
- Required answer: Does the public API have positive, negative, lifecycle and error path evidence.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJBLOG-001: vjblog critical path release blocking item

- Question: Does vjblog have any major issues that could cause crashes, data corruption, permission bypasses, request errors, or service unavailability.
-Impact: Any major issue will prevent release, not exempt because the underlying test is green.
- Scope of investigation: vjblog front-end and back-end entrance, database/file writing, authentication and authorization, error handling, build and deployment paths.
- Required answer: Is there repeatable end-to-end evidence of the core user path; whether the failure can be localized to the C++, VJ, Express or vjblog owning layer.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJBLOG-002: Whether watch will continue to serve incremental updates?

- Question: `vj run --watch` currently still completes updates by restarting the service, rather than just refreshing the affected modules and maintaining service boundaries.
- Impact: Development experience, state retention, and true hot update contracts do not meet goals.
- Scope of investigation: watch supervisor, dependency graph, cache, module reuse, application process life cycle and logs.
- Must answer: whether to reprogram the entry when the entry is not modified; whether the service process is maintained; whether the affected graph is minimal; whether cache hits and time consumption are observable.
- Current status: `Question`
- Final conclusion: To be investigated.

### Q-VJBLOG-003: Unrelated file changes trigger restart

- Question: When `app.vj` or its valid dependencies are not modified, whether watch still triggers an application restart or abnormal termination by mistake.
- Impact: Insufficient credibility of watch stability and development feedback.
- Scope of investigation: file monitoring and filtering, dependency graph calculation, change classification, restart determination, abnormal exit path and recurrence log.
- Must answer: What is the trigger source; whether the error restart can be eliminated through root cause repair; whether there is an independent minimal recurrence of the abnormal termination.
- Current status: `Question`
- Final conclusion: To be investigated.

## Close logging

| Date | Number | Conclusion | Verification Order/Evidence | Synchronization Master List | Commit |
| --- | --- | --- | --- | --- | --- |
| - | - | - | - | - | - |
