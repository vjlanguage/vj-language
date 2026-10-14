# C++ Markdown host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: shared native component and B ordinary-source qualification passed; full application qualification is incomplete. The existing VJ profile uses bundled
cmark-gfm with table, strikethrough, autolink, tagfilter, and tasklist extensions.
The new C++ host calls that dependency directly; it does not call legacy VJ
runtime adapters or implement a separate Markdown grammar.

One compiler-owned String->String host participates in the ordinary source graph
and checked execution ABI. Parser, document, and HTML buffer have independent
RAII owners. Keep the parser alive while rendering with its borrowed extension
list. Free output with cmark's selected allocator after copying into ValueStore.
Register process-global extensions once before concurrent rendering; each render
has its own parser and AST. Missing extensions or explicit native allocation
failures become host failures, never apparently successful empty output.

Use cmark's safe rendering mode without UNSAFE and validate input UTF-8. Raw HTML
and dangerous URL schemes follow the bundled renderer's policy. Input uses an
explicit byte length, including embedded NUL, rather than C-string truncation.
Empty Markdown is valid and renders empty HTML. Parser internals retain their
native out-of-memory policy; this host does not claim arbitrary allocator-failure
recovery. No output cache or prepared rendering path is introduced.

Acceptance requires real paragraphs, code, tables, deletion, task lists, links,
raw HTML/dangerous URL treatment, Unicode/NUL, empty input, invalid ABI and
concurrent independent renders. Source execution and equivalent complete
application benchmarks remain separate gates for all five strategies.

## Qualification checkpoint

Fresh A–E component builds and focused tests pass, including first-use
concurrency, safe rendering, owned output, extensions, Unicode, embedded NUL,
and invalid ABI rejection. B ordinary source execution returns 42 for real
rendered HTML; an invalid argument in an uncalled body is rejected before IR.
The executable and native archive now consume one build-owned cmark header
configuration; generated dependency headers are not duplicated by adapters.
[Component evidence](../plan/evidence/cpp-markdown-host-2026-09-30.json) and
[source evidence](../plan/evidence/cpp-markdown-source-2026-09-30.json).

The complete application exposed a separate frontend defect: match block bodies
were never type checked. Checking them in their pattern scope fixes missing
return recognition and catches wrong return/local types in unused bodies.
Block arms are statements and have no implicit expression value. This change
is not a claim of complete all-path return analysis. Fresh B frontend regression
and ordinary-source checks pass after the change. The application now stops on
synchronous file removal from an async handler; production async filesystem
integration must be designed and qualified rather than suppressing that rule.
[Latest source evidence](../plan/evidence/cpp-match-block-semantics-2026-09-30.json).
All five complete-application performance metrics remain Unknown.
