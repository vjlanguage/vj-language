# Workflow syntax and IR record (2026-08-07)

<!-- VJ-DOC-SCOPE: historical reference; full productions are not checked against parser implementation -->

This document formerly carried the Workflow EBNF and execution contract. The root product retains Workflow parser/AST and IR definitions but excludes Workflow lowering and scheduler/runtime. Legacy Workflow suites are not part of the root build. The ownership inventory checks referenced owners; it does not compare EBNF production bodies or establish runtime conformance.

Current source authorities are the [LL(*) parser](../../src/parser/llstar_parser.cpp), [Workflow AST declarations](../../include/vj/ast.hpp), [Workflow IR ABI](../../include/vj/workflow.hpp), and [product architecture map](vj-current-architecture-2026-11-09.md). Treat this page as a historical scope record, not a current language or runtime acceptance contract. The maintained [language grammar reference](grammar.md) describes ordinary VJ syntax.
