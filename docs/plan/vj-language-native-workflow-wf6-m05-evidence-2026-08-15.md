# WF6-M05 Semantic-Invalid Formatter Policy Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-08-15

The focused negative workflow set was classified by running the native AST
dump and `vjfmt --check` against each fixture:

| Classification | Count | Formatter policy |
| --- | ---: | --- |
| syntactically valid, semantically invalid | 6 | AST parses and `vjfmt --check` passes; native build rejects at semantic/lowering ownership |
| parser-invalid | 4 | AST parsing and `vjfmt --check` both reject |

The semantic-invalid group includes invalid parallel shape, choose decision
type, retry predicate, cancellation ownership, map input typing, and duplicate
compensation. The parser-invalid group includes malformed fan-out, incomplete
jitter duration, dynamic once key syntax, and try-without-handler syntax.

This closes the formatter policy boundary for the focused native workflow
grammar: formatting is a syntax service, not a semantic validator. The native
build and M03 pre-IR gates remain the authority for semantic rejection.
